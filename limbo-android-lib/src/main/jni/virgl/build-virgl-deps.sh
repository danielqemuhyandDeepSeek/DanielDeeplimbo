#!/bin/bash
#
# build-virgl-deps.sh — 交叉编译独立显卡（VirGL/MSVG）依赖链
#
# 产出三个 .so（arm64-v8a），供 QEMU 链接，最终打包进 APK 的 jniLibs：
#   libvirglrenderer.so   VirGL 渲染核心（自研独立显卡 .so 本体）
#   libepoxy.so           OpenGL/EGL 函数动态加载器
#   libdrm.so             DRM 接口库（virglrenderer 的硬依赖声明）
#
# 用法：
#   NDK_ROOT=/path/to/android-ndk-r23b ./build-virgl-deps.sh
#
# 依赖：
#   - Android NDK r23b（含 clang，本脚本用 aarch64-linux-android24-clang）
#   - meson >= 0.61 和 ninja（Ubuntu: apt install meson ninja-build）
#   - pkg-config
#
# 说明：
#   Android NDK 没有 gbm（mesa 图形栈的一部分），所以对 virglrenderer 打了
#   一个 patch（见 patches/virglrenderer-0.8.2-android.patch），把 gbm 换成
#   空 stub，强制走 EGL surfaceless 路径（手机 GPU 用 EGL，不需要 gbm）。
#
set -euo pipefail

# ---- 配置 ---------------------------------------------------------------
NDK_ROOT="${NDK_ROOT:-}"
if [ -z "$NDK_ROOT" ]; then
    echo "错误：请设置 NDK_ROOT 指向 android-ndk-r23b 目录" >&2
    echo "  例如: NDK_ROOT=/opt/android-ndk-r23b $0" >&2
    exit 1
fi

API=24
ABI=arm64-v8a
CLANG_TRIPLE="aarch64-linux-android${API}"

# 脚本所在目录 = jni/virgl/
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
JNI_ROOT="$(dirname "$SCRIPT_DIR")"
PATCH_DIR="$JNI_ROOT/patches"
PREBUILT_DIR="$SCRIPT_DIR/prebuilt/$ABI"
WORK_DIR="$SCRIPT_DIR/.build"
PKGDIR="$PREBUILT_DIR/lib/pkgconfig"

NDK_BIN="$NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
NDK_SYSROOT="$NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/sysroot"

# 源码版本与下载地址
LIBDRM_VER=2.4.107
LIBDRM_URL="https://dri.freedesktop.org/libdrm/libdrm-${LIBDRM_VER}.tar.xz"
LIBEPOXY_VER=1.5.10
LIBEPOXY_URL="https://codeload.github.com/anholt/libepoxy/tar.gz/refs/tags/${LIBEPOXY_VER}"
VIRGL_VER=0.8.2
VIRGL_URL="https://gitlab.freedesktop.org/virgl/virglrenderer/-/archive/virglrenderer-${VIRGL_VER}/virglrenderer-virglrenderer-${VIRGL_VER}.tar.gz"

echo "==> 检查 NDK 工具链"
test -x "$NDK_BIN/${CLANG_TRIPLE}-clang" || { echo "未找到 ${CLANG_TRIPLE}-clang"; exit 1; }
command -v meson >/dev/null || { echo "未找到 meson（apt install meson）"; exit 1; }
command -v ninja >/dev/null || { echo "未找到 ninja（apt install ninja-build）"; exit 1; }

mkdir -p "$WORK_DIR" "$PREBUILT_DIR/lib/pkgconfig" "$PREBUILT_DIR/include"

# ---- 下载源码 -----------------------------------------------------------
download() {
    local url="$1" out="$2"
    if [ -f "$out" ]; then
        echo "    已存在: $out"
    else
        echo "    下载: $url"
        curl -sL -o "$out" "$url"
    fi
}

cd "$WORK_DIR"
download "$LIBDRM_URL" "libdrm.tar.xz"
download "$LIBEPOXY_URL" "libepoxy.tar.gz"
download "$VIRGL_URL" "virglrenderer.tar.gz"

# ---- 解压 ---------------------------------------------------------------
[ -d libdrm ] || { mkdir -p libdrm && tar -xJf libdrm.tar.xz -C libdrm --strip-components=1; }
[ -d libepoxy ] || { mkdir -p libepoxy && tar -xzf libepoxy.tar.gz -C libepoxy --strip-components=1; }
[ -d virglrenderer ] || { mkdir -p virglrenderer && tar -xzf virglrenderer.tar.gz -C virglrenderer --strip-components=1; }

# ---- 打 patch（去掉 gbm 依赖） ------------------------------------------
if [ ! -f virglrenderer/.patched ]; then
    echo "==> 给 virglrenderer 打 Android patch"
    (cd virglrenderer && patch -p1 < "$PATCH_DIR/virglrenderer-0.8.2-android.patch")
    touch virglrenderer/.patched
fi

# ---- 生成 meson cross file ----------------------------------------------
CROSS_FILE="$WORK_DIR/android-arm64-cross.txt"
cat > "$CROSS_FILE" <<EOF
[binaries]
c = '$NDK_BIN/${CLANG_TRIPLE}-clang'
cpp = '$NDK_BIN/${CLANG_TRIPLE}-clang++'
ar = '$NDK_BIN/llvm-ar'
strip = '$NDK_BIN/llvm-strip'
ranlib = '$NDK_BIN/llvm-ranlib'
pkgconfig = '/usr/bin/pkg-config'

[built-in options]
c_args = ['-fPIC', '-Wno-error', '-Wno-unused-parameter']
c_link_args = ['-fPIC']
b_lundef = false

[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'armv8-a'
endian = 'little'

[properties]
needs_exe_wrapper = true
EOF

# NDK 的 EGL/GLES 是系统库，没有 .pc 文件，补两个 stub
cat > "$PKGDIR/egl.pc" <<EOF
prefix=$NDK_SYSROOT/usr
libdir=\${prefix}/lib/aarch64-linux-android/${API}
includedir=\${prefix}/include
Name: egl
Description: Android EGL (NDK sysroot)
Version: 1.5
Libs: -L\${libdir} -lEGL
Cflags: -I\${includedir}
EOF
cat > "$PKGDIR/gl.pc" <<EOF
prefix=$NDK_SYSROOT/usr
libdir=\${prefix}/lib/aarch64-linux-android/${API}
includedir=\${prefix}/include
Name: gl
Description: Android OpenGL ES (GLESv2, NDK sysroot)
Version: 3.2
Libs: -L\${libdir} -lGLESv2
Cflags: -I\${includedir}
EOF

export PKG_CONFIG_LIBDIR="$PKGDIR"

# ---- 编译 libdrm --------------------------------------------------------
echo "==> 编译 libdrm ${LIBDRM_VER}"
if [ ! -f "$PREBUILT_DIR/lib/libdrm.so" ]; then
    cd "$WORK_DIR/libdrm"
    rm -rf build
    meson setup build --cross-file "$CROSS_FILE" \
        -Dlibkms=false -Dintel=false -Dradeon=false -Damdgpu=false -Dnouveau=false \
        -Dvmwgfx=false -Domap=false -Dexynos=false -Dfreedreno=false -Dtegra=false \
        -Detnaviv=false -Dcairo-tests=false -Dman-pages=false -Dvalgrind=false \
        -Dfreedreno-kgsl=false -Dinstall-test-programs=false -Dudev=false \
        --prefix "$PREBUILT_DIR"
    ninja -C build
    ninja -C build install
fi

# ---- 编译 libepoxy ------------------------------------------------------
echo "==> 编译 libepoxy ${LIBEPOXY_VER}"
if [ ! -f "$PREBUILT_DIR/lib/libepoxy.so" ]; then
    cd "$WORK_DIR/libepoxy"
    rm -rf build
    meson setup build --cross-file "$CROSS_FILE" \
        -Dglx=no -Degl=yes -Dx11=false -Dtests=false -Ddocs=false \
        --prefix "$PREBUILT_DIR"
    ninja -C build
    ninja -C build install
fi

# ---- 编译 virglrenderer -------------------------------------------------
echo "==> 编译 virglrenderer ${VIRGL_VER}"
if [ ! -f "$PREBUILT_DIR/lib/libvirglrenderer.so" ]; then
    cd "$WORK_DIR/virglrenderer"
    rm -rf build
    meson setup build --cross-file "$CROSS_FILE" \
        -Dplatforms=egl -Dgbm_allocation=false -Dtests=false \
        --prefix "$PREBUILT_DIR"
    ninja -C build
    ninja -C build install
fi

# ---- 修正 .pc 的 prefix（meson 会写成本机绝对路径） ---------------------
sed -i "s#^prefix=.*#prefix=$PREBUILT_DIR#" \
    "$PKGDIR/libdrm.pc" "$PKGDIR/libdrm_vc4.pc" \
    "$PKGDIR/epoxy.pc" "$PKGDIR/virglrenderer.pc"

echo ""
echo "==> 完成！产物位于:"
echo "   $PREBUILT_DIR/lib/libvirglrenderer.so"
echo "   $PREBUILT_DIR/lib/libepoxy.so"
echo "   $PREBUILT_DIR/lib/libdrm.so"
echo ""
echo "接下来重新编译 QEMU（会自动用 virglrenderer.pc 启用 virgl）:"
echo "   cd $JNI_ROOT && make limbo BUILD_HOST=$ABI BUILD_GUEST=x86_64-softmmu"
