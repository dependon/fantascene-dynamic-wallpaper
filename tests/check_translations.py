#!/usr/bin/env python3
"""Translation resource checks used by CI and local verification.

1. Structural checks across all 29 .ts files:
   - identical (context, source) key sets;
   - no unfinished / empty translations;
   - placeholder (%1..%9, %n) and newline counts preserved;
   - zh_CN keeps Chinese sources verbatim; other languages translate them.
2. Source coverage check (when lupdate is available):
   - runs lupdate -no-obsolete on a temp copy of src/;
   - every extracted (context, source) must already exist in all .ts files
     (new tr() strings must be added to translations before merging);
   - extra keys that no longer exist in source are reported as warnings.

Exit code 0 = OK, 1 = errors.
Set CHECK_TRANSLATIONS_SKIP_LUPDATE=1 to skip step 2.
"""

import os
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC_DIR = ROOT / "src"
TS_DIR = SRC_DIR / "translations"
EXPECTED_LANGS = 29
CJK = re.compile(r"[\u4e00-\u9fff]")
PLACEHOLDER = re.compile(r"%\d+|%n")


def load_entries(path):
    root = ET.parse(path).getroot()
    entries = {}
    unfinished = 0
    for ctx in root.findall("context"):
        name = ctx.findtext("name") or ""
        for msg in ctx.findall("message"):
            src = msg.findtext("source") or ""
            tr = msg.find("translation")
            text = (tr.text or "") if tr is not None else ""
            entries[(name, src)] = text
            if tr is None or tr.get("type") == "unfinished" or not text.strip():
                unfinished += 1
    return entries, unfinished


def find_lupdate():
    candidates = [
        os.environ.get("LUPDATE"),
        "lupdate6",
        "/usr/lib/qt6/bin/lupdate",
        "/usr/lib/qt6/bin/lupdate6",
        "lupdate",
    ]
    for cand in candidates:
        if not cand:
            continue
        path = cand if os.path.sep in cand else shutil.which(cand)
        if path and os.path.exists(path):
            return path
    return None


def check_source_coverage(repo_keys, errors):
    if os.environ.get("CHECK_TRANSLATIONS_SKIP_LUPDATE"):
        print("SKIP source coverage check (CHECK_TRANSLATIONS_SKIP_LUPDATE=1)")
        return
    lupdate = find_lupdate()
    if not lupdate:
        print("WARN: lupdate not found, skip source coverage check")
        return
    print(f"Source coverage check with {lupdate} ...")
    with tempfile.TemporaryDirectory(prefix="ts-check-") as tmp:
        work = Path(tmp) / "src"

        def ignore(_dir, names):
            return {n for n in names if n in {"release", "debug", ".moc", ".obj", ".qrc", ".u"}}

        shutil.copytree(SRC_DIR, work, ignore=ignore)
        for qm in work.glob("translations/*.qm"):
            qm.unlink()
        proc = subprocess.run(
            [lupdate, "-silent", "-no-obsolete", "fantascene-dynamic-wallpaper.pro"],
            cwd=str(work), capture_output=True, text=True, timeout=600)
        if proc.returncode != 0:
            tail = (proc.stdout + proc.stderr).strip().splitlines()[-5:]
            errors.append("lupdate failed with code %d: %s" % (proc.returncode, " | ".join(tail)))
            return

        generated_sets = []
        for ts in sorted((work / "translations").glob("*.ts")):
            try:
                entries, _ = load_entries(ts)
            except ET.ParseError as exc:
                errors.append(f"lupdate output XML error in {ts.name}: {exc}")
                continue
            generated_sets.append(set(entries.keys()))
        if not generated_sets:
            errors.append("lupdate produced no .ts files")
            return
        generated = generated_sets[0]
        for idx, keys in enumerate(generated_sets[1:], start=1):
            if keys != generated:
                errors.append("lupdate output key mismatch between languages (#%d)" % idx)

        missing = sorted(generated - repo_keys)
        extra = sorted(repo_keys - generated)
        if missing:
            errors.append("%d source strings are missing from .ts (run lupdate + translate):"
                          % len(missing))
            for ctx, src in missing[:15]:
                errors.append(f"  [{ctx}] {src!r}")
        if extra:
            print("WARN: %d .ts entries no longer exist in source (dead entries):" % len(extra))
            for ctx, src in extra[:10]:
                print(f"  [{ctx}] {src!r}")
        print(f"lupdate extracted {len(generated)} strings; repo has {len(repo_keys)}")


def main():
    errors = []
    ts_files = sorted(TS_DIR.glob("*.ts"))
    if len(ts_files) != EXPECTED_LANGS:
        print(f"ERROR: expected {EXPECTED_LANGS} .ts files, found {len(ts_files)}", file=sys.stderr)
        return 1

    base = None
    base_name = ""
    total_messages = 0
    for ts in ts_files:
        try:
            entries, unfinished = load_entries(ts)
        except ET.ParseError as exc:
            errors.append(f"{ts.name}: XML parse error: {exc}")
            continue
        if unfinished:
            errors.append(f"{ts.name}: {unfinished} unfinished/empty translations")
        if base is None:
            base, base_name = entries, ts.name
            total_messages = len(entries)
        if set(entries) != set(base):
            missing = len(set(base) - set(entries))
            extra = len(set(entries) - set(base))
            errors.append(f"{ts.name}: key set mismatch vs {base_name} "
                          f"(missing {missing}, extra {extra})")
            continue

        is_zh_cn = ts.name.endswith("_zh_CN.ts")
        # CJK-script languages (zh_TW, zh_HK, ja) may legitimately share kanji words like 取消/配色
        is_cjk_script_lang = any(ts.name.endswith(sfx) for sfx in ("_zh_CN.ts", "_zh_TW.ts", "_zh_HK.ts", "_ja.ts"))
        for key in base:
            src = key[1]
            text = entries[key]
            if sorted(PLACEHOLDER.findall(src)) != sorted(PLACEHOLDER.findall(text)):
                errors.append(f"{ts.name}: placeholder mismatch for {src!r}")
            if src.count("\n") != text.count("\n"):
                errors.append(f"{ts.name}: newline count mismatch for {src!r}")
            if CJK.search(src):
                if is_zh_cn:
                    if text != src:
                        errors.append(f"{ts.name}: zh_CN changed Chinese source {src!r}")
                elif not is_cjk_script_lang and text == src:
                    errors.append(f"{ts.name}: untranslated Chinese source {src!r}")


    check_source_coverage(set(base.keys()) if base else set(), errors)

    if errors:
        print(f"\nTRANSLATION CHECK FAILED: {len(errors)} error(s)", file=sys.stderr)
        for msg in errors[:60]:
            print(" - " + msg, file=sys.stderr)
        return 1
    print(f"TRANSLATION CHECK OK: {len(ts_files)} languages, {total_messages} messages each")
    return 0


if __name__ == "__main__":
    sys.exit(main())
