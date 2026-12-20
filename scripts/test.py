"""Compile and run the offline C++ tests after scripts/build.py."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    project = Path(__file__).resolve().parents[1]
    library = project / ".pio/libdeps/check/ArduinoJson/src"
    if not (library / "ArduinoJson.h").is_file():
        sys.exit("Run python scripts/build.py first to install the check dependencies.")

    # Use the same portable ArduinoJson subset as the firmware. The fixtures need
    # only a C runtime, which also lets Zig cc run them without a system C++ SDK.
    flags = ["-std=c++11", "-fno-exceptions", "-Iinclude", f"-I{library}",
             "-DARDUINOJSON_ENABLE_STD_STREAM=0", "-DARDUINOJSON_ENABLE_STD_STRING=0",
             "-DARDUINOJSON_ENABLE_STRING_VIEW=0"]
    compiler = os.environ.get("CXX") or shutil.which("c++") or shutil.which("g++")
    env = os.environ.copy()
    if compiler:
        command = [compiler]
    elif importlib.util.find_spec("ziglang"):
        command = [sys.executable, "-m", "ziglang", "cc"]
        cache = project / ".pio/host-tests"
        env.setdefault("ZIG_LOCAL_CACHE_DIR", str(cache / "zig-local"))
        env.setdefault("ZIG_GLOBAL_CACHE_DIR", str(cache / "zig-global"))
    else:
        sys.exit("Install a C++11 compiler or run python -m pip install ziglang==0.13.0.")

    cases = sorted((project / "tests").glob("*.cpp"))
    if not cases:
        sys.exit("No C++ test files found.")
    with tempfile.TemporaryDirectory(dir=project / ".pio") as output:
        for case in cases:
            binary = Path(output) / (case.stem + (".exe" if os.name == "nt" else ""))
            print(f"Testing {case.name}", flush=True)
            subprocess.run([*command, *flags, str(case), "-o", str(binary)],
                           cwd=project, env=env, check=True)
            subprocess.run([str(binary)], cwd=project, check=True)


if __name__ == "__main__":
    main()
