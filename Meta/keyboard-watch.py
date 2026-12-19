"""Install or remove a per-user, check-only Ladybird release monitor."""
import argparse
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LABEL = "local.LadybirdKeyboard.release-check"
DOMAIN = f"gui/{os.getuid()}"
AGENT = Path.home() / "Library/LaunchAgents" / f"{LABEL}.plist"
SUPPORT = Path.home() / "Library/Application Support/LadybirdKeyboard/ReleaseCheck"
CHECK = SUPPORT / "keyboard-release.py"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=["start", "stop", "status"])
    args = parser.parse_args()
    if sys.platform != "darwin":
        parser.error("This monitor uses macOS launchd")
    target = f"{DOMAIN}/{LABEL}"
    loaded = subprocess.run(["launchctl", "print", target], capture_output=True).returncode == 0
    if args.operation == "status":
        print("Daily check enabled" if loaded else "Daily check disabled")
        status = SUPPORT / "status.txt"
        print(status.read_text().rstrip() if status.exists() else "No check completed yet")
        return
    if AGENT.exists() and plistlib.loads(AGENT.read_bytes()).get("EnvironmentVariables", {}).get("KEYBOARD_CHECK_ROOT") != str(ROOT):
        parser.error(f"Another checkout owns {AGENT}")
    if loaded:
        subprocess.run(["launchctl", "bootout", target], check=True)
    AGENT.unlink(missing_ok=True)
    if args.operation == "stop":
        return
    AGENT.parent.mkdir(parents=True, exist_ok=True)
    SUPPORT.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / "Meta/keyboard-release.py", CHECK)
    AGENT.write_bytes(plistlib.dumps({
        "Label": LABEL,
        "ProgramArguments": [sys.executable, "-I", str(CHECK), "check"],
        "EnvironmentVariables": {"KEYBOARD_CHECK_ROOT": str(ROOT), "GIT_TERMINAL_PROMPT": "0"},
        "RunAtLoad": True,
        "StartInterval": 86400,
        "ProcessType": "Background",
    }))
    subprocess.run(["launchctl", "bootstrap", DOMAIN, AGENT], check=True)


if __name__ == "__main__":
    main()
