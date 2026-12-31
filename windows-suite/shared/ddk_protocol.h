/*
 * ddk_protocol.h
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 驱动协议头文件（内核驱动 与 用户态程序 共用）
 *
 * 本头文件不 include 任何系统头文件，调用方必须先 include：
 *   内核驱动 : #include <ntddk.h>
 *   用户态   : #include <windows.h>   (会自动带上 winioctl.h)
 * 以保证 WCHAR / ULONG / CTL_CODE / FILE_DEVICE_UNKNOWN 等符号已定义。
 * ------------------------------------------------------------------
 */

#ifndef DDK_PROTOCOL_H
#define DDK_PROTOCOL_H

/* ------------------------------------------------------------------
 * 驱动设备类型
 * 这些是"软件驱动"(software driver)，不绑定真实 PnP 硬件，
 * 因此设备类型使用 FILE_DEVICE_UNKNOWN。
 * ------------------------------------------------------------------ */
#define DDK_DEVICE_TYPE FILE_DEVICE_UNKNOWN

/* ------------------------------------------------------------------
 * IOCTL 控制码
 *   IOCTL_DDK_GET_INFO     查询驱动信息(品牌/型号/版本/优化等级)
 *   IOCTL_DDK_GET_STATUS   查询运行状态
 *   IOCTL_DDK_SET_OPTIMIZE 设置优化等级
 * ------------------------------------------------------------------ */
#define IOCTL_DDK_GET_INFO     CTL_CODE(DDK_DEVICE_TYPE, 0x800, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_DDK_GET_STATUS   CTL_CODE(DDK_DEVICE_TYPE, 0x801, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_DDK_SET_OPTIMIZE CTL_CODE(DDK_DEVICE_TYPE, 0x802, METHOD_BUFFERED, FILE_ANY_ACCESS)

/* 字符串长度上限 */
#define DDK_NAME_MAX    64
#define DDK_VERSION_MAX 32
#define DDK_BRAND_MAX   64

/* ------------------------------------------------------------------
 * 驱动信息结构（IOCTL_DDK_GET_INFO / IOCTL_DDK_GET_STATUS 的输出）
 * ------------------------------------------------------------------ */
typedef struct _DDK_DRIVER_INFO {
    WCHAR DriverName[DDK_NAME_MAX];    /* 驱动显示名 */
    WCHAR DeviceModel[DDK_NAME_MAX];   /* 设备型号 */
    WCHAR Version[DDK_VERSION_MAX];    /* 版本号 */
    WCHAR Brand[DDK_BRAND_MAX];        /* 品牌 */
    ULONG OptimizeLevel;               /* 优化等级 0..100 */
    ULONG Status;                      /* 0=未运行 1=运行中 */
    ULONG Reserved[4];                 /* 保留 */
} DDK_DRIVER_INFO, *PDDK_DRIVER_INFO;

/* ------------------------------------------------------------------
 * 优化等级设置请求（IOCTL_DDK_SET_OPTIMIZE 的输入）
 * ------------------------------------------------------------------ */
typedef struct _DDK_OPTIMIZE_REQUEST {
    ULONG OptimizeLevel;               /* 要设置的优化等级 0..100 */
} DDK_OPTIMIZE_REQUEST, *PDDK_OPTIMIZE_REQUEST;

/* ------------------------------------------------------------------
 * 设备名 / 符号链接名
 *   内核侧设备名 : \Device\DDKxxx
 *   符号链接名   : \DosDevices\DDKxxx
 *   用户态打开名 : \\.\DDKxxx
 * ------------------------------------------------------------------ */
#define DDK_GPU_DEVICE_NAME   L"\\Device\\DDKGpu"
#define DDK_GPU_SYMLINK_NAME  L"\\DosDevices\\DDKGpu"
#define DDK_GPU_DOS_NAME      L"\\\\.\\DDKGpu"

#define DDK_CPU_DEVICE_NAME   L"\\Device\\DDKCpu"
#define DDK_CPU_SYMLINK_NAME  L"\\DosDevices\\DDKCpu"
#define DDK_CPU_DOS_NAME      L"\\\\.\\DDKCpu"

#define DDK_NET_DEVICE_NAME   L"\\Device\\DDKNet"
#define DDK_NET_SYMLINK_NAME  L"\\DosDevices\\DDKNet"
#define DDK_NET_DOS_NAME      L"\\\\.\\DDKNet"

/* ------------------------------------------------------------------
 * Windows 服务名（CreateService / sc 命令使用）
 * ------------------------------------------------------------------ */
#define DDK_GPU_SERVICE_NAME   L"DDKGpu"
#define DDK_CPU_SERVICE_NAME   L"DDKCpu"
#define DDK_NET_SERVICE_NAME   L"DDKNet"
#define DDK_SYSSERVICE_NAME    L"SystemSysService"

#endif /* DDK_PROTOCOL_H */
