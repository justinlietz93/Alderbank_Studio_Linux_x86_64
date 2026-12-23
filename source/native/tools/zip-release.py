#!/usr/bin/env python3
"""Create a deterministic Unix-mode ZIP from a complete Earthmire release folder."""
from pathlib import Path
import argparse
import stat
import zipfile

cli = argparse.ArgumentParser(description=__doc__)
cli.add_argument("folder", type=Path)
cli.add_argument("output", type=Path)
args = cli.parse_args()
root = args.folder.resolve(strict=True)
target = args.output.resolve()
if not root.is_dir() or target.is_relative_to(root):
    cli.error("Use a release directory and an output path outside it.")
with zipfile.ZipFile(target, "x", compression=zipfile.ZIP_DEFLATED) as archive:
    for member in sorted(root.rglob("*")):
        if member.is_symlink():
            raise ValueError("Release uses ordinary files: " + str(member))
        if not member.is_file():
            continue
        info = zipfile.ZipInfo((Path(root.name) / member.relative_to(root)).as_posix(), (2026, 12, 10, 0, 0, 0))
        info.create_system = 3
        permissions = 0o755 if member.stat().st_mode & 0o111 else 0o644
        info.external_attr = (stat.S_IFREG | permissions) << 16
        archive.writestr(info, member.read_bytes(), compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
print(target)
