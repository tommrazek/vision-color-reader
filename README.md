# Vision Color Reader

An experimental Linux userspace that starts KOReader with ZenOS on one configuration of the Tolino Vision Color. It keeps the original signed kernel, bootloader and factory recovery. Books are ordinary files on the USB drive. KOReader renders them directly.

**Use at your own risk.** These steps enable temporary root access and modify system startup. Mistakes, unexpected hardware or loss of power can cause data loss, a device that will not boot, or a need for service. There is no warranty or promise of recovery. Keep independent copies of anything you need. Do not use this on your only reader if you cannot accept those risks.

1. [Tested hardware and software](#tested-hardware-and-software)
2. [Insights on Kobo OS](#insights-on-kobo-os)
3. [Build a kit locally](#build-a-kit-locally) and [install it](#guided-installation)
4. [Choose Zen or Kobo](#choosing-zen-or-kobo-at-shutdown) and [recover or remove](#return-to-stock-and-recovery)
5. [License and support](#license-and-support), [contributing](#contributing) and [credits](#ai-use-and-community-credits)

## How to run this on my device?

**The retail Kobo Libra Colour is untested.** Only a converted Tolino Vision Color T106 has passed installation.
To investigate a port, compare the board, firmware, boot image hashes and partition layout with the [tested configuration](#tested-hardware-and-software) using read-only checks.
Share a redacted comparison in an issue. Leave the installer checks intact and avoid installing on unverified hardware.

## Tested hardware and software

**One successful fresh installation on one reader.** I built and installed `VC-FE7608865F79` with the guided installer. The tested files match [source revision `7f51eda`](https://github.com/tommrazek/vision-color-reader/tree/7f51eda4e6d0f4a3eeffff4cbefd700d065dd227). The installer refused a previous setup. I reset the reader separately, completed stock setup and installed the kit. Zen opened an EPUB copied over USB and handled both page keys. The same page returned after sleep and a full power cycle. Linux host installation and guided removal remain unverified.

| Component | Exact test configuration |
| --- | --- |
| Reader | Tolino Vision Color T106 already running Kobo firmware, model 390, portrait 1264 × 1680 |
| Board | E70T00, hardware profile `09`, product `monzaKobo`, platform `mt8113t-ntx` |
| Storage | 32 GB nominal eMMC, 60,735,488 sectors of 512 bytes, 13 partitions |
| Stock USB | `2237:4237`, product `eReader-5.15.253009` |
| Firmware | Kobo `5.15.253009`, revision `938d08ad9cccf9b8d1120540069a0a21311b3a5b` |
| Kernel | Linux `4.9.77 #1 SMP PREEMPT e8dc135-20251124T112426-B0422140627` |
| Reading software | KOReader kobov5 ARM `v2026.07.2-444-g9efa054_2026-12-24_kobov5`, ZenOS 4.4.2 in Zen Mode, CREngine `5c7c6e026938` |
| Test computer | `Mac16,12`, Apple M4, 24 GiB RAM, macOS 27.0 build `26A428`, arm64 |
| Build tools | CPython 3.13.9, Zig 0.14.1, Apple Clang 21.0.0 (`clang-2100.4.1.1`), pkg-config 3.0.11, FreeType 2.15.0, zstd 1.6.0, e2fsprogs 1.47.3 |
| USB tools | Android platform-tools 37.0.1-15733141, ADB 1.0.41, macOS `ioreg` and `diskutil` |

These are the versions used for the test. See [dependencies and provenance](docs/DEPENDENCIES.md) for the application sources and [the source lock](sources.lock.json) for the accepted archives, partitions and hashes.

Start from a working stock system with **My Books** available. The installer does not perform device setup, convert firmware or reset the reader. The tested reader used the stock offline preference `SideloadedMode=true` under `[ApplicationPreferences]` before installation. If My Books already opens, leave your preferences alone.

The installer refuses existing reader profiles or system payloads. If it reports an existing setup, stop and identify the installed version. Do not delete the profile to get past the check.

Original Tolino software, other conversions, retail Kobo models, different builds and upgrades of previous installations are outside scope. Do not change the checks to force a match. The [source lock](sources.lock.json) contains the detailed profile, dimensions and hashes.

## Build a kit locally

The build and installation run directly on the host. You do not need QEMU or a lab checkout.

1. Use a trusted checkout on a local disk as an ordinary user. Do not use sudo. Have at least 6 GiB free in addition to the downloads. Keep the reader disconnected.
2. Install Python 3.11 or later with LZMA support, Zig 0.14.1, a C compiler, pkg-config, FreeType headers, zstd and e2fsprogs. Put `zig`, `cc`, `pkg-config`, `zstd`, `mke2fs`, `debugfs` and `e2fsck` on PATH. On macOS, a separate e2fsprogs installation may keep these in its own bin and sbin directories. Check the [dependency table](docs/DEPENDENCIES.md) for reference versions.
3. Create a directory outside the checkout, such as `$HOME/vision-inputs`. Obtain each of the following files from its upstream source if you are entitled to use it. Save with the exact local name. Leave archives intact. The scripts download nothing.

| Save as | Upstream |
| --- | --- |
| `kobo.tar.xz` | [KOReader kobov5 ARM build](https://ota.koreader.rocks/koreader-kobov5-v2026.07.2-444-g9efa054_2026-12-24.tar.xz) |
| `zenos.koplugin.zip` | [ZenOS 4.4.2](https://github.com/xZenLabs/zen-os/releases/download/v4.4.2/zenos.koplugin.zip) |
| `update.tar` | [Matching vendor recovery archive](https://ereaderfiles.kobo.com/firmwares/kobo11/Apr2026/qt6-recovery-5.15.253009/update.tar) |

4. From the checkout, verify the inputs and prepare a new kit. Use real paths without symlinks. Stop if an input is unavailable or its digest differs. Never copy the recovery archive onto the reader.

```sh
python3 -B tools/verify.py "$HOME/vision-inputs"
./install.sh prepare "$HOME/vision-inputs" "$HOME/vision-kit"
```

Preparation reads the vendor filesystems as ordinary files, extracts the required runtime and display components, adds the two applications and builds ARM binaries. It checks the resulting filesystem and creates an owner-only kit. Keep the entire kit for removal. Save the **64-character receipt** printed by prepare separately. It identifies this build's manifest. A receipt supplied alongside someone else's binary does not establish trust. Never install a downloaded kit.

### Optional files

- For a custom screen, add `--screens "$HOME/vision-screens"` to prepare. Put a 1264 × 1680 raw grayscale image at `etc/awake.y8` or a 1264 × 1680 PNG at `etc/standby/sleep.png` under that directory. Y8 uses one byte per pixel, row by row. An optional `etc/transfer.lua` replaces the USB drawing code and runs as root. Only use code you have reviewed. Each missing file uses the built-in fallback.
- For extra fonts, put `fonts/Example.ttf` or `fonts/Example.otf` on the USB drive.
- For dictionaries, put matching StarDict files in `dictionaries/Example/` on the USB drive, such as `Example.ifo`, `Example.idx` and `Example.dict.dz`. Eject before unplugging.

## Guided installation

Use a direct USB data cable, stable power, Wi-Fi off, at least 50% battery and no other debugging devices. Keep the computer awake. Install Android platform-tools 37.0.1 with `adb` on PATH. On macOS use the normal Finder mount. On Linux you need a mounted vfat volume, findmnt, udisksctl and ordinary-user USB access. Do not run a desktop sync program during installation.

1. Read [Return to stock and recovery](#return-to-stock-and-recovery) first. Have the matching recovery instructions and a reliable power source available.
2. Substitute the receipt you saved. Use the actual mounted reader path on Linux. On macOS the default is `/Volumes/eReader`.

```sh
KIT="$HOME/vision-kit"
RECEIPT='replace-with-your-local-receipt'
# macOS
./install.sh install "$KIT" --receipt "$RECEIPT"
# Linux, as an alternative
./install.sh install "$KIT" --receipt "$RECEIPT" --volume "/run/media/$USER/eReader"
```

3. Follow the prompts. Connect to stock, accept file transfer, and type `READY`. Inspect the device information. `DEBUG` creates an empty `.kobo/adb-enabled` file and ejects or unmounts the volume. This can grant root without pairing. Keep the reader connected only to your trusted computer until cleanup and restart.
4. Only after confirmed eject, unplug, wait for My Books, then turn fully off and back on with **Power alone**. Keep the page keys released. Reconnect and **dismiss file transfer**. Type `STOCK`. Stop at any unexpected prompt. The installer verifies the same USB device, running firmware, boot components, system layout, storage ownership, charge and space. It checks the payload in RAM.
5. Type `STAGE` to write the image and selector as new files on the running system partition. Stock remains selected. Wait for `stage-verified` and the next prompt. Keep the computer awake and the cable connected throughout both writes.
6. Type `ACTIVATE` to create the stock return link and switch the startup link. The installer rechecks the files and protected hashes, clears its RAM files and marker, then closes its dedicated ADB server. It never requests a remote restart. Wait for `arm-verified`, `marker-removed`, `server-closed` and `complete`. On the tested reader the writes took 23 and 16 seconds respectively, including verification. The system partition had 49.8 MiB free afterward. Allow more time if needed.
7. Only after the final confirmation, unplug, power off normally, then start once with both page keys released. Expect Zen or your last book. Stop if startup differs. Try [USB sharing](docs/USB.md) with a disposable EPUB. Eject before unplugging. Open the book, check both page buttons and try sleep and wake. Choose **Power off** in the System menu, then start again to check that Zen resumes the same page.

## Choosing Zen or Kobo at shutdown

Hold Power for about two seconds and release when **System** appears. Both choices shut the reader down. Wait for the LED to go dark and start normally with both page keys released.

| Menu choice | What happens on the next start |
| --- | --- |
| **Power off** | A clean shutdown selects Zen again. Use this for everyday reading. |
| **Power off to Kobo** | The original Kobo system opens. Zen’s files and settings remain on the device. |

**Kobo stays selected until Zen is reactivated.** Returning to Zen requires verifying the existing image and selector and reselecting them from stock. The public installer currently provides fresh installation and inactive removal only. Kobo has no matching menu item to switch back. Do not rerun a fresh installation over the existing files.

## Return to stock and recovery

- **Remove an inactive installation.** Follow [Choosing Zen or Kobo at shutdown](#choosing-zen-or-kobo-at-shutdown) and verify that My Books appears. To remove the matching inactive files, run the same installation command with `remove` in place of `install`, using the original kit and receipt. Confirm `REMOVE` only after verification. The tool leaves user storage intact. Removing the system files does not clear settings for a future fresh install.
- **An installer step stopped.** Keep power stable. Read the last phase in `active-session.jsonl` inside the kit. A requested write without a verified result is ambiguous. Do not repeat, reboot or remove system files until the startup links and both payload hashes have been checked. The installer refuses to resume an interrupted write. A completed session is archived in the kit. Treat an unconfirmed cleanup as root access still enabled. Keep the device isolated. If stock and ordinary storage are independently confirmed safe, remove only the empty marker created by this session, eject properly, then restart normally. A reboot is needed to shut down an already running debugging service.
- **Stock does not start.** Stop trying repeated boots. The last resort is the [manufacturer’s T106 recovery procedure, pages 78–79](https://mytolino.de/wp-content/uploads/2024/07/tolino-vision-color-T106-User-Guide-DE-German_V.pdf#page=78). It can erase content and rewrite system and boot components. Keep power stable and seek service if recovery is uncertain. A local archive cannot recover a failed bootloader on its own.

## License and support

I built this for my own reader and shared it for others to tinker with. You’re welcome to use, change, share or sell my original work under the [MIT License](LICENSE). Keep the copyright and license notice with copies or substantial portions.

Third-party code, including any parts adapted from other projects, remains subject to its own licenses. See [Dependencies and provenance](docs/DEPENDENCIES.md) for details.

This is a community experiment. It comes as is, with no warranty or promise of support. Installing it can erase your data or leave your reader unable to boot. Recovery isn’t guaranteed. Use it at your own risk.

## Contributing

We welcome pull requests against `public`. Link an issue, keep the change focused, add a regression test when applicable and describe the risks to startup, USB and recovery. **Every pull request must include test evidence from the contributor’s physical reader.** Include the tested revision, hardware and firmware, steps and results. Remove identifying information and keep third-party files out of the diff.

Maintainers run an emulator acceptance test on the proposed revision before merging. See [Contributing](CONTRIBUTING.md) for the local checks, hardware evidence and acceptance criteria. Bug reports are welcome without another hardware run.

## Insights on Kobo OS

On this Vision Color, the decisive choice for everyday reading is which program Linux launches first. Both reading environments use the original bootloader, kernel, device tree and panel hardware. The installer changes the startup link on the primary Linux filesystem. Zen then runs with its own root filesystem and its own first process, without launching Kobo’s Nickel interface.

### From the power button to a book

```text
Early firmware (BL2) → U-Boot → vendor boot image on p4
                                   │
                     Linux 4.9.77 and the board device tree
                                   │
               ┌───────────────────┴────────────────────┐
          Normal root p10                         Recovery root p11
              /sbin/init                          Vendor recovery
               │
       ┌───────┴───────────────┐
   Stock link               Zen selected for one start
   init.sysvinit            vc85-once restores the stock link
   rcS → runlevel 5         verifies and mounts /vc85.ext4
   rc.local → Nickel        pivot_root → supervisor → KOReader + ZenOS
```

This diagram combines three kinds of evidence. A running reader exposed its kernel arguments, board identifiers, mounted filesystems and stored image hashes. The vendor scripts show what stock startup and restore are designed to do. Emulator traces show U-Boot choosing the system or recovery root before starting Linux. We tested manual restoration on the physical reader. We did not trace its earliest instructions or deliberately damage its boot image.

The factory boot image uses U-Boot’s Flattened Image Tree (FIT) format to package the kernel and device tree. The configuration we examined has no initial RAM disk. The normal kernel command line includes `rootwait` and `root=/dev/mmcblk0p10`. USB debugging becomes available later, after stock Linux has started. A short-lived USB device during cold start exposed a storage interface. We found no verified way to boot this reader from a RAM image over USB. The installation uses the running stock system.

### Which storage belongs to which system?

The reader reported 13 partitions on one eMMC device. The [source lock](sources.lock.json) records their sector starts and lengths. Layout matters even on similar hardware. For example, p13 physically precedes p12 on the tested unit.

| Partitions | Contents on the tested device | How this project uses them |
| --- | --- | --- |
| p1, p2, p5 | BL2, U-Boot, trusted firmware | Compare the stored BL2 and U-Boot payloads against the reference. Leave all three in place. |
| p3, p6, p7, p9 | NVRAM, board configuration, NTX firmware, vendor data | Check selected hardware fields on p6 and the layout. No installation writes here. |
| p4 | `boot_a`, 48 MiB | Verify the factory FIT extent. Both observed boot paths use the same kernel and device tree. |
| p8 | Display waveforms | Mount read-only at `/data/init_bin`. The panel still needs the vendor display stack. |
| p10 | `system_a`, 1 GiB ext4 | Keep the stock files and add a sparse reader image, a selector and startup links. |
| p11 | `recovery`, 1 GiB | Leave the vendor recovery environment intact. |
| p12 | `userdata`, FAT | Share books and settings with the computer. Also holds the temporary debugging marker during installation. |
| p13 | `aux`, 1 GiB | Stock mounts it at `/mnt/aux`. The reading environment does not need it. |

### Why the installer can write to the system

Linux initially mounts the system root read-only. In the emulated stock startup, `rcS` runs `S05checkroot.sh`, after which the root is writable. On the physical reader at My Books, both PID 1 and the debugging shell reported a writable ext4 root on p10. The [installer checks](tools/device.py) require that state. They stop if the root is read-only, the board differs or the system lacks space.

On the tested firmware, the temporary `.kobo/adb-enabled` marker lets stock start a USB debugging service with root privileges. The installer verifies that access and stages the compressed image and a small ARM transaction program in RAM under `/run`. It checks the files again there before asking to change p10. This is why removal of the marker, a clean restart and a trusted USB host matter.

The [transaction program](src/transaction.c) writes ordinary files in two steps.

1. **Stage.** Stream the image into a new temporary file, skip zero-filled blocks, flush it and verify its full length and digest. Rename it to `/vc85.ext4` and install the verified selector at `/sbin/vc85-once`. The image is 256 MiB logically and occupied about 114 MiB on the test reader. The original startup link still points to `/sbin/init.sysvinit`.
2. **Activate.** Check the stock executable and both new files. Save a return link at `/sbin/.vc85-stock`, create a temporary link to the selector and rename it over `/sbin/init`. The rename makes the link replacement atomic. The whole installation still spans several writes. An interruption requires inspection of the journal before any retry.

The original SysV init executable stays byte-for-byte intact. The installer leaves the kernel, U-Boot settings and recovery untouched. It never flashes a raw partition.

### Where Zen takes over

On stock, SysV init runs early hardware and storage checks, brings up the display, processes reset conditions and starts services including the USB gadget. Runlevel 5 reaches `/etc/rc.local`, which starts the desktop services and Nickel. Running an extra app at that point would leave the stock services in charge of the device.

On a Zen start, the kernel instead runs the [selector](src/once.c) as PID 1. It checks the kernel build, hardware configuration, root, partition layout, startup links and stock executable. It briefly remounts p10 writable to restore the stock link, flushes the directory and returns the filesystem to read-only **before** attempting to start Zen.

The selector verifies the image, attaches it read-only to `/dev/loop0` and mounts it at `/run` without replaying the ext4 journal. Linux’s `pivot_root` makes that filesystem the new root. The selector detaches the old root and executes the new `/sbin/init`, still as PID 1. There is only one kernel running. The emulator plays no part on the device.

The [supervisor](src/supervisor.c) verifies its files, sets up temporary filesystems in memory and starts the vendor `mdpd` display service. It checks the display and input devices, checks user storage, and launches [KOReader with ZenOS](guest/start.sh). KOReader uses CREngine for EPUBs. The stock reading libraries and Nickel do not run in this path. Settings live under `.vision-color/` on user storage. Keep that storage trusted because KOReader preferences and patches can contain executable Lua.

### Why Zen survives a normal shutdown

The stock startup link is already back while you read. The [System menu](guest/runtime.lua) sends the supervisor a separate signal for each shutdown choice. Both can produce the same application exit code, so the [exit handler](src/route.h) also checks the signal and whether the app reported ready.

With **Power off**, a clean Zen exit lets the supervisor stop the display service and unmount books and waveforms. The [next-start check](src/next.c) requires all child processes to be gone. It then [mounts p10 read-only](src/late.h), checks available space, links, ownership, permissions and the hashes of stock init, the selector and the image. Only after these checks does it briefly enable writes and select Zen for one more start. **Power off to Kobo** skips that final selection.

An early rejection can run stock init if the original root is still usable. After the root switch, an unsuccessful Zen launch can fall back to plain KOReader. A launch marker left in `.vc85/starting` also asks the supervisor to try the plain profile. A crash or forced power loss can leave stock selected for the next start. None of these safeguards can guarantee recovery from a failure before the stock link is restored.

### USB handoff and missing books

The host computer and the reader must never write the same FAT volume simultaneously. The supervisor closes the reader, unmounts p12 and exports it over USB. After eject and disconnect, it releases the USB backing device and runs a read-only filesystem check before mounting the volume again.

Two failures can look similar. A stale FAT32 free-space hint can stop the mount before Zen runs. A deleted book can leave a valid filesystem but an invalid resume path. The [checker](src/fat_check.h) accepts a stale count only when the complete diagnostic matches and the scanned totals agree. The [resume check](guest/resume.lua) clears a missing startup target while preserving history and annotations. On an interrupted transfer a controlled retry can request one further Zen start. See [USB recovery](docs/USB.md) for what to do on screen. No filesystem repair runs automatically.

### What recovery can and cannot fix

The recovery root on p11 is separate from the primary filesystem. In the emulator, manual recovery still worked with an empty p10. On the physical reader, manual recovery from a working system returned to Kobo setup on the same firmware. A failed normal start does not guarantee automatic recovery.

The two paths share earlier firmware, a boot image and a device tree. Damage to those components can prevent both from starting. The vendor factory restore can erase user data and rewrite shared boot components. Keep power stable and treat it as a last resort. The normal installer preserves those components.

## AI use and community credits

OpenAI Codex assisted development, code review, documentation and test automation, including emulator runs and analysis of device logs. I ran the guided installation myself and checked the physical reader.

Much of the software that runs on the reader comes from upstream open-source projects, including [KOReader](https://github.com/koreader/koreader), [CREngine](https://github.com/koreader/crengine), [ZenOS](https://github.com/xZenLabs/zen-os), [FBInk](https://github.com/NiLuJe/FBInk) and [KoboUSBMS](https://github.com/koreader/KoboUSBMS). The [dependency notes](docs/DEPENDENCIES.md) identify versions and vendor components. Earlier community work on Kobo and Tolino devices made this project possible, especially [KoboTolinoFindings](https://github.com/notmarek/KoboTolinoFindings), the [KOReader OS startup scripts](https://github.com/koreader-os/rootfs/blob/177e7a4d7684064651c003aebd617f1e00b9c1fc/etc/init.d/rcS) and [Kobo’s published hardware sources](https://github.com/kobolabs/Kobo-Reader).
