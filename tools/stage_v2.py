#!/usr/bin/env python3
"""Copy a SmoothieV2 source tree for host instrumentation, leaving it untouched."""
import argparse
from pathlib import Path
import shutil
import sys

REQUIRED = ("main.cpp", "Dispatcher.cpp", "robot/Robot.cpp", "robot/Planner.cpp",
            "robot/Conveyor.cpp", "robot/StepTicker.cpp")


def stage(source: Path, destination: Path) -> None:
    source = source.resolve()
    destination = destination.resolve()
    firmware = source / "Firmware" if (source / "Firmware").is_dir() else source
    src = firmware / "src"
    missing = ["src/" + name for name in REQUIRED if not (src / name).is_file()]
    missing += [name for name in ("Hal/src/tmr-setup.h", "RTOS/include/FreeRTOS.h")
                if not (firmware / name).is_file()]
    if missing:
        raise ValueError("not a complete SmoothieV2 source tree; missing: " + ", ".join(missing))
    if destination == source or source in destination.parents:
        raise ValueError("stage must be outside the firmware source tree")
    if destination.exists():
        raise ValueError(f"stage already exists: {destination}")
    destination.mkdir(parents=True)
    for name in ("src", "Hal", "RTOS"):
        shutil.copytree(firmware / name, destination / name, symlinks=False)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="SmoothieV2 checkout or Firmware directory")
    parser.add_argument("destination", type=Path, help="new staging directory")
    args = parser.parse_args()
    try:
        stage(args.source, args.destination)
    except (OSError, ValueError) as exc:
        print(f"SmoothieV2 staging failed: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
