#!/usr/bin/env python3
"""In-place ELF64 PT_INTERP path replacement (new path must fit the old slot).

Used so QtWebEngineProcess.real can be re-exec'd directly (via /proc/self/exe)
with a bundled glibc 2.28 loader through a short stable symlink path.
"""
import struct
import sys

def patch(path, new_interp):
    data = bytearray(open(path, "rb").read())
    if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
        raise SystemExit("not ELF64 little-endian: %s" % path)
    e_phoff = struct.unpack_from("<Q", data, 0x20)[0]
    e_phentsize = struct.unpack_from("<H", data, 0x36)[0]
    e_phnum = struct.unpack_from("<H", data, 0x38)[0]
    new_b = new_interp.encode() + b"\x00"
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align = struct.unpack_from("<IIQQQQQQ", data, off)
        if p_type != 3:  # PT_INTERP
            continue
        old = bytes(data[p_offset:p_offset + p_filesz - 1]).decode("utf-8", "replace")
        if len(new_b) > p_filesz:
            raise SystemExit("new interpreter too long (%d > %d): %r" % (len(new_b), p_filesz, new_interp))
        data[p_offset:p_offset + p_filesz] = new_b + b"\x00" * (p_filesz - len(new_b))
        open(path, "wb").write(data)
        print("PATCH_INTERP %s: %r -> %r" % (path, old, new_interp))
        return
    raise SystemExit("PT_INTERP not found in %s" % path)

if __name__ == "__main__":
    patch(sys.argv[1], sys.argv[2])
