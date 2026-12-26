"""Verify actual distributed clients agree without starting a desktop session."""
import json
import os
from pathlib import Path
import platform
import plistlib
import re
import struct
import subprocess
import sys
import tempfile


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def binary_arch(exe):
    # Compare the program's report to the actual binary, even under WoW64.
    with exe.open("rb") as stream:
        if sys.platform == "darwin":
            magic, cpu = struct.unpack("<II", stream.read(8))
            check(magic == 0xFEEDFACF and cpu == 0x0100000C, f"{exe.name}: expected a thin arm64 Mach-O")
            return "arm64"
        if sys.platform == "win32":
            check(stream.read(2) == b"MZ", "Missing DOS header")
            stream.seek(0x3C)
            stream.seek(struct.unpack("<I", stream.read(4))[0])
            check(stream.read(4) == b"PE\0\0", "Missing PE signature")
            return {0x14C: "x86", 0x8664: "x64", 0xAA64: "arm64"}[struct.unpack("<H", stream.read(2))[0]]
    return None


def windows_version(exe):
    import ctypes as ct
    from ctypes import wintypes as win

    version = ct.WinDLL("version.dll", winmode=0x800)  # system directory only
    version.GetFileVersionInfoSizeW.argtypes = (win.LPCWSTR, ct.POINTER(win.DWORD))
    version.GetFileVersionInfoW.argtypes = (win.LPCWSTR, win.DWORD, win.DWORD, win.LPVOID)
    version.VerQueryValueW.argtypes = (win.LPCVOID, win.LPCWSTR, ct.POINTER(win.LPVOID), ct.POINTER(win.UINT))
    size = version.GetFileVersionInfoSizeW(str(exe), None)
    check(size > 0, "Missing Windows version resource")
    data = ct.create_string_buffer(size)
    check(version.GetFileVersionInfoW(str(exe), 0, size, data), "Cannot load version resource")
    ptr, length = win.LPVOID(), win.UINT()
    check(version.VerQueryValueW(data, "\\", ct.byref(ptr), ct.byref(length)) and length.value >= 24,
          "Missing VS_FIXEDFILEINFO")
    info = ct.cast(ptr, ct.POINTER(win.DWORD))
    check(info[0] == 0xFEEF04BD and info[2:4] == info[4:6], "Inconsistent PE file and product versions")
    return f"{info[2] >> 16}.{info[2] & 65535}.{info[3] >> 16}"


def main(version, commit, *clients):
    with tempfile.TemporaryDirectory(prefix="版本 核对 ") as tmp:
        root = Path(tmp).resolve()
        env = dict(os.environ, HOME=str(root), CFFIXED_USER_HOME=str(root), APPDATA=str(root),
                   LOCALAPPDATA=str(root), SDL_VIDEO_DRIVER="dummy", SDL_VIDEODRIVER="dummy",
                   SDL_MAC_BACKGROUND_APP="1", SDL_WINDOW_ACTIVATE_WHEN_SHOWN="0")
        expected = None
        for name in clients:
            exe = Path(name).resolve(strict=True)
            info = json.loads(subprocess.check_output([exe, "--build-info"], cwd=root, env=env, timeout=10))
            check(info["version"] == version and info["commit"] == commit, f"{exe.name}: wrong version")
            check(info["platform"] == platform.system() and info["arch"] in ("x64", "arm64", "x86"),
                  f"{exe.name}: unexpected platform")
            check(binary_arch(exe) in (None, info["arch"]), f"{exe.name}: incorrect architecture")
            for field in ("source", "desktop"):
                check(re.fullmatch(r"[a-f0-9]{64}", info[field]), f"{exe.name}: missing {field} fingerprint")
            if expected is not None:
                check(expected == info, f"Client identity mismatch: {expected} vs {info}")
            expected = info
            if exe.stem == "MimiEnterprise":
                if sys.platform == "win32":
                    check(windows_version(exe) == version, "Windows GUI resource version mismatch")
                elif sys.platform == "darwin":
                    plist = plistlib.loads((exe.parents[1] / "Info.plist").read_bytes())
                    check(plist["CFBundleShortVersionString"] == plist["CFBundleVersion"] == version,
                          "Mac bundle version mismatch")
            check(not any(p.name == "Worlds" or p.suffix in (".cfg", ".sqlite3", ".sav") for p in root.rglob("*")),
                  f"{exe.name}: querying the version touched game data")
        print(len(clients), "matching clients", expected)


if __name__ == "__main__":
    main(*sys.argv[1:])
