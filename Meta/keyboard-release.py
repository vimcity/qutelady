#!/usr/bin/env python3
"""Check official releases and build the keyboard patch series in a separate Git worktree."""

import argparse
from datetime import datetime
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(os.environ.get("KEYBOARD_CHECK_ROOT", Path(__file__).resolve().parents[1]))
UPSTREAM = "https://github.com/LadybirdBrowser/ladybird.git"
RELEASE = re.compile(r"[0-9]{4}\.[0-9]+\.[0-9]+")
BROWSER = Path("Build/release/bin/Ladybird.app/Contents/MacOS/ladybird")


def git(*args, cwd=ROOT):
    return subprocess.check_output(["git", *args], cwd=cwd, text=True, timeout=90).strip()


def releases():
    output = git("ls-remote", "--tags", UPSTREAM, "refs/tags/20*")
    result = {}
    for line in output.splitlines():
        oid, ref = line.split()
        tag = ref.removeprefix("refs/tags/").removesuffix("^{}")
        if RELEASE.fullmatch(tag) and (ref.endswith("^{}") or tag not in result):
            result[tag] = oid
    if not result:
        raise SystemExit("No calendar-version releases found upstream")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("operation", choices=["check", "candidate", "drift"])
    parser.add_argument("tag", nargs="?", help="official release (required for a build)")
    args = parser.parse_args()
    available = releases()
    newest = max(available, key=lambda tag: tuple(map(int, tag.split("."))))
    base = git("describe", "--tags", "--first-parent", "--abbrev=0", "--match", "20*")
    if available.get(base) != git("rev-parse", f"{base}^{{commit}}"):
        raise SystemExit(f"Local base {base} does not match the official tag")
    tag = args.tag or newest
    if tag not in available:
        raise SystemExit("Requested tag is absent from the official remote")
    print(f"Local base {base}, latest {newest}, selected {tag} at {available[tag]}", flush=True)
    if args.operation == "check" and tag != base:
        print(f"Review release {tag} before building it with task candidate TAG={tag}")
    if args.operation == "check":
        return
    if args.operation == "drift":
        if args.tag:
            parser.error("drift compares the committed patch series against upstream master")
        ref = "refs/keyboard-review/master"
        subprocess.run(["git", "fetch", "--no-tags", "--no-write-fetch-head", UPSTREAM,
                        f"refs/heads/master:{ref}"], cwd=ROOT, check=True)
        tip = git("rev-parse", ref)
        paths = set(git("diff", "--name-only", base, "HEAD").splitlines())
        overlap = paths.intersection(git("diff", "--name-only", base, tip).splitlines())
        print(f"{len(overlap)} of {len(paths)} committed fork paths also changed on master at {tip[:12]}")
        # Compare only our patch delta. A regular merge also brings release-branch backports.
        result = subprocess.run(["git", "merge-tree", "--write-tree", "--name-only",
                                 f"--merge-base={base}", "HEAD", tip], cwd=ROOT, capture_output=True, text=True)
        if result.returncode == 1 and result.stdout:
            conflicts = result.stdout.split("\n\n", 1)[0].splitlines()[1:]
            print("Predicted conflicts with upstream master")
            print(*conflicts, sep="\n")
            raise SystemExit(1)
        if result.returncode:
            raise SystemExit(result.stderr)
        print("Clean aggregate merge. Individual commits and build compatibility still need testing.")
        return
    if args.tag is None:
        parser.error("candidate requires an explicit release tag")

    head = git("rev-parse", "HEAD")
    revisions = git("rev-list", "--reverse", f"{base}..{head}").splitlines()
    if not revisions or git("rev-list", "--merges", f"{base}..{head}"):
        raise SystemExit("Expected a linear keyboard patch series after the base tag")
    candidate = ROOT.parent / f"ladybird-keyboard-{tag}-{head[:10]}"
    def marker_path():
        return Path(git("rev-parse", "--absolute-git-dir", cwd=candidate)) / "keyboard-candidate"

    def source_record():
        return f"{head} {available[tag]} {git('rev-parse', 'HEAD', cwd=candidate)}"

    if candidate.exists():
        if Path(git("rev-parse", "--show-toplevel", cwd=candidate)).resolve() != candidate.resolve():
            raise SystemExit(f"Existing directory is not a candidate worktree: {candidate}")
        marker = marker_path()
        if not marker.is_file() or marker.read_text().strip() != source_record() or git("status", "--porcelain", cwd=candidate):
            raise SystemExit(f"Existing candidate has a different revision or local edits: {candidate}")
    else:
        subprocess.run(["git", "fetch", "--no-tags", UPSTREAM, f"refs/tags/{tag}:refs/tags/{tag}"], cwd=ROOT, check=True)
        if git("rev-parse", f"{tag}^{{commit}}") != available[tag]:
            raise SystemExit("The official tag changed during the fetch. Run check again.")
        subprocess.run(["git", "worktree", "add", "--detach", str(candidate), available[tag]], cwd=ROOT, check=True)
        if tag == base:
            subprocess.run(["git", "merge", "--ff-only", head], cwd=candidate, check=True)
        else:
            subprocess.run(["git", "cherry-pick", *revisions], cwd=candidate, check=True)
            subprocess.run(["git", "range-diff", f"{base}..{head}", f"{available[tag]}..HEAD"], cwd=candidate, check=True)
        marker_path().write_text(source_record() + "\n")
    if sys.platform != "darwin":
        raise SystemExit(f"Sources prepared at {candidate}. The bundle check currently targets macOS.")
    cargo_bin = Path(subprocess.check_output(["rustup", "which", "cargo"], cwd=candidate, text=True).strip()).parent
    env = dict(os.environ, CMAKE_BUILD_PARALLEL_LEVEL="2", CARGO_BUILD_JOBS="2",
               PATH=str(cargo_bin) + os.pathsep + os.environ["PATH"])
    # The configure preset can find Homebrew Rust before PATH. Configure dependencies
    # with the upstream driver, then set both cached compiler paths before compiling.
    subprocess.run([sys.executable, "Meta/ladybird.py", "build", "-j", "2", "help"], cwd=candidate, env=env, check=True, stdout=subprocess.DEVNULL)
    main_tree = Path(git("worktree", "list", "--porcelain", cwd=candidate).splitlines()[0].removeprefix("worktree "))
    env.update(LADYBIRD_SOURCE_DIR=str(candidate), LADYBIRD_MAIN_SOURCE_DIR=str(main_tree),
               VCPKG_ROOT=str(main_tree / "Build/vcpkg-release"))
    subprocess.run(["cmake", "-S", ".", "-B", "Build/release", f"-DRUST_CARGO={cargo_bin / 'cargo'}",
                    f"-DRUST_RUSTC={cargo_bin / 'rustc'}", "-DLADYBIRD_ENABLE_SPARKLE=OFF"],
                   cwd=candidate, env=env, check=True)
    subprocess.run(["cmake", "--build", "Build/release", "--target", "ladybird", "--parallel", "2"],
                   cwd=candidate, env=env, check=True)
    subprocess.run([sys.executable, "Tests/UI/Qt/check-keyboard-hints.py", BROWSER], cwd=candidate, check=True)
    subprocess.run([sys.executable, "Tests/UI/Qt/check-keyboard-content-filters.py", BROWSER], cwd=candidate, check=True)
    subprocess.run(["cmake", "--build", "Build/release", "--target", "TestUIQt", "TestKeyboardBrowser",
                    "--parallel", "2"], cwd=candidate, env=env, check=True)
    checks = subprocess.run(["Build/release/bin/TestUIQt", "keyboard_*"], cwd=candidate, check=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
    print(checks.stdout, flush=True)
    if not re.search(r"Running [1-9][0-9]* cases", checks.stdout):
        raise SystemExit("No keyboard tests ran")
    subprocess.run(["Build/release/bin/KeyboardTest/Contents/MacOS/TestKeyboardBrowser", "--test-mode"], cwd=candidate, check=True, timeout=75)
    print(f"Built {git('rev-parse', 'HEAD', cwd=candidate)} at {candidate / BROWSER}", flush=True)


if __name__ == "__main__":
    if "KEYBOARD_CHECK_ROOT" not in os.environ:
        main()
    else:
        # The installed LaunchAgent runs a reviewed snapshot, always in check mode.
        sys.argv[1:] = ["check"]
        status = Path(__file__).with_name("status.txt")
        from contextlib import redirect_stdout
        from io import StringIO
        output = StringIO()
        try:
            with redirect_stdout(output):
                main()
        except (Exception, SystemExit) as error:
            status.write_text(f"{datetime.now().astimezone()}  Check failed: {error}\n")
            raise
        report = output.getvalue()
        previous = status.read_text() if status.exists() else ""
        status.write_text(f"{datetime.now().astimezone()}  {report}")
        if "Review release" in report and report not in previous:
            subprocess.run(["/usr/bin/osascript", "-e",
                            'display notification "New Ladybird release available. Run task check in ladybird-keyboard." with title "Ladybird Keyboard"'])
