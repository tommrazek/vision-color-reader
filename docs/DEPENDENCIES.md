# Dependencies and provenance

The versions below identify the reference hardware and host tools. The owner prepared and installed the default build `VC-FE7608865F79` from revision `7f51eda` on one T106 and confirmed that Zen started. [sources.lock.json](../sources.lock.json) pins three externally supplied archives and identifies the firmware payloads. Version strings and upstream source pins cannot identify every transitive build option of a precompiled package.

## Reader

| Input | Tested identity | Evidence and scope |
| --- | --- | --- |
| [KOReader](https://github.com/koreader/koreader/tree/9efa054ff23fc78e1a825fb8b177877b3ba37f72) | ARM kobov5 `v2026.07.2-444-g9efa054_2026-12-24_kobov5` | Read from the image’s git-rev file. [ARM distribution](https://ota.koreader.rocks/koreader-kobov5-v2026.07.2-444-g9efa054_2026-12-24.tar.xz) is pinned as kobo.tar.xz. Match the digest before applying local changes. |
| [koreader-base](https://github.com/koreader/koreader-base/tree/1c19eea26149170b7679320ee2d4f435b72dd368) | `1c19eea26149` | KOReader checkout submodule. The matched [CREngine gitlink](https://github.com/koreader/crengine/tree/5c7c6e026938a4bc87d0b54bceeee47363e75bbe) is `5c7c6e026938`. These are source pins for the selected KOReader revision. |
| [ZenOS](https://github.com/xZenLabs/zen-os/releases/tag/v4.4.2) | 4.4.2, Zen Mode | ZIP digest checked separately. Version read from the installed plugin metadata. Updates and remote metadata disabled. |
| [LuaJIT](https://github.com/LuaJIT/LuaJIT/tree/b82d612fe6d4d9901e63cb9fb9d7ddd201b03180) · [SQLite](https://www.sqlite.org/) | 2.1.1795877850 · 3.55.0 | Version strings in the checked ARM executables or libraries. |
| [FBInk](https://github.com/NiLuJe/FBInk/tree/ded92fa510c957e0157c92ae83bd5c51af710c05) | `ded92fa510c9` | Both fbink and fbdepth contain ded92fa. The [separate reference checkout](https://github.com/NiLuJe/FBInk/tree/c5235d1ba7d6b939924cca2508ec91f2e15eec03) informed rotation handling. |
| [sdcv](https://github.com/koreader/koreader-base/blob/1c19eea26149170b7679320ee2d4f435b72dd368/thirdparty/sdcv/CMakeLists.txt) · [KoboUSBMS](https://github.com/koreader/KoboUSBMS/tree/d1d916655b1406780f12ba0c2442b6a901e75929) | v0.5.5-24-ga4ab0d4 · `d1d916655b14` | Source recipe versions. Lookups use the KOReader sdcv build. The supervisor adapts the USB approach and controls the volume itself. |
| [KOReader fonts](https://github.com/koreader/koreader-fonts/tree/046976988aa33639d60d6ffd25c7a0ff50b72ac0) · [translations](https://github.com/koreader/koreader-translations/tree/be4726d0fa58195dbe6f2b868ddafd2b18e472d9) | `046976988aa3` · `be4726d0fa58` | Matched submodule pins. The local build derives the status glyphs from Noto Sans in the reader package. |
| [Linux](https://www.kernel.org/) · [BusyBox](https://busybox.net/) · [dosfstools](https://github.com/dosfstools/dosfstools/releases/tag/v4.2) | 4.9.77 build e8dc135 · 1.35.0 · fsck.fat 4.2 | Device-reported kernel. User-space utilities were identified from embedded version strings in the reference system. Filesystem checks use read-only mode. |
| [GNU libc](https://www.gnu.org/software/libc/) · [GCC runtime](https://gcc.gnu.org/) | glibc 2.35 · libstdc++.so.6.0.29, GCC 11.5.0 build path | Extracted vendor runtime, including libgcc_s.so.1. Its exact source revision and the vendor's local patches remain unverified. |
| [Zig](https://ziglang.org/download/0.14.1/release-notes.html) · [musl](https://musl.libc.org/) | Zig 0.14.1, bundled musl 1.2.5 | arm-linux-musleabihf, Cortex-A7 target for the static supervisor. Separate from the guest's dynamic runtime. |

The reference board is a Tolino Vision Color T106 with Kobo firmware 5.15.253009, revision `938d08ad9cccf9b8d1120540069a0a21311b3a5b`. Its kernel reports `4.9.77 #1 SMP PREEMPT e8dc135-20251124T112426-B0422140627`. The user-space display service and six display libraries have no independently verified version numbers. The lock identifies each one by its path and SHA-256 digest. The builder extracts them from the matching local recovery archive. The existing waveform partition is mounted read-only.

## Host tools

| Tool | Reference version | Purpose |
| --- | --- | --- |
| [CPython](https://www.python.org/downloads/) | 3.13.9 | Standard library, including tar, ZIP, LZMA and plist support |
| [e2fsprogs](https://github.com/tytso/e2fsprogs/tree/da631e117dcf8797bfda0f48bdaa05ac0fbcf7af) | 1.47.3 | mke2fs, debugfs and e2fsck |
| [Zstandard](https://github.com/facebook/zstd) | 1.6.0 | Decompress the two vendor filesystems |
| [FreeType](https://freetype.org/), pkg-config, Apple Clang | 2.15.0, 3.0.11, 21.0.0 | Compile and run the host glyph converter |
| [Android platform-tools](https://developer.android.com/tools/releases/platform-tools) | 37.0.1-15733141, ADB 1.0.41 | Temporary USB service connection |
| macOS | 27.0 (26A428), Mac16,12, Apple M4, 24 GiB RAM, built-in ioreg and diskutil | Successful kit preparation, USB checks, eject and fresh install |
| Linux | No validated versions yet | sysfs, findmnt with JSON output and udisksctl |

The linker reported that the local FreeType library targeted macOS 27.2 while the host targeted 27.0. The converter completed and the owner booted the resulting image. This combination has only been checked on that Mac.

## Source and redistribution

The [MIT License](../LICENSE) covers the author's original contributions to this repository. It grants no additional rights to other projects or to the vendor runtime. The builder reads separately supplied packages and makes its changes in a local working directory.

| Upstream project | Where it matters here |
| --- | --- |
| [KOReader](https://github.com/koreader/koreader/blob/9efa054ff23fc78e1a825fb8b177877b3ba37f72/COPYING) (AGPLv3) | [The builder](../tools/build.py) modifies a local copy of `reader.lua` to load the [resume](../guest/resume.lua) and [runtime](../guest/runtime.lua) hooks, the reader patches and the [USB screen](../tools/transfer.lua). |
| [ZenOS](https://github.com/xZenLabs/zen-os/releases/tag/v4.4.2) (GPLv3, see `zenos.koplugin/LICENSE.md` in the archive) | [Library refresh](../patches/library.lua) and [Continue](../patches/continue.lua) wrap ZenOS behavior. [Frontlight controls](../patches/light.lua) interact with both ZenOS and KOReader. |
| [KoboUSBMS](https://github.com/koreader/KoboUSBMS/tree/d1d916655b1406780f12ba0c2442b6a901e75929) (GPLv3) | Its MediaTek USB configuration informed the [supervisor](../src/supervisor.c) and [storage handoff](../src/usb_exchange.inc). |
| [FBInk](https://github.com/NiLuJe/FBInk/tree/c5235d1ba7d6b939924cca2508ec91f2e15eec03) | The [display code](../src/panel85.h) uses the MediaTek framebuffer interface documented by FBInk. |

Keep generated kits, firmware, vendor libraries, images, upstream packages and personal files outside Git. A kit includes modified third-party software and vendor components. Before redistributing any of it, check permission for each component, retain applicable notices and licenses, and meet any source and change-notice requirements. See the [GNU GPLv3](https://www.gnu.org/licenses/gpl-3.0.html) and [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.html), especially sections 4–6.
