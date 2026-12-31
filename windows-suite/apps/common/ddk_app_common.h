/*
 * ddk_app_common.h
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 用户态公共库（4 个程序共用）
 *
 * 封装：
 *   1) 打开驱动设备 + DeviceIoControl 通信
 *   2) 驱动服务管理（查询/安装/卸载/启动/停止）
 * ------------------------------------------------------------------
 */

#ifndef DDK_APP_COMMON_H
#define DDK_APP_COMMON_H

#include <windows.h>
#include "../../shared/ddk_protocol.h"
#include "../../shared/ddk_brand.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------
 * 设备通信
 * ------------------------------------------------------------------ */

/* 打开驱动设备（dosName 形如 \\.\DDKGpu），失败返回 INVALID_HANDLE_VALUE */
HANDLE DdkOpenDevice(PCWSTR dosName);

/* 查询驱动信息，成功返回 TRUE */
BOOL DdkGetDriverInfo(PCWSTR dosName, PDDK_DRIVER_INFO info);

/* 设置优化等级(0..100)，成功返回 TRUE */
BOOL DdkSetOptimize(PCWSTR dosName, ULONG level);

/* ------------------------------------------------------------------
 * 服务管理（服务名形如 L"DDKGpu" / L"SystemSysService"）
 * ------------------------------------------------------------------ */

/* 服务是否已安装（存在注册表项） */
BOOL DdkIsServiceInstalled(PCWSTR serviceName);

/* 查询服务运行状态，返回 SERVICE_* 常量；服务不存在返回 0 */
DWORD DdkQueryServiceState(PCWSTR serviceName);

/* 安装内核驱动服务（type=SERVICE_KERNEL_DRIVER, start=SERVICE_SYSTEM_START 自启动） */
BOOL DdkInstallKernelService(PCWSTR serviceName, PCWSTR displayName, PCWSTR sysPath);

/* 安装用户态服务（type=SERVICE_WIN32_OWN_PROCESS, start=SERVICE_AUTO_START 自启动） */
BOOL DdkInstallWin32Service(PCWSTR serviceName, PCWSTR displayName, PCWSTR binPath);

/* 启动服务（已在运行视为成功） */
BOOL DdkStartService(PCWSTR serviceName);

/* 停止服务 */
BOOL DdkStopService(PCWSTR serviceName);

/* 卸载（删除）服务 */
BOOL DdkDeleteService(PCWSTR serviceName);

#ifdef __cplusplus
}
#endif

#endif /* DDK_APP_COMMON_H */
