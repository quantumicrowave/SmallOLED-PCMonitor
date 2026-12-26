#!/usr/bin/env python3
"""
Publishes the current FIRMWARE_VERSION for devices that update themselves.

Builds every variant and pushes them to the `firmware` branch:
    version.txt                          newest version, what devices look at
    v<version>/OTA-<chip>-<panel>.bin    one file per variant

Only the two newest versions are kept in the branch.

Usage:
    python publish.py                 build, commit and push to origin
    python publish.py --remote fork   push to another remote
    python publish.py --skip-build    use what .pio/build already has
    python publish.py --no-push       leave the commit in the local branch
"""

import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import release

BRANCH = "firmware"


def git(*args, cwd=release.REPO_ROOT, check=True):
    result = subprocess.run(["git", *args], cwd=cwd, text=True, capture_output=True)
    if check and result.returncode:
        sys.exit(f"error: git {' '.join(args)}\n{result.stderr.strip()}")
    return result


def version_key(folder: Path):
    return [int(x) for x in folder.name[1:].split(".")]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--remote", default="origin")
    parser.add_argument("--skip-build", action="store_true")
    parser.add_argument("--no-push", action="store_true")
    args = parser.parse_args()

    if git("status", "--porcelain", "--untracked-files=no").stdout.strip():
        sys.exit("error: commit your changes first, so that the published version can be rebuilt")
    version = release.read_version()
    commit = git("rev-parse", "--short", "HEAD").stdout.strip()

    if not args.skip_build:
        release.build_envs(release.locate_pio())
    for env, *_ in release.VARIANTS:
        image = release.build_dir(env) / "firmware.bin"
        if not image.exists() or version[1:].encode() not in image.read_bytes():
            sys.exit(f"error: {env} has not been built as {version}")

    remote_ref = f"refs/remotes/{args.remote}/{BRANCH}"
    git("fetch", args.remote, f"+refs/heads/{BRANCH}:{remote_ref}", check=False)
    exists = git("rev-parse", "--verify", remote_ref, check=False).returncode == 0

    with tempfile.TemporaryDirectory() as tmp:
        tree = Path(tmp) / "firmware"
        git("worktree", "add", "--detach", str(tree), remote_ref if exists else "HEAD")
        try:
            if not exists:
                git("checkout", "--orphan", "firmware-first", cwd=tree)
                git("rm", "-rfq", ".", cwd=tree)
            target = tree / version
            if target.exists():
                sys.exit(f"error: {version} is published already, raise FIRMWARE_VERSION")
            target.mkdir()
            for env, _id, tag, _label in release.VARIANTS:
                name = tag if tag.startswith("ESP32") else "ESP32-C3-" + tag
                shutil.copy2(release.build_dir(env) / "firmware.bin", target / f"OTA-{name}.bin")
            for old in sorted(tree.glob("v[0-9]*"), key=version_key)[:-2]:
                shutil.rmtree(old)
            (tree / "version.txt").write_text(version[1:] + "\n")
            (tree / "README.md").write_text(
                "Firmware for devices that update themselves. Written by `publish.py` in the main branch.\n")
            git("add", "-A", "-f", cwd=tree)
            git("commit", "-m", f"Firmware {version} ({commit})", cwd=tree)
            new = git("rev-parse", "HEAD", cwd=tree).stdout.strip()
        finally:
            git("worktree", "remove", "--force", str(tree), check=False)
            git("branch", "-D", "firmware-first", check=False)

    if args.no_push:
        git("branch", "-f", BRANCH, new)
        print(f"{version} committed to the local branch {BRANCH}")
    else:
        git("push", args.remote, f"{new}:refs/heads/{BRANCH}")
        print(f"{version} published to {args.remote}/{BRANCH}")


if __name__ == "__main__":
    main()
