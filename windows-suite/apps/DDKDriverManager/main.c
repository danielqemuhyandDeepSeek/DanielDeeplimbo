/*
 * main.c — DDKDriverManager.exe
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 驱动管理工具
 *
 * 功能：查看 / 安装 / 卸载 / 启动 / 停止 4 个服务
 *   1. DDKGpu          (Dance deep dfs1 GPU 驱动, 内核)
 *   2. DDKCpu          (Dance deep R1 CPU 驱动, 内核)
 *   3. DDKNet          (dsi r1 网卡驱动, 内核)
 *   4. SystemSysService(systemsys.exe 优化服务, 用户态)
 *
 * 编译环境：Visual Studio 2013（Win32 应用，x64）
 * ------------------------------------------------------------------
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <tchar.h>
#include "../common/ddk_app_common.h"

/* ---------------- 控件 ID ---------------- */
#define IDD_MAIN         100
#define IDC_SVC_COMBO    101
#define IDC_SVC_STATUS   102
#define IDC_SVC_DETAIL   103
#define IDC_BTN_INSTALL  110
#define IDC_BTN_UNINST   111
#define IDC_BTN_START    112
#define IDC_BTN_STOP     113
#define IDC_BTN_REFRESH  114
#define IDC_BTN_CLOSE    115

/* ---------------- 服务描述表 ---------------- */
typedef struct _DDK_SERVICE_DESC {
    PCWSTR serviceName;   /* 服务名 */
    PCWSTR displayName;   /* 显示名 */
    PCWSTR dosName;       /* 设备名（内核驱动有，用户态服务为 NULL） */
    PCWSTR fileName;      /* 对应文件名（.sys 或 .exe） */
} DDK_SERVICE_DESC;

static const DDK_SERVICE_DESC g_services[] = {
    { DDK_GPU_SERVICE_NAME, DDK_GPU_DRIVER_NAME, DDK_GPU_DOS_NAME, L"ddk_gpu.sys" },
    { DDK_CPU_SERVICE_NAME, DDK_CPU_DRIVER_NAME, DDK_CPU_DOS_NAME, L"ddk_cpu.sys" },
    { DDK_NET_SERVICE_NAME, DDK_NET_DRIVER_NAME, DDK_NET_DOS_NAME, L"ddk_net.sys" },
    { DDK_SYSSERVICE_NAME, DDK_SYSSERVICE_DISPLAY, NULL, L"systemsys.exe" },
};

#define SERVICE_COUNT (sizeof(g_services) / sizeof(g_services[0]))

/* ---------------- 取当前选中项索引 ---------------- */
static int
GetSelectedIndex(
    HWND hwnd
    )
{
    LRESULT idx = SendDlgItemMessageW(hwnd, IDC_SVC_COMBO, CB_GETCURSEL, 0, 0);
    if (idx < 0 || idx >= (LRESULT)SERVICE_COUNT) {
        return 0;
    }
    return (int)idx;
}

/* ---------------- 获取 exe 所在目录 ---------------- */
static void
GetExeDir(
    LPWSTR dir,
    DWORD  size
    )
{
    WCHAR path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    {
        WCHAR *slash = wcsrchr(path, L'\\');
        if (slash != NULL) {
            *(slash + 1) = L'\0';
        }
    }
    lstrcpynW(dir, path, (int)size);
}

/* ---------------- 刷新状态 ---------------- */
static void
RefreshStatus(
    HWND hwnd
    )
{
    int idx = GetSelectedIndex(hwnd);
    const DDK_SERVICE_DESC *d = &g_services[idx];
    WCHAR status[128];
    WCHAR detail[256];

    if (!DdkIsServiceInstalled(d->serviceName)) {
        wsprintfW(status, L"状态：未安装");
        wsprintfW(detail, L"%s", d->displayName);
    } else {
        DWORD st = DdkQueryServiceState(d->serviceName);
        switch (st) {
        case SERVICE_RUNNING:
            wsprintfW(status, L"状态：运行中");
            break;
        case SERVICE_STOPPED:
            wsprintfW(status, L"状态：已安装（已停止）");
            break;
        case SERVICE_START_PENDING:
            wsprintfW(status, L"状态：正在启动...");
            break;
        case SERVICE_STOP_PENDING:
            wsprintfW(status, L"状态：正在停止...");
            break;
        default:
            wsprintfW(status, L"状态：已安装（状态码 %lu）", st);
            break;
        }

        /* 尝试从设备读取更多信息 */
        if (d->dosName != NULL) {
            DDK_DRIVER_INFO info;
            if (DdkGetDriverInfo(d->dosName, &info)) {
                wsprintfW(detail, L"%s  |  型号 %s  |  版本 %s  |  优化 %lu%%",
                          info.Brand, info.DeviceModel, info.Version, info.OptimizeLevel);
            } else {
                wsprintfW(detail, L"%s", d->displayName);
            }
        } else {
            wsprintfW(detail, L"%s  (后台网卡/显卡优化进程)", d->displayName);
        }
    }

    SetDlgItemTextW(hwnd, IDC_SVC_STATUS, status);
    SetDlgItemTextW(hwnd, IDC_SVC_DETAIL, detail);
}

/* ---------------- 安装 ---------------- */
static void
InstallService(
    HWND hwnd
    )
{
    int idx = GetSelectedIndex(hwnd);
    const DDK_SERVICE_DESC *d = &g_services[idx];
    BOOL ok;

    if (DdkIsServiceInstalled(d->serviceName)) {
        MessageBoxW(hwnd, L"该服务已经安装过了。", DDK_BRAND_NAME, MB_ICONINFORMATION);
        return;
    }

    if (d->dosName != NULL) {
        /* 内核驱动：sys 路径 = %SystemRoot%\System32\drivers\<file> */
        WCHAR sysDir[MAX_PATH];
        WCHAR sysPath[MAX_PATH];
        GetSystemDirectoryW(sysDir, MAX_PATH);
        wsprintfW(sysPath, L"%s\\drivers\\%s", sysDir, d->fileName);
        ok = DdkInstallKernelService(d->serviceName, d->displayName, sysPath);
    } else {
        /* 用户态服务：binPath = 当前目录\systemsys.exe */
        WCHAR exeDir[MAX_PATH];
        WCHAR binPath[MAX_PATH];
        GetExeDir(exeDir, MAX_PATH);
        wsprintfW(binPath, L"%s%s", exeDir, d->fileName);
        ok = DdkInstallWin32Service(d->serviceName, d->displayName, binPath);
    }

    if (ok) {
        MessageBoxW(hwnd, L"安装成功。", DDK_BRAND_NAME, MB_ICONINFORMATION);
        DdkStartService(d->serviceName);
    } else {
        MessageBoxW(hwnd, L"安装失败（可能需要管理员权限）。", DDK_BRAND_NAME, MB_ICONERROR);
    }
    RefreshStatus(hwnd);
}

/* ---------------- 卸载 ---------------- */
static void
UninstallService(
    HWND hwnd
    )
{
    int idx = GetSelectedIndex(hwnd);
    const DDK_SERVICE_DESC *d = &g_services[idx];

    if (!DdkIsServiceInstalled(d->serviceName)) {
        MessageBoxW(hwnd, L"该服务尚未安装。", DDK_BRAND_NAME, MB_ICONINFORMATION);
        return;
    }

    DdkStopService(d->serviceName);
    if (DdkDeleteService(d->serviceName)) {
        MessageBoxW(hwnd, L"卸载成功。", DDK_BRAND_NAME, MB_ICONINFORMATION);
    } else {
        MessageBoxW(hwnd, L"卸载失败（可能需要管理员权限）。", DDK_BRAND_NAME, MB_ICONERROR);
    }
    RefreshStatus(hwnd);
}

/* ---------------- 启动 ---------------- */
static void
StartSelected(
    HWND hwnd
    )
{
    int idx = GetSelectedIndex(hwnd);
    if (!DdkIsServiceInstalled(g_services[idx].serviceName)) {
        MessageBoxW(hwnd, L"请先安装该服务。", DDK_BRAND_NAME, MB_ICONINFORMATION);
        return;
    }
    DdkStartService(g_services[idx].serviceName);
    RefreshStatus(hwnd);
}

/* ---------------- 停止 ---------------- */
static void
StopSelected(
    HWND hwnd
    )
{
    int idx = GetSelectedIndex(hwnd);
    if (!DdkIsServiceInstalled(g_services[idx].serviceName)) {
        MessageBoxW(hwnd, L"该服务未安装。", DDK_BRAND_NAME, MB_ICONINFORMATION);
        return;
    }
    DdkStopService(g_services[idx].serviceName);
    RefreshStatus(hwnd);
}

/* ---------------- 对话框过程 ---------------- */
static INT_PTR CALLBACK
DlgProc(
    HWND   hwnd,
    UINT   msg,
    WPARAM wParam,
    LPARAM lParam
    )
{
    UNREFERENCED_PARAMETER(lParam);

    switch (msg) {

    case WM_INITDIALOG:
        {
            size_t i;
            for (i = 0; i < SERVICE_COUNT; i++) {
                SendDlgItemMessageW(hwnd, IDC_SVC_COMBO, CB_ADDSTRING, 0,
                                    (LPARAM)g_services[i].displayName);
            }
            SendDlgItemMessageW(hwnd, IDC_SVC_COMBO, CB_SETCURSEL, 0, 0);
            RefreshStatus(hwnd);
        }
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_INSTALL:
            InstallService(hwnd);
            return TRUE;
        case IDC_BTN_UNINST:
            UninstallService(hwnd);
            return TRUE;
        case IDC_BTN_START:
            StartSelected(hwnd);
            return TRUE;
        case IDC_BTN_STOP:
            StopSelected(hwnd);
            return TRUE;
        case IDC_BTN_REFRESH:
            RefreshStatus(hwnd);
            return TRUE;
        case IDC_BTN_CLOSE:
        case IDCANCEL:
            EndDialog(hwnd, 0);
            return TRUE;
        case IDC_SVC_COMBO:
            if (HIWORD(wParam) == CBN_SELCHANGE) {
                RefreshStatus(hwnd);
            }
            return TRUE;
        }
        break;
    }

    return FALSE;
}

/* ---------------- 入口 ---------------- */
int WINAPI
wWinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPWSTR    lpCmdLine,
    int       nCmdShow
    )
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    DialogBoxW(hInstance, MAKEINTRESOURCEW(IDD_MAIN), NULL, DlgProc);
    return 0;
}
