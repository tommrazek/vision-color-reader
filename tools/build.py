"""Offline local assembly. No downloads, mounts, sudo or device discovery."""
from hashlib import file_digest, sha256
from pathlib import Path, PurePosixPath
from tempfile import TemporaryDirectory
import gzip
import json
import os
import re
import shlex
import shutil
import stat
import subprocess as sp
import tarfile
import zipfile

import screens
import verify

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
LOCK = json.loads((ROOT / "sources.lock.json").read_text())
M = 1024**2
TARGET = ["-target", "arm-linux-musleabihf", "-mcpu=cortex_a7"]


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as f:
        return file_digest(f, "sha256").hexdigest()


def external(path):
    p = Path(os.path.abspath(path))
    require(p == p.resolve() and not p.is_relative_to(ROOT),
            "Use a real path outside the checkout, without symlinks")
    return p


def run(*cmd, **opts):
    return sp.run(cmd, check=True, **opts)


def output(*cmd):
    return run(*cmd, stdout=sp.PIPE, text=True).stdout.strip()


def unpack_zstd(source, target, expected, limit):
    with source.open("rb") as f, target.open("xb") as out:
        with sp.Popen(["zstd", "-dc", "--memory=256MB"], stdin=f, stdout=sp.PIPE) as proc:
            try:
                while data := proc.stdout.read(M):
                    require(out.tell() + len(data) <= limit, "Image exceeds limit")
                    # Keep zero-filled blocks sparse, including at the end of the image.
                    for offset in range(0, len(data), 4096):
                        block = data[offset:offset+4096]
                        if block == bytes(4096):
                            out.seek(len(block), 1)
                        else:
                            out.write(block)
                out.truncate(out.tell())
                require(proc.wait() == 0, "Decompression failed")
            finally:
                if proc.poll() is None:
                    proc.kill()
    require(digest(target) == expected, "Wrong image digest")


def read_ext(image, path, dest, expected=None):
    with dest.open("xb") as f:
        lines = run("debugfs", "-R", "cat " + path, image, stdout=f, stderr=sp.PIPE).stderr.splitlines()
    require(all(line.startswith(b"debugfs ") for line in lines) and dest.stat().st_size,
            "Cannot read " + path)
    if expected:
        require(digest(dest) == expected, "Unexpected bytes in " + path)


def vendor(inputs, tmp, root):
    recovery = tmp / "recovery.img"
    system = tmp / "system.img"
    with tarfile.open(inputs / "update.tar", "r:") as archive:
        members = [x for x in archive if x.name.removeprefix("./") == "recoveryfs.img"]
        require(len(members) == 1 and members[0].isfile(), "Expected one recovery image")
        with archive.extractfile(members[0]) as src, (tmp / "recovery.zst").open("xb") as dst:
            shutil.copyfileobj(src, dst, M)
    unpack_zstd(tmp / "recovery.zst", recovery, LOCK["recovery"], 1024*M)
    (tmp / "recovery.zst").unlink()
    read_ext(recovery, "/recovery/rootfs.ext4.zst", tmp / "system.zst", LOCK["rootfs_zst"])
    recovery.unlink()
    unpack_zstd(tmp / "system.zst", system, LOCK["system"], 2048*M)
    (tmp / "system.zst").unlink()
    read_ext(system, "/sbin/init.sysvinit", tmp / "stock", LOCK["sysvinit"])
    require((tmp / "stock").stat().st_size == 34752, "Unexpected stock init size")
    paths = {"/bin/busybox.nosuid": "/bin/busybox", "/usr/sbin/fsck.fat": "/usr/bin/fsck.fat",
             "/usr/lib/libstdc++.so.6.0.29": "/usr/lib/libstdc++.so.6"}
    for lib in "ld-linux-armhf.so.3 libc.so.6 libdl.so.2 libgcc_s.so.1 libm.so.6 libpthread.so.0 librt.so.1".split():
        paths["/lib/" + lib] = "/lib/" + lib
    for path in LOCK["display"]:
        paths[path] = path
    for src, name in paths.items():
        dest = root / name[1:]
        read_ext(system, src, dest, LOCK["display"].get(src))
        dest.chmod(0o755)
    system.unlink()
    for app in ("sh cp mkdir rm cat touch ls chmod mv ln sleep stat sync grep sed awk find uname date "
                "sort head tail readlink cut du tr df wc basename dirname env ps").split():
        (root / "bin" / app).symlink_to("busybox")


def member(dest, name, prefix, src, executable):
    p = PurePosixPath(name)
    require(len(p.parts) >= 2 and not p.is_absolute() and ".." not in p.parts and p.parts[0] == prefix,
            "Unexpected archive entry outside " + prefix + "/")
    out = dest.joinpath(*p.parts)
    out.parent.mkdir(parents=True, exist_ok=True)
    with src, out.open("xb") as f:
        shutil.copyfileobj(src, f)
    out.chmod(0o755 if executable else 0o644)


def unpack_reader(archive, root):
    excluded = set(("dropbear dbclient scp sftp-server koreader.sh nickel.sh enable-wifi.sh "
                    "disable-wifi.sh obtain-ip.sh restore-wifi-async.sh release-ip.sh update_once.marker unpack").split())
    plugins = {p + ".koplugin" for p in
               "SSH terminal httpinspector cloudstorage opds kosync newsdownloader wallabag calibre timesync".split()}
    with tarfile.open(archive, "r:xz") as tar:
        for item in tar:
            if item.isdir():
                continue
            require(item.isfile(), "Non-file in reader package")
            # The pinned Kobov5 package also contains a standalone launcher icon.
            # Only the application directory belongs in this userspace.
            if item.name == "koreader.png":
                continue
            path = PurePosixPath(item.name)
            if (len(path.parts) == 2 and path.name in excluded) or plugins.intersection(path.parts):
                continue
            member(root / "opt", item.name, "koreader", tar.extractfile(item), item.mode & 0o111)


def apps(inputs, root, build_id):
    unpack_reader(inputs / "kobo.tar.xz", root)
    with zipfile.ZipFile(inputs / "zenos.koplugin.zip") as z:
        for item in z.infolist():
            if not item.is_dir():
                mode = item.external_attr >> 16
                require(not stat.S_ISLNK(mode), "Plugin symlink")
                member(root / "opt/zen", item.filename, "zenos.koplugin", z.open(item), mode & 0o111)
    for name in ("config.lua", "zen.lua", "plain.lua", "start.sh", "runtime.lua", "resume.lua"):
        shutil.copyfile(ROOT / "guest" / name, root / "etc" / name)
    script = root / "opt/koreader/reader.lua"
    text = script.read_text()
    late = "userpatch.applyPatches(userpatch.late)"
    exit_line = "local reader_retval = exitReader()"
    require(text.count(late) == text.count(exit_line) == 1, "Reader integration points changed")
    additions = [late, 'dofile("/etc/resume.lua")']
    for name in ("light.lua", "library.lua", "continue.lua"):
        patch = (ROOT / "patches" / name).read_text()
        require(patch.count("@BUILD@") == 1, "Missing patch guard")
        (root / "etc/patches" / name).write_text(patch.replace("@BUILD@", build_id))
        additions.append('dofile("/etc/patches/' + name + '")')
    additions.extend(['local whenReady = dofile("/etc/runtime.lua")', 'whenReady(nil)'])
    text = text.replace(late, "\n".join(additions))
    script.write_text(text.replace(exit_line, 'if exit_code == 86 then dofile("/etc/transfer.lua") end\n' + exit_line))
    for name in ("fbdepth", "luajit"):
        require((script.parent / name).is_file(), "Missing reader executable")
        (script.parent / name).chmod(0o755)
    require((root / "opt/zen/zenos.koplugin/main.lua").is_file(), "Missing ZenOS")


def define(name, data):
    return "static const unsigned char " + name + "[]={" + ",".join(map(str, data)) + "};\n"


def cross(tmp, out, *sources):
    run("zig", "cc", *TARGET, "-Os", "-static", "-s", "-Wall", "-Wextra", "-Werror",
        "-I", tmp, "-I", SRC, *sources, tmp / "hash.o", "-o", out)


def selector_length(tmp, stock):
    # An all-zero digest can be folded by the ARM compiler, shrinking the probe.
    # Measure with a distinct nonzero value. package() still checks the final size.
    placeholder = sha256(b"Vision Color selector size probe").digest()
    (tmp / "package.h").write_text(stock + "#define COST 0L\n" + define("image_sum", placeholder))
    cross(tmp, tmp / "probe", SRC / "once.c")
    length = (tmp / "probe").stat().st_size
    require(1024 < length <= 65536, "Selector outside size limits")
    (tmp / "package.h").write_text(stock)
    return length


def native(tmp, root):
    profile = LOCK["profile"]
    (tmp / "model.h").write_text('#define RELEASE ' + json.dumps(profile["kernel"]) +
                                  '\n#define VERSION ' + json.dumps(profile["build"]) + '\n')
    (tmp / "measured_parts.inc").write_text("".join(
        '{"PARTNAME=%s","%s","%s"},\n' % tuple(row) for row in LOCK["partitions"]))
    stock = '#include "model.h"\n#define STOCK_LEN 34752UL\n' + define("stock_sum", bytes.fromhex(LOCK["sysvinit"]))
    run("zig", "build-obj", *TARGET, "-O", "ReleaseFast", "-lc", "-fstrip",
        "-femit-bin=" + str(tmp / "hash.o"), SRC / "hash.zig")
    length = selector_length(tmp, stock)
    cross(tmp, root / "sbin/init", "-DVC_MEASURED_LAYOUT", "-DSELECTOR_BYTES=" + str(length),
          SRC / "supervisor.c", SRC / "next.c")
    run("cc", "-Os", SRC / "fonts.c", "-o", tmp / "glyphs",
        *shlex.split(output("pkg-config", "--cflags", "--libs", "freetype2")))
    fonts = root / "opt/koreader/fonts/noto"
    with (root / "etc/glyphs").open("xb") as f:
        run(tmp / "glyphs", fonts / "NotoSans-Regular.ttf", fonts / "NotoSans-Bold.ttf", stdout=f)
    return length


def inode_table(root, image):
    dirs = [p for p in root.rglob("*") if not p.is_symlink() and p.is_dir()]
    commands = ["ls -p /"]
    for folder in dirs:
        name = folder.relative_to(root).as_posix()
        require(not any(c in name for c in '"\r\n\\'), "Unsupported directory name")
        commands.append('ls -p "/' + name + '"')
    listing = run("debugfs", "-f", "-", image, input="\n".join(commands) + "\n",
                  text=True, capture_output=True).stdout
    rows = {}
    for line in listing.splitlines():
        m = re.match(r'^/(\d+)/[0-7]+/(\d+)/(\d+)/([^/]+)/', line)
        if m and m[4] not in (".", "..") and int(m[1]) > 11:
            rows[int(m[1])] = (int(m[2]), int(m[3]))
    require(len(rows) == sum(1 for _ in root.rglob("*")), "Incomplete inode listing")
    return rows


def filesystem(root, tmp):
    paths = ["sbin/init", "bin/busybox", "usr/bin/mdpd", "usr/bin/fsck.fat", "opt/koreader/reader.lua",
             "opt/zen/zenos.koplugin/main.lua"]
    paths += [p.relative_to(root).as_posix() for p in (root / "etc").rglob("*") if p.is_file()]
    (root / "etc/manifest.sha256").write_text("".join(
        digest(root / p) + "  /" + p + "\n" for p in sorted(paths)))
    for p in root.rglob("*"):
        if not p.is_symlink():
            p.chmod(0o755 if p.is_dir() or p.stat().st_mode & 0o111 else 0o644)
    image = tmp / "guest.img"
    with image.open("xb") as f:
        f.truncate(256*M)
    run("mke2fs", "-q", "-F", "-t", "ext4", "-L", "MONZA_READ", "-b", "4096",
        "-O", "^metadata_csum,^orphan_file,^64bit", "-d", root, image)
    commands = "".join(f"set_inode_field <{ino}> {field} 0\n"
                       for ino in inode_table(root, image) for field in ("uid", "gid"))
    run("debugfs", "-w", "-f", "-", image, input=commands, capture_output=True, text=True)
    require(set(inode_table(root, image).values()) == {(0, 0)}, "Incorrect ownership")
    run("e2fsck", "-fn", image)
    for name in ("sbin/init", "etc/manifest.sha256", "opt/koreader/reader.lua"):
        read_ext(image, "/" + name, tmp / ("verify-" + Path(name).name), digest(root / name))
    return image


def package(tmp, kit, image, length, build_id):
    zero = bytes(4096)
    with image.open("rb") as f:
        cost = sum(4096 for data in iter(lambda: f.read(4096), b"") if data != zero)
    require(0 < cost <= 130*M, "Image too large for reference system partition")
    sha = digest(image)
    with (tmp / "package.h").open("a") as f:
        f.write("#define COST %dL\n" % cost + define("image_sum", bytes.fromhex(sha)))
    cross(tmp, tmp / "selector", SRC / "once.c")
    selector = (tmp / "selector").read_bytes()
    require(len(selector) == length, "Selector size changed")
    (tmp / "launcher.h").write_text(define("loader", selector) + define("loader_sum", sha256(selector).digest()))
    cross(tmp, kit / "transaction", SRC / "transaction.c")
    with image.open("rb") as f, gzip.open(kit / "image.gz", "xb", compresslevel=6) as out:
        shutil.copyfileobj(f, out, M)
    with gzip.open(kit / "image.gz", "rb") as f:
        require(file_digest(f, "sha256").hexdigest() == sha, "Bad compressed image")
    info = dict(build=build_id, image=sha, cost=cost, selector=sha256(selector).hexdigest(),
                length=length, lock=digest(ROOT / "sources.lock.json"),
                files={name: digest(kit / name) for name in ("transaction", "image.gz")})
    (kit / "kit.json").write_text(json.dumps(info, indent=2, sort_keys=True) + "\n")


def prepare(inputs, dest, overlay):
    inputs, dest = external(inputs), external(dest)
    require(dest.parent.is_dir() and not os.path.lexists(dest), "Choose a new kit in an existing directory")
    require(shutil.disk_usage(dest.parent).free > 6*1024*M, "Require 6 GiB free before preparing")
    for tool in "zig zstd cc pkg-config mke2fs debugfs e2fsck".split():
        require(shutil.which(tool), "Missing from PATH: " + tool)
    require(output("zig", "version") == "0.14.1", "Use Zig 0.14.1")
    verify.verify(inputs, [])
    with TemporaryDirectory(prefix=".vc-", dir=dest.parent) as temp:
        tmp = Path(temp)
        os.environ.update(ZIG_GLOBAL_CACHE_DIR=str(tmp / "cache"), ZIG_LOCAL_CACHE_DIR=str(tmp / "local"))
        root, kit = tmp / "root", tmp / "kit"
        kit.mkdir(mode=0o700)
        assets = screens.build(root, external(overlay) if overlay else None)
        for folder in ("bin sbin dev/pts proc sys tmp etc/patches run data/init_bin mnt/onboard usr/bin "
                       "usr/lib lib opt/zen var root home").split():
            (root / folder).mkdir(parents=True, exist_ok=True)
        for name in ("tmp", "run"):
            (root / "var" / name).symlink_to("/" + name)
        (root / "etc/passwd").write_text("root:x:0:0:root:/root:/bin/false\n")
        (root / "etc/target").write_text("tolino-vision-color\n")
        files = [ROOT / "sources.lock.json", ROOT / "tools/build.py"]
        for folder in ("src", "guest", "patches"):
            files += sorted(p for p in (ROOT / folder).iterdir() if p.is_file())
        token = "".join([digest(p) for p in files] + list(assets.values()))
        build_id = "VC-" + sha256(token.encode()).hexdigest()[:12].upper()
        (root / "etc/build-id").write_text(build_id + "\n")
        print("Extracting local runtime and assembling", build_id, flush=True)
        vendor(inputs, tmp, root)
        apps(inputs, root, build_id)
        length = native(tmp, root)
        package(tmp, kit, filesystem(root, tmp), length, build_id)
        dest.mkdir(mode=0o700)
        for name in ("image.gz", "transaction", "kit.json"):
            (kit / name).rename(dest / name)
    print("Keep this kit locally. Save the following receipt separately for installation and removal.")
    print(digest(dest / "kit.json"))
