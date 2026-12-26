"""Compile the exact two runtime Metal shader variants without opening a window."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path


def metal_compiler():
    compiler = ["xcrun", "-sdk", "macosx", "metal"]
    if not subprocess.run(compiler + ["--version"], capture_output=True).returncode:
        return compiler
    # xcrun can still resolve the stub immediately after installing the
    # separate Metal component. Ask this Xcode for its mounted toolchain.
    component = subprocess.run(["xcodebuild", "-showComponent", "MetalToolchain", "-json"],
                               capture_output=True)
    if not component.returncode and component.stdout.strip():
        info = json.loads(component.stdout)
        if info.get("status") == "installed" and info.get("toolchainSearchPath"):
            binary = Path(info["toolchainSearchPath"]) / "Metal.xctoolchain/usr/bin/metal"
            if binary.is_file() and not subprocess.run([binary, "--version"], capture_output=True).returncode:
                return [str(binary)]
    return None


def main():
    header = Path(sys.argv[1]).read_text(encoding="utf-8")
    code = header.split('R"METAL(', 1)[1].split(')METAL"', 1)[0]
    if ("@shared_math@" in code or '#include "transport.h"' in code or '#include "bounce.h"' in code
            or '#include "reconstruct.h"' in code
            or not all(symbol in code for symbol in ("fragment Pixel tracePS", "fragment Primary primaryPS",
                                                      "cameraTransport [[function_constant(0)]]",
                                                      "float4 cameraPath(", "float3 pathFilter(", "Irradiance traceLighting("))):
        raise ValueError("Incomplete embedded Metal shader source")
    compiler = metal_compiler()
    if not compiler:
        print("Metal compiler unavailable. Install the Metal toolchain in Xcode for offline validation.")
        return 77
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "MimiEnterprise.metal"
        src.write_text(code, encoding="utf-8")
        for name, standard, flags in [
                ("raster", "2.3", []), ("trace", "2.4", ["-DMIMI_METAL_RAYS=1"])]:
            target = src.with_name(name + ".air")
            # Keep the test independent of caches in the player's home directory.
            subprocess.run(compiler + [f"-fmodules-cache-path={tmp}/modules", "-std=macos-metal" + standard,
                                       *flags, "-c", src, "-o", target], check=True)
            if not target.stat().st_size:
                raise RuntimeError(name + " produced no shader code")
            print("Compiled", name, standard)
    return 0


if __name__ == "__main__":
    sys.exit(main())
