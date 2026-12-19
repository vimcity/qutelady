#!/usr/bin/env python3
"""Build and install the separate qutelady app on macOS or Linux."""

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
MAC = sys.platform == "darwin"
BROWSER = BUILD / ("bin/Ladybird.app/Contents/MacOS/ladybird" if MAC else "bin/ladybird")
SMOKE = BUILD / ("bin/KeyboardTest/Contents/MacOS/TestKeyboardBrowser" if MAC else "bin/TestKeyboardBrowser")
LINUX_ROOT = Path.home() / ".local/opt/qutelady"
LEGACY = Path("/Applications/Ladybird Keyboard.app")
BUNDLE_ID = "local.LadybirdKeyboard"
DEFAULT_APP = Path("/Applications/qutelady.app")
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
        raise SystemExit(f"Choose a qutelady destination. Refusing to replace {app}")
    migrate = app == DEFAULT_APP and LEGACY.exists()
    if migrate and (LEGACY.is_symlink() or bundle_id(LEGACY) != BUNDLE_ID):
        raise SystemExit("Unexpected old bundle. Refusing to migrate it.")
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
        if migrate:
            # A running browser still needs its bundle to launch helpers.
            processes = subprocess.check_output(["/bin/ps", "-axo", "comm="], text=True)
            if any(name.strip().startswith(str(LEGACY) + "/") for name in processes.splitlines()):
                print("Old app still running. Quit it before opening qutelady. Next install will archive it.")
                migrate = False
        if migrate:
            if app.is_symlink() or LEGACY.is_symlink() or bundle_id(LEGACY) != BUNDLE_ID:
                raise SystemExit("Application path changed during migration")
            run("codesign", "--verify", "--deep", "--strict", LEGACY)
            if app.exists():
                archive = Path(tempfile.mkdtemp(prefix="ladybird-legacy-", dir=ROOT / "Build"))
                LEGACY.rename(archive / LEGACY.name)
                print(f"Archived old app in {archive}")
            else:
                LEGACY.rename(app)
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


def install_linux():
    # Use an upstream runtime install in its own prefix so helpers and resources
    # resolve relative to the browser. Switch only after the staged binary works.
    LINUX_ROOT.mkdir(parents=True, exist_ok=True)
    current = LINUX_ROOT / "current"
    command = Path.home() / ".local/bin/qutelady"
    desktop = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "applications/local.qutelady.desktop"
    for path in (command, desktop):
        path.parent.mkdir(parents=True, exist_ok=True)
    target = current / "bin/ladybird"
    if os.path.lexists(command) and (not command.is_symlink() or command.readlink() != target):
        raise SystemExit(f"Refusing to replace {command}")
    if os.path.lexists(current) and (not current.is_symlink() or current.readlink().parent != LINUX_ROOT):
        raise SystemExit(f"Refusing to replace {current}")
    if desktop.is_symlink() or (desktop.exists() and "X-Qutelady-Managed=true" not in desktop.read_text().splitlines()):
        raise SystemExit(f"Refusing to replace {desktop}")
    release = Path(tempfile.mkdtemp(prefix="release-", dir=LINUX_ROOT))
    try:
        run("cmake", "--install", BUILD, "--prefix", release, "--component", "ladybird_Runtime", "--strip")
        run(sys.executable, "Tests/UI/Qt/check-keyboard-hints.py", release / "bin/ladybird", timeout=100)
        shutil.copyfile(ROOT / "Meta/CMake/freedesktop/org.ladybird.Ladybird.svg", release / "qutelady.svg")
    except BaseException:
        shutil.rmtree(release)
        raise
    with tempfile.TemporaryDirectory(dir=LINUX_ROOT) as temp:
        link = Path(temp) / "current"
        link.symlink_to(release, target_is_directory=True)
        if current.is_symlink():
            print(f"Previous release: {current.readlink()}")
        link.replace(current)
    if not command.is_symlink():
        command.symlink_to(target)
    executable = str(command).replace("%", "%%").replace('"', '\\"')
    entry = f"""[Desktop Entry]
Name=qutelady
Type=Application
Exec="{executable}" %U
Icon={current / 'qutelady.svg'}
Categories=Network;WebBrowser;
MimeType=text/html;x-scheme-handler/http;x-scheme-handler/https;
X-Qutelady-Managed=true
"""
    with tempfile.NamedTemporaryFile(dir=desktop.parent, mode="w", delete=False) as staged:
        staged.write(entry)
    os.replace(staged.name, desktop)
    print(f"Installed {command} and {desktop}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=("build", "test", "install", "run"))
    args = parser.parse_args()
    if sys.platform not in ("darwin", "linux"):
        raise SystemExit("qutelady supports macOS and Linux")
    os.chdir(ROOT)
    app = Path(os.environ.get("KEYBOARD_APP", str(DEFAULT_APP))).expanduser().absolute()
    if args.operation == "run":
        if not MAC:
            run(LINUX_ROOT / "current/bin/ladybird")
            return
        if not app.is_dir() or bundle_id(app) != BUNDLE_ID:
            raise SystemExit(f"qutelady is missing at {app}. Run task install.")
        run("open", app)
    elif args.operation == "test":
        build("ladybird", "TestUIQt", "TestKeyboardBrowser")
        checks = subprocess.run([BUILD / "bin/TestUIQt", "keyboard_*"], capture_output=True,
                                text=True, timeout=60)
        print(checks.stdout, flush=True)
        print(checks.stderr, file=sys.stderr, flush=True)
        checks.check_returncode()
        if not any("Running " in line and " cases" in line and "Running 0 cases" not in line
                   for line in (checks.stdout + checks.stderr).splitlines()):
            raise SystemExit("No keyboard tests ran")
        prefix = [] if MAC else ["xvfb-run", "-a"]
        run(*prefix, SMOKE, "--test-mode", timeout=90)
        for check in ("hints", "content-filters"):
            run(sys.executable, f"Tests/UI/Qt/check-keyboard-{check}.py", BROWSER, timeout=100)
    elif args.operation == "install":
        # Runtime packaging includes WebDriver. On macOS sign after all helpers link.
        build("sign_ladybird_bundle" if MAC else "WebDriver")
        if MAC:
            install(app)
        else:
            install_linux()
    else:
        build("ladybird")


if __name__ == "__main__":
    main()
