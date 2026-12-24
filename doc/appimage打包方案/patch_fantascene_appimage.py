# -*- coding: utf-8 -*-
"""Patch fantascene sources for the full-feature AppImage build (Qt 6.8.3 / el8).

1. CONFIG += c++11 -> c++17 (Qt 6.8 headers require C++17)
2. CONFIG += debug_and_release -> release only
3. RPATH -> $ORIGIN/../lib (AppImage layout: usr/bin + usr/lib)
4. defaultVideo: /usr/share/... -> applicationDirPath()/../share/... (AppImage layout)
"""
import glob
import os
import sys

root = sys.argv[1]
changed = []
for path in glob.glob(os.path.join(root, "**", "*.pro"), recursive=True):
    with open(path, "r", encoding="utf-8") as fh:
        src = fh.read()
    orig = src
    src = src.replace("CONFIG += c++11", "CONFIG += c++17")
    src = src.replace("CONFIG += debug_and_release", "CONFIG += release")
    if "TEMPLATE = app" in src and "$ORIGIN/../lib" not in src:
        src += (
            "\n# AppImage: private Qt 6.8.3 + libmpv live in ../lib relative to usr/bin\n"
            "unix:QMAKE_RPATHDIR += $ORIGIN/../lib\n"
        )
    if src != orig:
        with open(path, "w", encoding="utf-8") as fh:
            fh.write(src)
        changed.append(path)
print("PATCHED_PRO_FILES=%d" % len(changed))

wp = os.path.join(root, "src", "wallpaper.cpp")
s = open(wp, encoding="utf-8").read()
old = 'QString defaultVideo = "/usr/share/fantascene-dynamic-wallpaper/normal/normal.mp4";'
new = 'QString defaultVideo = QCoreApplication::applicationDirPath() + "/../share/fantascene-dynamic-wallpaper/normal/normal.mp4";'
n = s.count(old)
if n == 1:
    open(wp, "w", encoding="utf-8").write(s.replace(old, new))
    print("PATCHED_DEFAULT_VIDEO=1")
elif s.count(new) == 1:
    print("PATCHED_DEFAULT_VIDEO=ALREADY")
else:
    raise SystemExit("FATAL: defaultVideo line count=%d" % n)
