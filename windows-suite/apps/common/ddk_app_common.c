/*
 * ddk_app_common.c
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 用户态公共库实现
 * ------------------------------------------------------------------
 */

#include "ddk_app_common.h"

/* ------------------------------------------------------------------
 * 打开驱动设备
 * ------------------------------------------------------------------ */
HANDLE
DdkOpenDevice(
    PCWSTR dosName
    )
{
    return CreateFileW(dosName,
                       GENERIC_READ | GENERIC_WRITE,
                       0,                 /* 不共享 */
                       NULL,
                       OPEN_EXISTING,
                       0,                 /* 非重叠 */
                       NULL);
}

/* ------------------------------------------------------------------
 * 查询驱动信息
 * ------------------------------------------------------------------ */
BOOL
DdkGetDriverInfo(
    PCWSTR          dosName,
    PDDK_DRIVER_INFO info
    )
{
    HANDLE hDevice;
    BOOL ok = FALSE;
    DWORD returned = 0;

    if (info == NULL) {
        return FALSE;
    }

    hDevice = DdkOpenDevice(dosName);
    if (hDevice == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    ok = DeviceIoControl(hDevice,
                         IOCTL_DDK_GET_INFO,
                         NULL, 0,
                         info, sizeof(DDK_DRIVER_INFO),
                         &returned,
                         NULL);

    CloseHandle(hDevice);
    return ok;
}

/* ------------------------------------------------------------------
 * 设置优化等级
 * ------------------------------------------------------------------ */
BOOL
DdkSetOptimize(
    PCWSTR dosName,
    ULONG  level
    )
{
    HANDLE hDevice;
    BOOL ok = FALSE;
    DDK_OPTIMIZE_REQUEST req;

    if (level > 100) {
        level = 100;
    }

    hDevice = DdkOpenDevice(dosName);
    if (hDevice == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    req.OptimizeLevel = level;

    ok = DeviceIoControl(hDevice,
                         IOCTL_DDK_SET_OPTIMIZE,
                         &req, sizeof(req),
                         NULL, 0,
                         NULL,
                         NULL);

    CloseHandle(hDevice);
    return ok;
}

/* ------------------------------------------------------------------
 * 服务是否已安装
 * ------------------------------------------------------------------ */
BOOL
DdkIsServiceInstalled(
    PCWSTR serviceName
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL exists = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return FALSE;
    }

    svc = OpenServiceW(scm, serviceName, SERVICE_QUERY_STATUS);
    exists = (svc != NULL);

    if (svc != NULL) {
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return exists;
}

/* ------------------------------------------------------------------
 * 查询服务运行状态
 * ------------------------------------------------------------------ */
DWORD
DdkQueryServiceState(
    PCWSTR serviceName
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    SERVICE_STATUS ss;
    DWORD state = 0;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return 0;
    }

    svc = OpenServiceW(scm, serviceName, SERVICE_QUERY_STATUS);
    if (svc != NULL) {
        if (QueryServiceStatus(svc, &ss)) {
            state = ss.dwCurrentState;
        }
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return state;
}

/* ------------------------------------------------------------------
 * 安装内核驱动服务（自启动：SERVICE_SYSTEM_START）
 * ------------------------------------------------------------------ */
BOOL
DdkInstallKernelService(
    PCWSTR serviceName,
    PCWSTR displayName,
    PCWSTR sysPath
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL ok = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (scm == NULL) {
        return FALSE;
    }

    svc = CreateServiceW(scm,
                         serviceName,
                         displayName,
                         SERVICE_ALL_ACCESS,
                         SERVICE_KERNEL_DRIVER,
                         SERVICE_SYSTEM_START,      /* 自启动 */
                         SERVICE_ERROR_NORMAL,
                         sysPath,
                         NULL, NULL, NULL, NULL, NULL);

    if (svc != NULL) {
        CloseServiceHandle(svc);
        ok = TRUE;
    }

    CloseServiceHandle(scm);
    return ok;
}

/* ------------------------------------------------------------------
 * 安装用户态服务（自启动：SERVICE_AUTO_START）
 * ------------------------------------------------------------------ */
BOOL
DdkInstallWin32Service(
    PCWSTR serviceName,
    PCWSTR displayName,
    PCWSTR binPath
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL ok = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (scm == NULL) {
        return FALSE;
    }

    svc = CreateServiceW(scm,
                         serviceName,
                         displayName,
                         SERVICE_ALL_ACCESS,
                         SERVICE_WIN32_OWN_PROCESS,
                         SERVICE_AUTO_START,        /* 自启动 */
                         SERVICE_ERROR_NORMAL,
                         binPath,
                         NULL, NULL, NULL, NULL, NULL);

    if (svc != NULL) {
        CloseServiceHandle(svc);
        ok = TRUE;
    }

    CloseServiceHandle(scm);
    return ok;
}

/* ------------------------------------------------------------------
 * 启动服务（已在运行也视为成功）
 * ------------------------------------------------------------------ */
BOOL
DdkStartService(
    PCWSTR serviceName
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL ok = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return FALSE;
    }

    svc = OpenServiceW(scm, serviceName, SERVICE_START | SERVICE_QUERY_STATUS);
    if (svc != NULL) {
        SERVICE_STATUS ss;
        if (StartServiceW(svc, 0, NULL)) {
            ok = TRUE;
        } else {
            /* 已在运行不算失败 */
            ok = (GetLastError() == ERROR_SERVICE_ALREADY_RUNNING);
        }
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ok;
}

/* ------------------------------------------------------------------
 * 停止服务
 * ------------------------------------------------------------------ */
BOOL
DdkStopService(
    PCWSTR serviceName
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL ok = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL) {
        return FALSE;
    }

    svc = OpenServiceW(scm, serviceName, SERVICE_STOP | SERVICE_QUERY_STATUS);
    if (svc != NULL) {
        SERVICE_STATUS ss;
        ok = ControlService(svc, SERVICE_CONTROL_STOP, &ss);
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ok;
}

/* ------------------------------------------------------------------
 * 卸载（删除）服务
 * ------------------------------------------------------------------ */
BOOL
DdkDeleteService(
    PCWSTR serviceName
    )
{
    SC_HANDLE scm;
    SC_HANDLE svc;
    BOOL ok = FALSE;

    scm = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (scm == NULL) {
        return FALSE;
    }

    svc = OpenServiceW(scm, serviceName, DELETE);
    if (svc != NULL) {
        ok = DeleteService(svc);
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    return ok;
}
