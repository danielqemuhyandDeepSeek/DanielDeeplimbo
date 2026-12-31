/*
 * driver.c  (ddk_cpu.sys)
 * ------------------------------------------------------------------
 * Daniel Deeplimbo-k x64 — "Dance deep R1" CPU 软件驱动 (WDM legacy)
 *
 * 这是一个"软件驱动"(software driver)：它不绑定真实 PnP 硬件，而是以
 * legacy kernel-mode service 的形式加载进内核，创建一个设备对象和符号
 * 链接，供用户态工具（DDKDriverManager / DDKOptimizeManager 等）通过
 * CreateFile + DeviceIoControl 查询品牌信息、优化等级与运行状态。
 *
 * 编译环境：Visual Studio 2013 + WDK 8.1（目标平台 x64，TargetVersion Windows 7）
 * 安装方式：install.bat（sc create + sc start），或右键 INF 安装。
 * ------------------------------------------------------------------
 */

#include <ntddk.h>
#include <ntstrsafe.h>

#include "..\..\shared\ddk_protocol.h"
#include "..\..\shared\ddk_brand.h"

/* ------------------------------------------------------------------
 * 设备扩展：存放设备对象指针与驱动信息快照
 * ------------------------------------------------------------------ */
typedef struct _DDK_DEVICE_EXTENSION {
    PDEVICE_OBJECT DeviceObject;
    DDK_DRIVER_INFO Info;
} DDK_DEVICE_EXTENSION, *PDDK_DEVICE_EXTENSION;

/* 前向声明 */
DRIVER_UNLOAD  DdkUnload;
DRIVER_DISPATCH DdkCreateClose;
DRIVER_DISPATCH DdkDeviceControl;

/* ------------------------------------------------------------------
 * 用品牌信息填充驱动信息结构
 * ------------------------------------------------------------------ */
static NTSTATUS
DdkBuildInfo(
    PDDK_DEVICE_EXTENSION Extension
    )
{
    NTSTATUS status;

    RtlZeroMemory(&Extension->Info, sizeof(Extension->Info));

    status = RtlStringCchCopyW(Extension->Info.DriverName, DDK_NAME_MAX, DDK_CPU_DRIVER_NAME);
    if (!NT_SUCCESS(status)) return status;

    status = RtlStringCchCopyW(Extension->Info.DeviceModel, DDK_NAME_MAX, DDK_CPU_MODEL_COMBINED);
    if (!NT_SUCCESS(status)) return status;

    status = RtlStringCchCopyW(Extension->Info.Version, DDK_VERSION_MAX, DDK_BRAND_VERSION);
    if (!NT_SUCCESS(status)) return status;

    status = RtlStringCchCopyW(Extension->Info.Brand, DDK_BRAND_MAX, DDK_BRAND_NAME);
    if (!NT_SUCCESS(status)) return status;

    Extension->Info.OptimizeLevel = 0;
    Extension->Info.Status = 1; /* 运行中 */

    return STATUS_SUCCESS;
}

/* ------------------------------------------------------------------
 * IRP_MJ_CREATE / IRP_MJ_CLOSE
 * ------------------------------------------------------------------ */
NTSTATUS
DdkCreateClose(
    PDEVICE_OBJECT DeviceObject,
    PIRP           Irp
    )
{
    UNREFERENCED_PARAMETER(DeviceObject);

    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

/* ------------------------------------------------------------------
 * IRP_MJ_DEVICE_CONTROL
 *   IOCTL_DDK_GET_INFO      -> 返回 DDK_DRIVER_INFO
 *   IOCTL_DDK_GET_STATUS    -> 返回 DDK_DRIVER_INFO
 *   IOCTL_DDK_SET_OPTIMIZE  -> 设置优化等级(输入 DDK_OPTIMIZE_REQUEST)
 * ------------------------------------------------------------------ */
NTSTATUS
DdkDeviceControl(
    PDEVICE_OBJECT DeviceObject,
    PIRP           Irp
    )
{
    PIO_STACK_LOCATION irpSp = IoGetCurrentIrpStackLocation(Irp);
    PDDK_DEVICE_EXTENSION ext = (PDDK_DEVICE_EXTENSION)DeviceObject->DeviceExtension;
    ULONG ioctl = irpSp->Parameters.DeviceIoControl.IoControlCode;
    ULONG inLen  = irpSp->Parameters.DeviceIoControl.InputBufferLength;
    ULONG outLen = irpSp->Parameters.DeviceIoControl.OutputBufferLength;
    ULONG info = 0;
    NTSTATUS status = STATUS_SUCCESS;

    switch (ioctl) {

    case IOCTL_DDK_GET_INFO:
    case IOCTL_DDK_GET_STATUS:
        if (outLen < sizeof(DDK_DRIVER_INFO)) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        RtlCopyMemory(Irp->AssociatedIrp.SystemBuffer,
                      &ext->Info, sizeof(DDK_DRIVER_INFO));
        info = sizeof(DDK_DRIVER_INFO);
        break;

    case IOCTL_DDK_SET_OPTIMIZE: {
        PDDK_OPTIMIZE_REQUEST req =
            (PDDK_OPTIMIZE_REQUEST)Irp->AssociatedIrp.SystemBuffer;
        if (inLen < sizeof(DDK_OPTIMIZE_REQUEST)) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        if (req->OptimizeLevel > 100) {
            status = STATUS_INVALID_PARAMETER;
            break;
        }
        ext->Info.OptimizeLevel = req->OptimizeLevel;
        break;
    }

    default:
        status = STATUS_INVALID_DEVICE_REQUEST;
        break;
    }

    Irp->IoStatus.Status = status;
    Irp->IoStatus.Information = info;
    IoCompleteRequest(Irp, IO_NO_INCREMENT);
    return status;
}

/* ------------------------------------------------------------------
 * DriverUnload：删除符号链接与设备对象
 * ------------------------------------------------------------------ */
VOID
DdkUnload(
    PDRIVER_OBJECT DriverObject
    )
{
    PDEVICE_OBJECT deviceObject = DriverObject->DeviceObject;
    UNICODE_STRING symLink;

    if (deviceObject != NULL) {
        RtlInitUnicodeString(&symLink, DDK_CPU_SYMLINK_NAME);
        IoDeleteSymbolicLink(&symLink);
        IoDeleteDevice(deviceObject);
    }
}

/* ------------------------------------------------------------------
 * DriverEntry
 * ------------------------------------------------------------------ */
NTSTATUS
DriverEntry(
    PDRIVER_OBJECT DriverObject,
    PUNICODE_STRING RegistryPath
    )
{
    NTSTATUS status;
    PDEVICE_OBJECT deviceObject = NULL;
    PDDK_DEVICE_EXTENSION ext;
    UNICODE_STRING devName;
    UNICODE_STRING symLink;

    UNREFERENCED_PARAMETER(RegistryPath);

    RtlInitUnicodeString(&devName,  DDK_CPU_DEVICE_NAME);
    RtlInitUnicodeString(&symLink, DDK_CPU_SYMLINK_NAME);

    /* 创建设备对象 */
    status = IoCreateDevice(DriverObject,
                            sizeof(DDK_DEVICE_EXTENSION),
                            &devName,
                            DDK_DEVICE_TYPE,
                            0,
                            FALSE,
                            &deviceObject);
    if (!NT_SUCCESS(status)) {
        return status;
    }

    ext = (PDDK_DEVICE_EXTENSION)deviceObject->DeviceExtension;
    ext->DeviceObject = deviceObject;

    status = DdkBuildInfo(ext);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(deviceObject);
        return status;
    }

    /* 创建符号链接，供用户态 \\.\DDKCpu 打开 */
    status = IoCreateSymbolicLink(&symLink, &devName);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(deviceObject);
        return status;
    }

    /* 注册分发函数 */
    DriverObject->MajorFunction[IRP_MJ_CREATE]         = DdkCreateClose;
    DriverObject->MajorFunction[IRP_MJ_CLOSE]          = DdkCreateClose;
    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DdkDeviceControl;
    DriverObject->DriverUnload                         = DdkUnload;

    return STATUS_SUCCESS;
}
