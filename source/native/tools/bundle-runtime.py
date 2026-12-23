#!/usr/bin/env python3
"""Recreate the runtime from installed Debian x86-64 shared libraries only."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from runtime_notices import package_for, copy_notices


ROOTS = ("libSDL2-2.0.so.0", "libjson-c.so.5", "libstdc++.so.6", "libgcc_s.so.1")
LOADER = "ld-linux-x86-64.so.2"
CLEAN_ENV = {"PATH": "/usr/sbin:/usr/bin:/sbin:/bin", "LC_ALL": "C"}


def output(*args):
    return subprocess.check_output(args, text=True, env=CLEAN_ENV)


def installed():
    cache = output("ldconfig", "-p")
    roots = {}
    for name in ROOTS:
        found = re.search(r"^\s*" + re.escape(name) + r" \([^)]*x86-64[^)]*\) => (/.*)$", cache, re.M)
        if not found:
            raise RuntimeError(f"Cannot find installed x86-64 library {name}")
        roots[name] = Path(found[1])
    return roots


def resolve():
    roots = installed()
    libs = {}

    def add(name, path):
        source = path.resolve(strict=True)
        if name in libs and libs[name] != source:
            raise RuntimeError(f"Conflicting resolutions for {name}")
        libs[name] = source

    for name, path in roots.items():
        add(name, path)
        for raw in output("ldd", path).splitlines():
            line = raw.strip()
            if not line or line.startswith("linux-vdso.so."):
                continue
            match = re.fullmatch(r"(\S+) => (/.+) \(0x[\da-fA-F]+\)", line)
            if match:
                add(match[1], Path(match[2]))
                continue
            match = re.fullmatch(r"(/.+) \(0x[\da-fA-F]+\)", line)
            if match:
                dependency = Path(match[1])
                add(dependency.name, dependency)
                continue
            raise RuntimeError(f"Unresolved ldd entry for {name}: {line}")
    if not {"libc.so.6", "libm.so.6", LOADER} <= libs.keys():
        raise RuntimeError("C runtime or private ELF interpreter is missing")
    return libs


def build(destination):
    libs = resolve()
    notices = destination / "notices"
    lib_dir = destination / "lib"
    lib_dir.mkdir()
    packages = set()
    records = []
    for name, source in sorted(libs.items()):
        dynamic = output("readelf", "-d", source)
        soname = re.search(r"\(SONAME\).*?\[([^]]+)\]", dynamic)
        if not soname or soname[1] != name:
            raise RuntimeError(f"Expected SONAME {name} in {source}")
        needed = re.findall(r"\(NEEDED\).*?\[([^]]+)\]", dynamic)
        if not set(needed) <= libs.keys():
            raise RuntimeError(f"Unresolved dependencies for {name}: {set(needed)-libs.keys()}")
        pkg = package_for(name, source)
        packages.add(pkg)
        copy = lib_dir / name
        shutil.copyfile(source, copy)
        copy.chmod(0o755 if name == LOADER else 0o644)
        data = copy.read_bytes()
        records.append({"file": "lib/" + name, "soname": name, "bytes": len(data),
                        "sha256": hashlib.sha256(data).hexdigest(), "installed_from": str(source),
                        "debian_package": pkg, "needed": needed})
    license_index = copy_notices(sorted(packages), notices)
    inventory = {"platform": "Linux x86-64", "roots": list(ROOTS), "loader": LOADER,
                 "library_count": len(records), "library_bytes": sum(r["bytes"] for r in records),
                 "libraries": records, "packages": license_index}
    (destination / "inventory.json").write_text(json.dumps(inventory, indent=2, sort_keys=True) + "\n")
    return inventory


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("new_directory", type=Path, help="new output directory for lib, notices and inventory")
    dest = cli.parse_args().new_directory.absolute()
    if dest.exists() or dest.is_symlink():
        cli.error("choose a new output directory")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent, prefix=".earthmire-runtime-") as temp:
        staging = Path(temp) / "runtime"
        staging.mkdir()
        details = build(staging)
        os.rename(staging, dest)
    print(f"{details['library_count']} ELF files, {details['library_bytes']} bytes; {len(details['packages'])} Debian packages.")


if __name__ == "__main__":
    main()
