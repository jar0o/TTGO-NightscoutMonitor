"""Compile a PlatformIO environment without accessing a serial port."""
import argparse
import os
from pathlib import Path
import subprocess
import sys

project = Path(__file__).resolve().parents[1]
workspace = project.parent.parent
shared = (project.parent.name == "Health" and (workspace / "AGENTS.md").is_file()
          and (workspace / ".tools/platformio").is_dir())
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--configured", action="store_true", help="use private Nightscout settings")
parser.add_argument("--ble-probe", action="store_true", help="include the passive BLE diagnostic screen")
args = parser.parse_args()
env = dict(os.environ, PLATFORMIO_SETTING_ENABLE_TELEMETRY="no",
           PLATFORMIO_SETTING_CHECK_PLATFORMIO_INTERVAL="0", PYTHONDONTWRITEBYTECODE="1")
target = "ttgo" if args.configured else "check"
if args.ble_probe:
    target = "ble-" + target

# A standalone checkout uses PlatformIO's normal directories and include/.
# In the shared workspace, isolate caches, private settings and each build target.
private = project / "include"
if shared:
    storage = workspace / ".local/ttgo"
    private = storage / "private"
    build = "build" if target == "ttgo" else "build-" + target
    env.update(PLATFORMIO_CORE_DIR=str(workspace / ".tools/platformio"),
               PLATFORMIO_CACHE_DIR=str(workspace / ".cache/platformio"),
               PLATFORMIO_BUILD_DIR=str(storage / build))

if args.configured:
    for name in ("secrets.h", "g7_target.h", "ttgo_weather_private.h"):
        if shared and (project / "include" / name).exists():
            parser.error(f"Keep {name} in the private directory only.")
        if name == "secrets.h" or (name == "g7_target.h" and args.ble_probe):
            if not (private / name).is_file():
                parser.error(f"Missing {private / name}")
    if shared:
        env["PLATFORMIO_BUILD_FLAGS"] = f'-I"{private.as_posix()}"'

sys.exit(subprocess.call([sys.executable, "-m", "platformio", "run", "-e", target, "-j", "4"],
                         cwd=project, env=env))
