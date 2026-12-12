#!/usr/bin/env python3
"""Build and install the separate Ladybird Keyboard app on macOS."""

import argparse
import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "Build/release"
BROWSER = BUILD / "bin/Ladybird.app/Contents/MacOS/ladybird"
BUNDLE_ID = "local.LadybirdKeyboard"
DEFAULT_APP = Path("/Applications/Ladybird Keyboard.app")
LSREGISTER = Path("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister")


def run(*args, **kwargs):
    subprocess.run(args, check=True, **kwargs)


def build(*targets):
    cargo = Path(subprocess.check_output(["rustup", "which", "cargo"], text=True).strip())
    rustc = subprocess.check_output(["rustup", "which", "rustc"], text=True).strip()
    worktrees = subprocess.check_output(["git", "worktree", "list", "--porcelain"], text=True)
    main_tree = Path(worktrees.splitlines()[0].removeprefix("worktree "))
    env = dict(os.environ, CMAKE_BUILD_PARALLEL_LEVEL="2", CARGO_BUILD_JOBS="2",
               PATH=str(cargo.parent) + os.pathsep + os.environ["PATH"],
               LADYBIRD_SOURCE_DIR=str(ROOT), LADYBIRD_MAIN_SOURCE_DIR=str(main_tree),
               VCPKG_ROOT=str(main_tree / "Build/vcpkg-release"))
    if not (BUILD / "CMakeCache.txt").exists():
        run(sys.executable, "Meta/ladybird.py", "build", "-j", "2", "help", env=env)
    run("cmake", "-S", ".", "-B", BUILD, f"-DRUST_CARGO={cargo}", f"-DRUST_RUSTC={rustc}",
        "-DLADYBIRD_ENABLE_SPARKLE=OFF", env=env)
    run("cmake", "--build", BUILD, "--parallel", "2", "--target", *targets, env=env)


def bundle_id(app):
    return subprocess.check_output(
        ["/usr/libexec/PlistBuddy", "-c", "Print CFBundleIdentifier", app / "Contents/Info.plist"], text=True
    ).strip()


def install(app):
    if app.is_symlink() or (app.exists() and bundle_id(app) != BUNDLE_ID):
        raise SystemExit(f"Choose a Ladybird Keyboard destination. Refusing to replace {app}")
    app.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".ladybird-install-", dir=app.parent) as directory:
        staging = Path(directory)
        run("cmake", "--install", BUILD, "--prefix", staging, "--component", "ladybird_Runtime", "--strip")
        run(sys.executable, "Meta/package-macos-test-bundle.py", "--build-dir", BUILD,
            "--install-dir", staging, "--output", staging / "keyboard.tar.gz")
        candidate = staging / "bundle/Ladybird.app"
        if bundle_id(candidate) != BUNDLE_ID:
            raise SystemExit("Unexpected bundle identifier in build")
        run("codesign", "--verify", "--deep", "--strict", candidate)
        run(sys.executable, "Tests/UI/Qt/check-keyboard-hints.py", candidate / "Contents/MacOS/ladybird")
        if app.exists():
            if app.is_symlink() or bundle_id(app) != BUNDLE_ID:
                raise SystemExit(f"Destination changed during packaging: {app}")
            rollback = Path(tempfile.mkdtemp(prefix="ladybird-rollback-", dir=ROOT / "Build"))
            previous = rollback / app.name
            shutil.copytree(app, previous, symlinks=True, copy_function=shutil.copy2)
            run("codesign", "--verify", "--deep", "--strict", previous)
            swap = ctypes.CDLL(None, use_errno=True).renamex_np
            swap.argtypes = [ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint]
            if swap(os.fsencode(candidate), os.fsencode(app), 2):  # RENAME_SWAP
                raise OSError(ctypes.get_errno(), f"Could not replace {app}")
            print(f"Previous app: {previous}")
        else:
            candidate.rename(app)
    print(f"Installed {app}")
    if LSREGISTER.is_file():
        run(LSREGISTER, "-f", app)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("build", "test", "install", "run"))
    args = parser.parse_args()
    if sys.platform != "darwin":
        raise SystemExit("This Taskfile targets macOS")
    os.chdir(ROOT)
    app = Path(os.environ.get("KEYBOARD_APP", str(DEFAULT_APP))).expanduser().absolute()
    if args.operation == "run":
        if not app.is_dir() or bundle_id(app) != BUNDLE_ID:
            raise SystemExit(f"Ladybird Keyboard is missing at {app}. Run task install.")
        run("open", app)
    elif args.operation == "test":
        build("ladybird", "TestUIQt", "TestKeyboardBrowser")
        run(BUILD / "bin/TestUIQt", "keyboard_*", timeout=60)
        run(BUILD / "bin/KeyboardTest/Contents/MacOS/TestKeyboardBrowser", "--test-mode", timeout=90)
        for check in ("hints", "content-filters"):
            run(sys.executable, f"Tests/UI/Qt/check-keyboard-{check}.py", BROWSER, timeout=100)
    else:
        build("ladybird")
        if args.operation == "install":
            install(app)


if __name__ == "__main__":
    main()
