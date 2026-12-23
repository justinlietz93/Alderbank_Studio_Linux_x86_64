#!/usr/bin/env python3
"""Verify an extracted Linux package. Print the JSON receipt on success.

    python3 source/native/tools/verify-runtime.py /path/to/Earthmire

Requires Python 3.9+, Linux procfs and GNU readelf. All gameplay files and
profiles used by the probe live in a temporary directory.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def verify_inventory(root, inventory):
    entries = inventory["libraries"]
    expected = {entry["file"] for entry in entries}
    require(len(expected) == len(entries) == inventory["library_count"], "Inconsistent library count")
    actual = {}
    for path in (root / "lib").iterdir():
        require(path.is_file() and not path.is_symlink(), f"Expected regular library file: {path.name}")
        actual[path.relative_to(root).as_posix()] = path
    require(set(actual) == expected, f"Runtime inventory differs from lib/: {sorted(set(actual) ^ expected)}")
    require(sum(p.stat().st_size for p in actual.values()) == inventory["library_bytes"], "Total runtime size differs")
    readelf = shutil.which("readelf")
    require(readelf, "GNU readelf is required for this developer check")
    hashes = {}
    for record in sorted(entries, key=lambda entry: entry["file"]):
        name = record["file"]
        path = actual[name]
        h = digest(path)
        require(h == record["sha256"] and path.stat().st_size == record["bytes"], f"File content differs: {name}")
        data = subprocess.check_output([readelf, "-Wd", path], text=True, env={"LC_ALL": "C"})
        sonames = re.findall(r"\(SONAME\).*?\[([^\]]+)\]", data)
        needed = re.findall(r"\(NEEDED\).*?\[([^\]]+)\]", data)
        require(sonames == [record["soname"]] and needed == record["needed"], f"ELF metadata differs: {name}")
        require(all("lib/" + item in expected for item in needed), f"Unbundled dependency in {name}")
        hashes[name] = h
    return hashes


def listed_files(root, loader, game, env):
    result = subprocess.check_output(
        [loader, "--library-path", "$ORIGIN/../lib", "--list", game], cwd=root, env=env, text=True
    )
    files = set()
    for line in result.splitlines():
        if line.lstrip().startswith("linux-vdso.so.1 "):
            continue
        match = re.fullmatch(r"\s*.+? => (.+?) \(0x[0-9a-fA-F]+\)\s*", line)
        require(match, f"Unresolved loader entry: {line.strip()}")
        path = Path(os.path.normpath(root / match.group(1)))
        require(path.parent == root / "lib", f"Loader listed a non-private library: {path.name}")
        files.add("lib/" + path.name)
    return files


def mapped_files(pid, root, loader, game):
    proc = Path("/proc") / str(pid)
    require(os.readlink(proc / "exe") == str(loader), "The running executable is not the staged loader")
    files = set()
    for line in (proc / "maps").read_text().splitlines():
        fields = line.split(None, 5)
        if len(fields) != 6 or not fields[5].startswith("/"):
            continue
        path = Path(fields[5])
        if path == game or path.parent == root / "lib":
            files.add(path.relative_to(root).as_posix())
        elif "x" in fields[1] or ".so" in path.name:
            raise ValueError(f"The running game mapped an external executable or library: {path.name}")
    require("bin/earthmire" in files, "The running process did not map the staged game")
    return files - {"bin/earthmire"}


def observe(package, inventory):
    with tempfile.TemporaryDirectory(prefix="earthmire-runtime-") as folder:
        work = Path(folder)
        root = work / "relocated game: Alderbank"
        root.mkdir()
        shutil.copy2(package / "Earthmire", root)
        for name in ("assets", "bin", "lib"):
            shutil.copytree(package / name, root / name)
        hashes = verify_inventory(root, inventory)
        loader = root / "lib" / inventory["loader"]
        require("lib/" + inventory["loader"] in hashes, "Loader missing from inventory")
        game = root / "bin" / "earthmire"
        launcher = root / "Earthmire"
        env = {"HOME": str(work), "XDG_RUNTIME_DIR": str(work), "LC_ALL": "C",
               "SDL_VIDEODRIVER": "dummy", "SDL_AUDIODRIVER": "dummy"}
        listed = listed_files(root, loader, game, env)
        require(listed == set(hashes), f"Loader file set differs: {sorted(listed ^ set(hashes))}")

        replay = work / "launch.replay"
        replay.write_text("wait 2\ncapture rendered.ppm\nwait 1000\nquit\n")
        frame = work / "rendered.ppm"
        process = subprocess.Popen([launcher, "--data-dir", work / "profile", "--replay", replay],
                                   cwd=work, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        try:
            deadline = time.monotonic() + 20
            while not frame.exists() and process.poll() is None and time.monotonic() < deadline:
                time.sleep(.015)
            if process.poll() is not None:
                raise ValueError("Launcher exited before the frame: " + process.communicate()[0].strip())
            require(frame.exists(), "Timed out waiting for the running game to render")
            mapped = mapped_files(process.pid, root, loader, game)
            require(mapped == set(hashes), f"Mapped runtime differs: {sorted(mapped ^ set(hashes))}")
            output, _ = process.communicate(timeout=15)
            require(process.returncode == 0 and "SDL video driver dummy" in output, "Native replay failed: " + output)
        finally:
            if process.poll() is None:
                process.kill()
                process.communicate()
        require(frame.stat().st_size > 0, "Native capture was empty")
        hash_lines = "".join(f"{value}  {name}\n" for name, value in sorted(hashes.items()))
        return {
            "platform": inventory["platform"], "status": "passed", "video_driver": "dummy",
            "launcher_sha256": digest(launcher), "game_sha256": digest(game),
            "inventory_sha256": digest(package / "runtime-inventory.json"),
            "runtime_digest_format": "SHA-256 of sorted UTF-8 sha256sum lines, each ending in LF",
            "runtime_sha256": hashlib.sha256(hash_lines.encode("utf-8")).hexdigest(),
            "library_count": len(hashes), "library_bytes": inventory["library_bytes"],
            "soname_and_ordered_needed_checked": True, "library_sha256": hashes,
            "private_loader": loader.relative_to(root).as_posix(),
            "loader_list": sorted(listed), "running_process_maps": sorted(mapped),
            "mapped_game": "bin/earthmire", "external_mapped_elf_count": 0,
            "native_frame_ppm_sha256": digest(frame), "exit_code": process.returncode,
        }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path, help="extracted directory containing Earthmire and lib/")
    args = parser.parse_args()
    root = args.package.resolve(strict=True)
    inventory = json.loads((root / "runtime-inventory.json").read_bytes())
    print(json.dumps(observe(root, inventory), indent=2))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError, KeyError) as error:
        sys.exit(f"Runtime verification failed: {error}")
