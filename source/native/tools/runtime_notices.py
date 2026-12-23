"""Collect the installed Debian notices for Earthmire's Linux runtime."""
import json
import os
import re
import shutil
import subprocess
from functools import lru_cache
from pathlib import Path

DOC = Path("/usr/share/doc")
COMMON = Path("/usr/share/common-licenses")
# Some minimal Debian root filesystems retain DSOs and their required
# copyright documents but omit /var/lib/dpkg. These are the binary package
# names for the SONAMEs in the native game's dependency closure.
FALLBACK = {
    "ld-linux-x86-64.so.2": "libc6",
    "libSDL2-2.0.so.0": "libsdl2-2.0-0",
    "libjson-c.so.5": "libjson-c5",
    "libstdc++.so.6": "libstdc++6",
    "libgcc_s.so.1": "libgcc-s1",
    "libm.so.6": "libc6",
    "libc.so.6": "libc6",
    "libasound.so.2": ("libasound2t64", "libasound2"),
    "libpulse.so.0": "libpulse0",
    "libsamplerate.so.0": "libsamplerate0",
    "libX11.so.6": "libx11-6",
    "libXext.so.6": "libxext6",
    "libXcursor.so.1": "libxcursor1",
    "libXi.so.6": "libxi6",
    "libXfixes.so.3": "libxfixes3",
    "libXrandr.so.2": "libxrandr2",
    "libXss.so.1": "libxss1",
    "libdrm.so.2": "libdrm2",
    "libgbm.so.1": "libgbm1",
    "libwayland-egl.so.1": "libwayland-egl1",
    "libwayland-client.so.0": "libwayland-client0",
    "libwayland-cursor.so.0": "libwayland-cursor0",
    "libxkbcommon.so.0": "libxkbcommon0",
    "libdecor-0.so.0": "libdecor-0-0",
    "libdbus-1.so.3": "libdbus-1-3",
    "libxcb.so.1": "libxcb1",
    "libXrender.so.1": "libxrender1",
    "libexpat.so.1": "libexpat1",
    "libffi.so.8": "libffi8",
    "libsndfile.so.1": "libsndfile1",
    "libX11-xcb.so.1": "libx11-xcb1",
    "libsystemd.so.0": "libsystemd0",
    "libasyncns.so.0": "libasyncns0",
    "libXau.so.6": "libxau6",
    "libXdmcp.so.6": "libxdmcp6",
    "libFLAC.so.14": "libflac14",
    "libvorbis.so.0": "libvorbis0a",
    "libvorbisenc.so.2": "libvorbisenc2",
    "libopus.so.0": "libopus0",
    "libogg.so.0": "libogg0",
    "libmpg123.so.0": ("libmpg123-0t64", "libmpg123-0"),
    "libmp3lame.so.0": "libmp3lame0",
    "libcap.so.2": "libcap2",
}

# ELF metadata can describe a source package (e.g. gcc-14 for libstdc++6).
# Keep that evidence distinct from dpkg's installed binary package version.
_sources = {}


def command(*args):
    if not shutil.which(args[0]):
        return ""
    run = subprocess.run(args, capture_output=True, text=True, errors="replace",
                         env={**os.environ, "LC_ALL": "C"})
    return run.stdout.strip() if run.returncode == 0 else ""


def owned(path):
    if not Path("/var/lib/dpkg/status").is_file():
        return None
    # Historical dpkg file lists may predate merged /usr.
    forms = [str(path)]
    if forms[0].startswith("/usr/lib"):
        forms.append(forms[0][4:])
    for form in forms:
        for line in command("dpkg-query", "-S", form).splitlines():
            owner, sep, located = line.partition(": ")
            if sep and located == form:
                name = owner.partition(":")[0]
                if re.fullmatch(r"[a-z0-9][a-z0-9.+-]+", name):
                    return name
    return None


@lru_cache(maxsize=None)
def elf_source(path):
    for line in command("readelf", "-n", str(path)).splitlines():
        marker = "Packaging Metadata: "
        if marker not in line:
            continue
        record = json.loads(line.split(marker, 1)[1])
        if record.get("type") == "deb" and record.get("name") and record.get("version"):
            return record["name"], record["version"]
    return None


def package_for(soname, realpath):
    """Return the local Debian binary package whose notice should be shipped."""
    path = Path(realpath).resolve(strict=True)
    package = owned(path)
    if package is None:
        candidates = FALLBACK.get(soname, ())
        if re.fullmatch(r"libpulsecommon-\d+(?:\.\d+)*\.so", soname):
            candidates = ("libpulse0",)
        if isinstance(candidates, str):
            candidates = (candidates,)
        matches = [name for name in candidates if (DOC / name / "copyright").is_file()]
        if len(matches) != 1:
            raise RuntimeError(f"Cannot identify one installed package notice for {soname}: {matches}")
        package = matches[0]
    if not (DOC / package / "copyright").is_file():
        raise RuntimeError(f"Missing installed copyright for {package} ({soname})")
    source = elf_source(path)
    if source:
        _sources.setdefault(package, set()).add(source)
    return package


def installed_version(package):
    if not Path("/var/lib/dpkg/status").is_file():
        return None
    row = command("dpkg-query", "-W", "-f=${db:Status-Status}\t${Version}", package)
    status, sep, version = row.partition("\t")
    return version if sep and status == "installed" and version else None


def references(data):
    matches = re.findall(r"common-licenses/(\{[^}]+\}|[A-Za-z0-9][A-Za-z0-9.+-]*)", data)
    return sorted({name.strip().rstrip(".") for match in matches
                   for name in match.strip("{}").split(",")})


def copy_notices(packages, notices_dir):
    """Copy complete documents and referenced common licenses; return inventory."""
    out = Path(notices_dir)
    result = {}
    for package in sorted(set(packages)):
        if not re.fullmatch(r"[a-z0-9][a-z0-9.+-]+", package):
            raise ValueError(f"Invalid Debian package name {package!r}")
        relative = Path("packages") / package / "copyright"
        dest = out / relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(DOC / package / "copyright", dest)
        licenses = references(dest.read_text(encoding="utf-8", errors="replace"))
        aliases = {}
        for name in licenses:
            source = COMMON / name
            if not source.is_file() and name in {"GPL-3.0", "GPL-2.0"}:
                # Some installed notices spell out the minor version; Debian's
                # common-licenses filenames for these exact texts omit it.
                source = COMMON / name[:-2]
                aliases[name] = source.name
            if not source.is_file():
                raise RuntimeError(f"{package} references an unavailable common license: {name}")
            target = out / "common-licenses" / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
        result[package] = {
            "copyright": str(relative),
            "version": installed_version(package),
            "common_licenses": licenses,
            "common_license_aliases": aliases,
            "elf_source_packages": [{"name": name, "version": version}
                                    for name, version in sorted(_sources.get(package, set()))],
        }
    return result
