# Daniel Deeplimbo-k x64

Daniel Deeplimbo-k x64 is a QEMU-based Android x86/x64 emulator built on Limbo Emulator Plus, featuring custom Dance deep CPU and GPU options with full 64-bit support.

## Features

### Dance deep CPU series

- **Dance deep R1-680** — heavily optimized instruction set, 64-bit
- **Dance deep R1-778G** — boosted frequency (1.2 GHz), major instruction-set upgrade, 64-bit

### Dance deep GPU series

- **Dance deep dfs1** — configurable video memory, with a dedicated GPU sub-menu
- **Dance Guitar1** — large performance boost (requires the MSVG driver from the official site)
- **Dance Guitar1-K** — boosted to 1 GHz, using the host device's GPU

### Highlights

- Full 64-bit support for both CPU and GPU
- Custom-designed app icon
- Clean, simplified user interface

## Build

The prebuilt QEMU native libraries are already bundled in `limbo-android-x86/src/plus/jniLibs/`, so the project builds out of the box.

1. Open the project in Android Studio (JDK 17 recommended).
2. Let Gradle sync.
3. Build the `limbo-android-x86` module to produce the x86/x64 APK.

## Credits

Created by **Daniel爱玩蛋仔** and **DeepSeek V4 Pro**.

This project is open source and based on [Limbo Emulator Plus](https://github.com/QwQIsHidden/LimboEmulatorPlus), a port of QEMU for Android.

## License

GPL-2.0 (see [LICENSE](LICENSE)).

I am from China.
