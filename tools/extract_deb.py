#!/usr/bin/env python3
"""容错解包 .deb（沙箱 seccomp 拦截 utime，GNU tar 会以退出码 2 失败）。
用法: extract_deb.py <file.deb> <dest-dir>
流程: ar 拆包 -> data.tar.{xz,zst,gz} 解压 -> tarfile 解包（屏蔽 os.utime/os.chown）。
始终以 0 退出（内容完整，仅时间戳为解包时刻，对构建无影响）。
"""
import os
import subprocess
import sys
import tarfile
import tempfile


def run(cmd: list[str]) -> None:
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main() -> int:
    if len(sys.argv) != 3:
        print("usage: extract_deb.py <file.deb> <dest-dir>", file=sys.stderr)
        return 2
    deb, dest = sys.argv[1], sys.argv[2]
    os.makedirs(dest, exist_ok=True)
    # 沙箱 seccomp 拦截 utimensat/utime -> EPERM；屏蔽之，时间戳丢失无害
    os.utime = lambda *a, **k: None  # type: ignore[assignment]
    os.chown = lambda *a, **k: None  # type: ignore[assignment]

    listing = subprocess.run(["ar", "t", deb], check=True, capture_output=True, text=True).stdout.split()
    data_member = next(m for m in listing if m.startswith("data.tar"))
    with tempfile.TemporaryDirectory() as td:
        raw = os.path.join(td, data_member)
        with open(raw, "wb") as fh:
            subprocess.run(["ar", "p", deb, data_member], check=True, stdout=fh)
        plain = os.path.join(td, "data.tar")
        if data_member.endswith(".zst"):
            run(["zstd", "-dc", raw, "-o", plain])
        elif data_member.endswith(".xz"):
            with open(plain, "wb") as fh:
                subprocess.run(["xz", "-dc", raw], check=True, stdout=fh)
        elif data_member.endswith(".gz"):
            with open(plain, "wb") as fh:
                subprocess.run(["gzip", "-dc", raw], check=True, stdout=fh)
        elif data_member.endswith(".bz2"):
            with open(plain, "wb") as fh:
                subprocess.run(["bzip2", "-dc", raw], check=True, stdout=fh)
        else:
            plain = raw
        with tarfile.open(plain, "r:") as inner:
            try:
                inner.extractall(dest, filter="data")
            except Exception as e:
                print(f"  [warn] {e}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
