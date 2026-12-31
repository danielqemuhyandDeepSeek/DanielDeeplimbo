/*
 * virtio-gpu-protocol.h — Windows 客户机显卡驱动 接口骨架（MSVG 驱动，客户机端）
 *
 * 本文件是「接口契约」骨架，只定义类型和函数签名，不含实现。
 * 它描述客户机（Windows/Linux 里的 virtio-gpu 驱动）与宿主端（QEMU + virglrenderer）
 * 之间的 3D 命令协议与回调接口。客户机驱动和宿主端 virglrenderer 必须遵守同一份
 * 协议才能正确对接。
 *
 * 参考来源：
 *   - QEMU 5.1.0 include/standard-headers/linux/virtio_gpu.h（协议）
 *   - virglrenderer 0.8.2 src/virglrenderer.h（宿主端回调接口）
 *
 * 注意：本骨架不实现客户机端 3D 驱动（viogpu 3D 为实验性，见
 * ../../../../../../docs/Windows-VirtIO-GPU-Driver.md）。
 */
#ifndef VIRTIO_GPU_PROTOCOL_H
#define VIRTIO_GPU_PROTOCOL_H

#include <stdint.h>

/* ------------------------------------------------------------------ */
/* 1. virtio-gpu 3D 命令枚举                                           */
/*    客户机驱动 → 宿主端 的控制命令。值必须与 virtio-gpu 协议一致。    */
/* ------------------------------------------------------------------ */
enum virtio_gpu_cmd {
    /* 2D 命令（略，见 virtio_gpu.h） */
    VIRTIO_GPU_CMD_RESOURCE_UNREF = 0x0106,
    VIRTIO_GPU_CMD_SET_SCANOUT = 0x0107,

    /* ---- 3D 命令（本骨架重点） ---- */
    VIRTIO_GPU_CMD_CTX_CREATE = 0x0200,          /* 创建 GL 上下文 */
    VIRTIO_GPU_CMD_CTX_DESTROY,                  /* 销毁 GL 上下文 */
    VIRTIO_GPU_CMD_CTX_ATTACH_RESOURCE,          /* 上下文绑定资源 */
    VIRTIO_GPU_CMD_CTX_DETACH_RESOURCE,          /* 上下文解绑资源 */
    VIRTIO_GPU_CMD_RESOURCE_CREATE_3D,           /* 创建 3D 资源 */
    VIRTIO_GPU_CMD_TRANSFER_TO_HOST_3D,          /* 3D 数据上传 */
    VIRTIO_GPU_CMD_TRANSFER_FROM_HOST_3D,        /* 3D 数据读回 */
    VIRTIO_GPU_CMD_SUBMIT_3D,                    /* 提交 3D 命令流（核心） */
};

/* virgl 能力集（capset），客户机驱动据此判断 3D 是否可用 */
#define VIRTIO_GPU_CAPSET_VIRGL   1
#define VIRTIO_GPU_CAPSET_VIRGL2  2

/* ------------------------------------------------------------------ */
/* 2. virtio-gpu 3D 命令结构体                                          */
/*    这些是客户机驱动通过 virtqueue 发给宿主端的报文格式。             */
/* ------------------------------------------------------------------ */

/* 控制命令公共头 */
struct virtio_gpu_ctrl_hdr {
    uint32_t type;       /* enum virtio_gpu_cmd */
    uint32_t flags;
    uint64_t fence_id;   /* fence 用于同步，宿主端完成后回写 */
    uint32_t ctx_id;     /* 3D 命令所属的 GL 上下文 */
    uint32_t padding;
};

/* 3D 包围盒（用于 transfer 命令的读写区域） */
struct virtio_gpu_box {
    uint32_t x, y, z;
    uint32_t w, h, d;
};

/* VIRTIO_GPU_CMD_CTX_CREATE */
struct virtio_gpu_ctx_create {
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t nlen;              /* debug_name 有效长度 */
    uint32_t padding;
    char debug_name[64];        /* 上下文名（调试用） */
};

/* VIRTIO_GPU_CMD_RESOURCE_CREATE_3D */
#define VIRTIO_GPU_RESOURCE_FLAG_Y_0_TOP (1 << 0)
struct virtio_gpu_resource_create_3d {
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t resource_id;
    uint32_t target;            /* GL 纹理目标（GL_TEXTURE_2D 等） */
    uint32_t format;            /* virgl 格式 */
    uint32_t bind;              /* 绑定类型（VIRGL_RES_BIND_*） */
    uint32_t width;
    uint32_t height;
    uint32_t depth;
    uint32_t array_size;
    uint32_t last_level;
    uint32_t nr_samples;
    uint32_t flags;
    uint32_t padding;
};

/* VIRTIO_GPU_CMD_TRANSFER_TO/FROM_HOST_3D */
struct virtio_gpu_transfer_host_3d {
    struct virtio_gpu_ctrl_hdr hdr;
    struct virtio_gpu_box box;
    uint64_t offset;
    uint32_t resource_id;
    uint32_t level;
    uint32_t stride;
    uint32_t layer_stride;
};

/* VIRTIO_GPU_CMD_SUBMIT_3D */
struct virtio_gpu_cmd_submit {
    struct virtio_gpu_ctrl_hdr hdr;
    uint32_t size;              /* 命令流字节数 */
    uint32_t padding;
    /* 之后紧跟着 size 字节的 virgl 命令流（VirGL command stream） */
};

/* ------------------------------------------------------------------ */
/* 3. 宿主端回调接口（QEMU 实现，virglrenderer 调用）                   */
/*    与 virglrenderer.h 中的 struct virgl_renderer_callbacks 一致。    */
/* ------------------------------------------------------------------ */
typedef void *virgl_renderer_gl_context;

struct virgl_renderer_gl_ctx_param {
    int version;
    bool shared;
    int major_ver;
    int minor_ver;
};

#define VIRGL_RENDERER_CALLBACKS_VERSION 2

/* virglrenderer 通过这组回调向宿主端（QEMU）要 GL 能力、汇报进度 */
struct virgl_renderer_callbacks {
    int version;

    /* fence 完成时回调：客户机驱动会等到 fence 才继续 */
    void (*write_fence)(void *cookie, uint32_t fence);

    /* 创建/销毁/切换 GL 上下文（宿主端负责实际的 EGL 上下文管理） */
    virgl_renderer_gl_context (*create_gl_context)(
        void *cookie, int scanout_idx, struct virgl_renderer_gl_ctx_param *param);
    void (*destroy_gl_context)(void *cookie, virgl_renderer_gl_context ctx);
    int (*make_current)(void *cookie, int scanout_idx, virgl_renderer_gl_context ctx);

    /* v2：返回 DRM fd（宿主端 render node），配合 VIRGL_RENDERER_USE_EGL */
    int (*get_drm_fd)(void *cookie);
};

/* 宿主端 virglrenderer 的初始化 flags */
#define VIRGL_RENDERER_USE_EGL        1
#define VIRGL_RENDERER_USE_SURFACELESS (1 << 3)
#define VIRGL_RENDERER_USE_GLES       (1 << 4)

/* ------------------------------------------------------------------ */
/* 4. 命令处理函数签名骨架（QEMU 侧 virtio-gpu-3d.c 如何对接）          */
/*    客户机驱动发来的 3D 命令，最终被转成 virgl_renderer_* 调用。      */
/* ------------------------------------------------------------------ */

/* 初始化 virglrenderer（宿主端启动时调用一次） */
/*   virgl_renderer_init(cookie, VIRGL_RENDERER_USE_EGL |
 *                       VIRGL_RENDERER_USE_SURFACELESS |
 *                       VIRGL_RENDERER_USE_GLES,
 *                       &callbacks);                                   */

/* 各 3D 命令的处理骨架（实现见 QEMU hw/display/virtio-gpu-3d.c） */
void virgl_cmd_context_create(uint32_t ctx_id, uint32_t nlen, const char *name);
void virgl_cmd_context_destroy(uint32_t ctx_id);
void virgl_cmd_resource_create_3d(const struct virtio_gpu_resource_create_3d *cmd);
void virgl_cmd_resource_unref(uint32_t resource_id);
void virgl_cmd_submit_3d(uint32_t ctx_id, const void *buffer, uint32_t size);
void virgl_cmd_transfer_to_host_3d(const struct virtio_gpu_transfer_host_3d *cmd);
void virgl_cmd_transfer_from_host_3d(const struct virtio_gpu_transfer_host_3d *cmd);

#endif /* VIRTIO_GPU_PROTOCOL_H */
