#!/usr/bin/env python3
"""Copy build artifacts into build/firmware/ with an atomic rename."""

import os
import re
import shutil
from pathlib import Path


def _project_root():
    return Path(os.environ.get("PROJECT_DIR", os.getcwd()))


def _version(root):
    ini = root / "version.ini"
    match = re.search(r"product_version\s*=\s*([0-9]+\.[0-9]+\.[0-9]+)", ini.read_text())
    return match.group(1) if match else "0.0.0"


def _atomic_copy(src, dst):
    tmp = dst.with_name(dst.name + ".tmp")
    shutil.copy2(src, tmp)
    os.replace(tmp, dst)
    print(f"[copy_firmware] {src} -> {dst}")


def copy_firmware(target, source, env):
    build_dir = Path(env.subst("$BUILD_DIR"))
    pioenv = env.subst("$PIOENV")
    root = _project_root()
    firmware_dir = root / "build" / "firmware"

    if env.subst("$PIOPLATFORM") == "native":
        candidates = [build_dir / env.subst("$PROGNAME"), build_dir / "program"]
        src = next((c for c in candidates if c.is_file()), None)
        if src is None:
            print(f"[copy_firmware] no native binary in {build_dir}, skipping")
            return
        dst = firmware_dir / pioenv
    else:
        src = build_dir / "firmware.bin"
        if not src.is_file():
            print(f"[copy_firmware] {src} not found, skipping")
            return
        dst = firmware_dir / f"fds185-{_version(root)}-{pioenv}.bin"

    firmware_dir.mkdir(parents=True, exist_ok=True)
    _atomic_copy(src, dst)


if __name__ == "__main__":
    print("[copy_firmware] Run via PlatformIO extra_scripts, not standalone")
else:
    Import("env")  # noqa: F821 - provided by PlatformIO
    env.AddPostAction("$BUILD_DIR/${PROGNAME}", copy_firmware)  # noqa: F821
    env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", copy_firmware)  # noqa: F821
