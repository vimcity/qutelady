"""Test the Linux install layout with a stand-in runtime. No web engine is built."""
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile


def main():
    if sys.platform != "linux":
        raise SystemExit("Run on Linux")
    root = Path(__file__).resolve().parents[3]
    with tempfile.TemporaryDirectory() as directory:
        home = Path(directory)
        os.environ.update(HOME=directory, XDG_DATA_HOME=str(home / "data"))
        os.chdir(home)
        (home / "CMakeLists.txt").write_text('''cmake_minimum_required(VERSION 3.16)
project(InstallFixture NONE)
install(PROGRAMS ladybird DESTINATION bin COMPONENT ladybird_Runtime)
''')
        browser = home / "ladybird"
        browser.write_text("#!/bin/sh\necho test-browser\n")
        subprocess.run(["cmake", "-S", ".", "-B", "build"], check=True)
        checks = home / "Tests/UI/Qt"
        checks.mkdir(parents=True)
        (checks / "check-keyboard-hints.py").write_text(
            'import subprocess,sys\nsys.exit(subprocess.check_output([sys.argv[1]]) != b"test-browser\\n")\n')
        install = runpy.run_path(str(root / "Meta/keyboard-local.py"))["install_linux"]
        install.__globals__["BUILD"] = home / "build"
        install()
        command = home / ".local/bin/qutelady"
        old = command.resolve(strict=True)
        install()
        current = command.resolve(strict=True)
        assert current != old and old.is_file()
        assert subprocess.check_output([command]) == b"test-browser\n"
        desktop = home / "data/applications/local.qutelady.desktop"
        assert f'Exec="{command}" %U' in desktop.read_text()
        if shutil.which("desktop-file-validate"):
            subprocess.run(["desktop-file-validate", desktop], check=True)
        browser.write_text("#!/bin/sh\nexit 0\n")
        try:
            install()
        except subprocess.CalledProcessError:
            assert command.resolve(strict=True) == current
        else:
            raise AssertionError("Failed candidate replaced the running build")
        print("PASS Linux install, desktop entry, rollback and failed candidate")


if __name__ == "__main__":
    main()
