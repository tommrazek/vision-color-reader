const std = @import("std");
export fn sha_file(fd: c_int, out: *[32]u8, length: c_ulong) c_int {
    var hash = std.crypto.hash.sha2.Sha256.init(.{});
    var buf: [65536]u8 = undefined;
    var total: usize = 0;
    while (true) {
        const n = std.posix.read(fd, &buf) catch return -1;
        if (n == 0) break;
        if (n > length - total) return -1;
        hash.update(buf[0..n]);
        total += n;
    }
    hash.final(out);
    return if (total == length) 0 else -1;
}
