# Windows 客户机 virtio-gpu 显卡驱动 — 方案说明与接口骨架

> 本文档解释「Daniel Deeplimbo-k x64」模拟器的独立显卡（MSVG）驱动为什么分两层、
> Windows 客户机这一层为什么是实验性的、以及该用什么工具编译。配套接口骨架见
> `windows-guest/virtio-gpu-protocol.h`。

---

## 1. 显卡驱动是「两层」，不是一个东西

模拟器里的显卡加速链路，从内到外是两层，必须分开看：

```
[手机 / Android 宿主]                              [模拟出来的客户机]
┌───────────────────────────┐                    ┌─────────────────────┐
│ Limbo App (Java)          │                    │  Windows / Linux    │
│   └─ QEMU (libqemu-*.so)  │                    │    └─ virtio-gpu    │
│       └─ libvirglrenderer.so  ← 宿主端（已做）  │        驱动（未做） │
│           └─ libepoxy.so       ← 宿主端（已做）  │                     │
│               └─ 手机 GPU (Mali/Adreno)          │                     │
└───────────────────────────┘                    └─────────────────────┘
          ▲ 宿主端 = Android .so，NDK 交叉编译            ▲ 客户机端 = Windows 驱动，WDK 编译
```

| 层 | 是什么 | 编译工具 | 本项目状态 |
|----|--------|---------|-----------|
| **宿主端** | `libvirglrenderer.so`，把客户机的 OpenGL 调用翻译后交给手机 GPU | NDK（clang）交叉编译 | ✅ 已完成 |
| **客户机端** | 装进 Windows 里的 virtio-gpu 驱动（`viogpu`） | WDK（Windows 驱动工具包） | ⏸️ 仅方案+骨架 |

**关键**：两层都要有，3D 加速才完整。宿主端已经编译出来（`libvirglrenderer.so` + `libepoxy.so`），
客户机端（Windows 里的驱动）是另一套完全不同的代码，用完全不同的工具链。

---

## 2. 宿主端（已完成，本次交付）

已经交叉编译出三个 `.so`，放进 `jniLibs/arm64-v8a/`：

| 文件 | 作用 |
|------|------|
| `libvirglrenderer.so` | VirGL 渲染核心（自研独立显卡 .so 本体，471KB） |
| `libepoxy.so` | OpenGL/EGL 函数动态加载器（virglrenderer 的依赖） |
| `libdrm.so` | DRM 接口库（gbm 被 stub 后实际未链接，保留备用） |

QEMU 已启用 `--enable-virglrenderer`，`virtio-gpu-pci,virgl=on` 会走这条宿主端链路。

---

## 3. 客户机端：为什么 Windows 3D 是实验性的

**硬约束（必须知道，否则白忙）：**

1. **标准 VirGL 协议目前只支持 Linux 客户机**。上游 virglrenderer / QEMU 的官方文档明确：
   Windows 的 virtio-gpu 3D 组件仍在开发、未合入主线。
2. **Windows 的 virtio-gpu 3D 驱动**（virtio-win 项目里的 `viogpu` 3D 分支）是**实验性**的，
   作者原话是"有渲染故障、可能崩溃、风险自负"。
3. 我们 QEMU 是 5.1.0（较老），真正让 Windows 3D 顺畅落地，参考社区的实践（如 `dontknowhy/limbo`
   的 fork）是升级到 **QEMU 11.x + virglrenderer 新版 + Termux ANGLE**，这等于重做整个 native 层。

**结论**：客户机端 3D 驱动（Windows 里的 viogpu 3D）不是"写一段代码就能用"，而是依赖上游
实验性组件 + 大概率蓝屏/花屏。因此本项目**只提供方案 + 接口骨架，不硬写实验代码**。

---

## 4. 编译工具：不是 VS2013

这一点必须纠正：

- **宿主端**（`libvirglrenderer.so`）：用 **NDK r23b + clang** 交叉编译，在 Linux 上跑，
  **VS2013 无法编译**（它只能编 Windows 的 exe/dll，编不了 Android 的 `.so`）。
- **客户机端**（Windows 里的 `viogpu` 驱动）：用 **WDK**（Windows Driver Kit）编译。
  当前 virtio-win 需要 **WDK 10 + Visual Studio 2019/2022**；VS2013（VC12 + WDK 8.1）
  版本太老，无法编译 virtio-win 的驱动。

**你不需要装任何编译器**：宿主端 `.so` 已经在这边的沙箱里用 NDK 编好了，你只下载 APK。
如果将来真要动客户机端驱动，再按 WDK 10 环境准备。

---

## 5. 接口骨架说明

配套文件 `windows-guest/virtio-gpu-protocol.h` 给出了三层接口的定义（只做类型和结构，
不含实现），用于理解驱动对接关系：

1. **virtio-gpu 3D 命令协议**（`VIRTIO_GPU_CMD_CTX_CREATE`、`VIRTIO_GPU_CMD_SUBMIT_3D` 等）——
   这是客户机驱动发给宿主端的命令格式。
2. **virgl 回调接口**（`struct virgl_renderer_callbacks`）—— 这是宿主端 QEMU 要实现的回调，
   virglrenderer 通过它向 QEMU 要 GL context、汇报 fence 完成。
3. **virtio-gpu 3D 命令处理骨架**（函数签名）—— 展示 QEMU 里 `virtio-gpu-3d.c` 如何把客户机
   命令转成 `virgl_renderer_*` 调用。

这个骨架是"接口契约"，客户机端驱动和宿主端 virglrenderer 都遵守同一份协议才能对上。
