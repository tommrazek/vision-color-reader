# Vision Color Reader

An experimental Linux userspace that starts KOReader with ZenOS on one configuration of the Tolino Vision Color. It keeps the original signed kernel, bootloader and factory recovery. Books are ordinary files on the USB drive. KOReader renders them directly.

**Experimental. One successful fresh installation on one reader.** The owner built and installed `VC-FE7608865F79` from source revision `7f835ea` on macOS 27.0 (Apple silicon) and booted Zen. The reader opened a new EPUB shared over USB. Both page keys worked, and the same page returned after sleep and a full power cycle. Linux host installation and guided removal remain unverified.

**Use at your own risk.** These steps enable temporary root access and modify system startup. Mistakes, unexpected hardware or loss of power can cause data loss, a device that will not boot, or a need for service. There is no warranty or promise of recovery. Keep independent copies of anything you need. Do not use this on your only reader if you cannot accept those risks.

## Supported configuration

| Check | Required value |
| --- | --- |
| Tested reader | One Tolino Vision Color T106, already running Kobo firmware, USB model 390 |
| Board | E70T00, hardware profile 09, monzaKobo, mt8113t-ntx, 32 GB |
| USB in stock mode | 2237:4237, eReader-5.15.253009 |
| Firmware | 5.15.253009, revision 938d08ad9c, Linux 4.9.77 |
| Layout | 13 measured partitions including system_a on p10, recovery on p11 and user storage on p12 |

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

## How startup works

On this stock build, Linux has already mounted system_a writable when the installer runs. The transaction helper refuses a read-only or unexpected root. It creates `/vc85.ext4` and `/sbin/vc85-once`, keeps `/sbin/init.sysvinit` intact and changes `/sbin/init` using a saved `/sbin/.vc85-stock` link. No raw partition is flashed.

On a normal start the selector checks the board, restores the stock link and verifies the image before switching to a read-only loop filesystem. A clean Zen shutdown checks the files again and requests another Zen start. A failed launch can fall back to plain KOReader or stock. The separate [USB recovery path](docs/USB.md) can request one additional start. User settings live on the shared volume under `.vision-color/`. Treat that volume as trusted because settings and patches can contain executable Lua.

## Return to stock and recovery

- **Zen responds.** Hold Power for about two seconds, release at System, select **Power off to Kobo** and start normally with both page keys released. Verify that My Books appears. To remove the matching inactive files, run the same installation command with `remove` in place of `install`, using the original kit and receipt. Confirm `REMOVE` only after verification. The tool leaves user storage intact. Removing the system files does not clear settings for a future fresh install.
- **An installer step stopped.** Keep power stable. Read the last phase in `active-session.jsonl` inside the kit. A requested write without a verified result is ambiguous. Do not repeat, reboot or remove system files until the startup links and both payload hashes have been checked. The installer refuses to resume an interrupted write. A completed session is archived in the kit. Treat an unconfirmed cleanup as root access still enabled. Keep the device isolated. If stock and ordinary storage are independently confirmed safe, remove only the empty marker created by this session, eject properly, then restart normally. A reboot is needed to shut down an already running debugging service.
- **Stock does not start.** Stop trying repeated boots. The last resort is the [manufacturer’s T106 recovery procedure, pages 78–79](https://mytolino.de/wp-content/uploads/2024/07/tolino-vision-color-T106-User-Guide-DE-German_V.pdf#page=78). It can erase content and rewrite system and boot components. Keep power stable and seek service if recovery is uncertain. A local archive cannot recover a failed bootloader on its own.

## Distribution

This checkout contains integration sources. Dependencies are supplied locally. Keep all generated kits, filesystem images, upstream packages and user content outside Git. Review the [dependency notes](docs/DEPENDENCIES.md) and applicable licenses before sharing any derivative. No project-wide license has been selected for this candidate.

## Contributing

See the [contribution guide](CONTRIBUTING.md) to report bugs or propose a change. Pull requests target the `public` branch.
