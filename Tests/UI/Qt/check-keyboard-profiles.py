#!/usr/bin/env python3
"""Verify default macOS profile separation using two build artifacts and empty XDG roots."""

import argparse
import os
from pathlib import Path
import plistlib
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("upstream", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ladybird-keyboard-profiles-") as directory:
        root = Path(directory)
        env = dict(os.environ)
        roots = {}
        for kind in ("CONFIG_HOME", "DATA_HOME", "CACHE_HOME", "RUNTIME_DIR"):
            location = root / kind
            location.mkdir(mode=0o700)
            roots[kind] = location
            env["XDG_" + kind] = str(location)

        page = root / "test.html"
        page.write_text("<p>profile-check-ok</p>")
        identifiers = []
        for binary, namespace in ((args.upstream, "Ladybird"), (args.candidate, "LadybirdKeyboard")):
            executable = binary.resolve()
            with (executable.parents[1] / "Info.plist").open("rb") as info:
                identifiers.append(plistlib.load(info)["CFBundleIdentifier"])
            profile = roots["DATA_HOME"] / namespace / "Profiles/developer"
            if profile.exists():
                raise SystemExit(f"{namespace} data profile already existed before launch")
            run = subprocess.run([executable, "--headless=text", page.as_uri()], env=env, capture_output=True, text=True, timeout=60, check=True)
            if "profile-check-ok" not in run.stdout:
                raise SystemExit(f"{namespace} failed to render local page")
            for location in roots.values():
                if not (location / namespace / "Profiles/developer").is_dir():
                    raise SystemExit(f"{namespace} did not create its expected profile under {location.name}")
        if identifiers[0] == identifiers[1] or identifiers[1] != "local.LadybirdKeyboard":
            raise SystemExit(f"Unexpected bundle identifiers {identifiers}")
        print("PASS distinct bundle identifiers and default config, data, cache and runtime profile paths")


if __name__ == "__main__":
    main()
