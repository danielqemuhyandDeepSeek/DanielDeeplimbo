/*
 * main.c — DDKOptimizeManager.exe
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 优化管理工具
 *
 * 功能：
 *   1. 安装 CPU 驱动包  (Dance deep R1-680 / R1-778G)
 *   2. 安装网络驱动包  (dsi r1, 网速优化)
 *   3. 设置优化等级并下发到 CPU / 网卡驱动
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
#include <stdlib.h>
#include "../common/ddk_app_common.h"

/* ---------------- 控件 ID ---------------- */
#define IDD_MAIN            100
#define IDC_CPU_STATUS      201
#define IDC_NET_STATUS      202
#define IDC_OPT_EDIT        203
#define IDC_BTN_CPU_INSTALL 210
#define IDC_BTN_NET_INSTALL 211
#define IDC_BTN_APPLY       212
#define IDC_BTN_CLOSE       213

/* ---------------- 刷新 CPU 状态 ---------------- */
static void
RefreshCpuStatus(
    HWND hwnd
    )
{
    WCHAR buf[256];

    if (!DdkIsServiceInstalled(DDK_CPU_SERVICE_NAME)) {
        wsprintfW(buf, L"未安装");
    } else {
        DWORD st = DdkQueryServiceState(DDK_CPU_SERVICE_NAME);
        if (st == SERVICE_RUNNING) {
            DDK_DRIVER_INFO info;
            if (DdkGetDriverInfo(DDK_CPU_DOS_NAME, &info)) {
                wsprintfW(buf, L"已安装 · 运行中 · 优化 %lu%%", info.OptimizeLevel);
            } else {
                wsprintfW(buf, L"已安装 · 运行中");
            }
        } else {
            wsprintfW(buf, L"已安装 · 已停止");
        }
    }

    SetDlgItemTextW(hwnd, IDC_CPU_STATUS, buf);
}

/* ---------------- 刷新网卡状态 ---------------- */
static void
RefreshNetStatus(
    HWND hwnd
    )
{
    WCHAR buf[256];

    if (!DdkIsServiceInstalled(DDK_NET_SERVICE_NAME)) {
        wsprintfW(buf, L"未安装");
    } else {
        DWORD st = DdkQueryServiceState(DDK_NET_SERVICE_NAME);
        if (st == SERVICE_RUNNING) {
            DDK_DRIVER_INFO info;
            if (DdkGetDriverInfo(DDK_NET_DOS_NAME, &info)) {
                wsprintfW(buf, L"已安装 · 运行中 · 网速优化 %lu%%", info.OptimizeLevel);
            } else {
                wsprintfW(buf, L"已安装 · 运行中");
            }
        } else {
            wsprintfW(buf, L"已安装 · 已停止");
        }
    }

    SetDlgItemTextW(hwnd, IDC_NET_STATUS, buf);
}

/* ---------------- 安装内核驱动包 ---------------- */
static BOOL
InstallKernelPackage(
    HWND    hwnd,
    PCWSTR  serviceName,
    PCWSTR  displayName,
    PCWSTR  fileName,
    PCWSTR  successMsg
    )
{
    WCHAR sysDir[MAX_PATH];
    WCHAR sysPath[MAX_PATH];

    if (DdkIsServiceInstalled(serviceName)) {
        return TRUE; /* 已安装 */
    }

    GetSystemDirectoryW(sysDir, MAX_PATH);
    wsprintfW(sysPath, L"%s\\drivers\\%s", sysDir, fileName);

    if (DdkInstallKernelService(serviceName, displayName, sysPath)) {
        DdkStartService(serviceName);
        if (successMsg != NULL) {
            MessageBoxW(hwnd, successMsg, DDK_BRAND_NAME, MB_ICONINFORMATION);
        }
        return TRUE;
    }

    MessageBoxW(hwnd, L"安装失败（需以管理员权限运行）。", DDK_BRAND_NAME, MB_ICONERROR);
    return FALSE;
}

/* ---------------- 安装 CPU 驱动包 ---------------- */
static void
InstallCpu(
    HWND hwnd
    )
{
    InstallKernelPackage(hwnd,
                         DDK_CPU_SERVICE_NAME,
                         DDK_CPU_DRIVER_NAME,
                         L"ddk_cpu.sys",
                         L"CPU 驱动包安装成功！\n(Dance deep R1-680 / R1-778G)");
    RefreshCpuStatus(hwnd);
}

/* ---------------- 安装网络驱动包 ---------------- */
static void
InstallNet(
    HWND hwnd
    )
{
    InstallKernelPackage(hwnd,
                         DDK_NET_SERVICE_NAME,
                         DDK_NET_DRIVER_NAME,
                         L"ddk_net.sys",
                         L"网络驱动包安装成功！\n(dsi r1 · 网速优化)");
    RefreshNetStatus(hwnd);
}

/* ---------------- 应用优化 ---------------- */
static void
ApplyOptimize(
    HWND hwnd
    )
{
    WCHAR buf[16];
    int level;

    GetDlgItemTextW(hwnd, IDC_OPT_EDIT, buf, 16);
    level = _wtoi(buf);
    if (level < 0)   level = 0;
    if (level > 100) level = 100;

    DdkSetOptimize(DDK_CPU_DOS_NAME, (ULONG)level);
    DdkSetOptimize(DDK_NET_DOS_NAME, (ULONG)level);

    MessageBoxW(hwnd, L"优化已应用。", DDK_BRAND_NAME, MB_ICONINFORMATION);
    RefreshCpuStatus(hwnd);
    RefreshNetStatus(hwnd);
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
        SetDlgItemTextW(hwnd, IDC_OPT_EDIT, L"100");
        RefreshCpuStatus(hwnd);
        RefreshNetStatus(hwnd);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_BTN_CPU_INSTALL:
            InstallCpu(hwnd);
            return TRUE;
        case IDC_BTN_NET_INSTALL:
            InstallNet(hwnd);
            return TRUE;
        case IDC_BTN_APPLY:
            ApplyOptimize(hwnd);
            return TRUE;
        case IDC_BTN_CLOSE:
        case IDCANCEL:
            EndDialog(hwnd, 0);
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
