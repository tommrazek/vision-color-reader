# Sharing books

Connect the reader, choose Share and wait for the transfer screen. Copy books to the top level of the mounted drive. Eject in the host operating system, then unplug. The reader waits for physical disconnect even after eject. Open Library → All to see newly added files. The library patch invalidates the cached root listing on startup.

## If you remove the open book

When you eject and unplug, Zen checks whether the saved book still exists. If it was removed or moved, the library opens. History and sidecar files are left alone. Opening another book sets a new resume target. A storage warning happens before this check. Follow the recovery steps below if you see one.

## What the drive check means

An outdated free-space count can survive a clean eject. The reader runs a read-only check before opening the drive, including on startup. It accepts a stale FAT32 free-space hint only when the entire report from the tested checker matches that single warning and the scanned totals agree. Linux counts free space from the allocation table. The reader does not run a repair command. A dirty volume, conflicting tables, additional warnings or an unfamiliar error report still block access.

## If the cable comes out early

Keep the original files. The reader checks that the USB controller has released the medium before it tries to reopen storage. It checks the filesystem in read-only mode. An interrupted write can still leave a truncated book even when this check succeeds.

If the screen says **USB interrupted** and offers another share, reconnect to a trusted computer and follow the page-key instruction while the reader is already running. Eject properly and unplug. Stop at any format, repair or unexpected prompt. Never hold a page key during normal startup.

If the check still fails, the supervisor can request one Zen start after a controlled shutdown. This requires confirmed release of the volume. A failed check on the next start offers a 30-second opportunity to share the drive for inspection. If the prompt expires, the device can power off with stock selected. See [return to stock and recovery](../README.md#return-to-stock-and-recovery).

## Tested behavior

On the tested T106 running `VC-FE7608865F79`, the owner deleted the open test EPUB and unplugged without ejecting. Zen required a reconnect and a safe eject. The home screen then showed an empty library, as expected, and Zen survived the next cold start. A separate emulator test covered deletion with a clean eject. The original failing device did not supply a filesystem diagnostic, so we cannot identify its exact failure. No test establishes that an interrupted write is safe.
