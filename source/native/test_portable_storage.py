#!/usr/bin/env python3
"""Check a copied Linux package under SDL dummy and offscreen with isolated HOME/XDG roots."""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import pty
import select
import shutil
import signal
import stat
import struct
import subprocess
import tempfile
import time

USER_DIRS = ("HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR")
# Original v2 export of baseline-world.js, seed 175, after gather/stone/axe/south.
LEGACY = {
    "version":2,"seed":175,"revision":4,"turn":5,
    "patch":{"9,13":{"kind":"grass"},"8,13":{"kind":"tree","left":6,"readyAt":None},
             "9,12":{"kind":"boulder","left":8,"readyAt":None},"10,13":{"kind":"bush"},
             "9,14":{"kind":"grass","traffic":1}},
    "actors":{"settler":{"player":{"x":9,"y":14,"energy":95,"stride":1},
             "bag":{"branch":[],"stone":[],"axe":[12]},"marks":{"axe":True},
             "log":["You wake beside the alder river. The east bank is unknown.","Gathered branch · q10.",
                    "Gathered stone · q13.","Made Stone axe · q12."]}},
}


def check(ok, message):
    if not ok:
        raise RuntimeError(message)


def world(path):
    return json.loads(path.read_bytes())


def snapshot(root, exclude=()):
    """Ignore access times because reading and executing files can update them."""
    rows = {}
    for p in [root, *root.rglob("*")]:
        relative = p.relative_to(root)
        if relative.parts and relative.parts[0] in exclude:
            continue
        st = p.lstat()
        kind = stat.S_IFMT(st.st_mode)
        value = (os.readlink(p) if p.is_symlink() else
                 hashlib.sha256(p.read_bytes()).hexdigest() if p.is_file() else "")
        rows[str(relative)] = (kind, stat.S_IMODE(st.st_mode), st.st_mtime_ns, value)
    return rows


class Changes:
    """Linux inotify catches transient writes and create/delete pairs between snapshots."""
    mask = 0x0002|0x0004|0x0008|0x0040|0x0080|0x0100|0x0200|0x0400|0x0800
    def __init__(self, roots):
        libc = ctypes.CDLL(None,use_errno=True)
        self.fd = libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
        check(self.fd >= 0, "could not open inotify")
        self.roots = {}
        for root in roots:
            for p in [root, *(d for d in root.rglob("*") if d.is_dir())]:
                wd = libc.inotify_add_watch(self.fd,os.fsencode(p),self.mask)
                check(wd >= 0, "inotify could not watch "+str(p))
                self.roots[wd] = p

    def read(self):
        rows = []
        while True:
            try: data = os.read(self.fd,65536)
            except BlockingIOError: break
            offset = 0
            while offset < len(data):
                wd,bits,_,n = struct.unpack_from("iIII",data,offset)
                offset += 16
                name = data[offset:offset+n].split(b"\0",1)[0]
                offset += n
                rows.append(str(self.roots.get(wd,"queue-overflow"))+"/"+os.fsdecode(name)+" "+hex(bits))
        return rows

    def close(self):
        os.close(self.fd)


def plain_start(launcher, env, cwd):
    """Observe a genuine zero-argument start on a tty, then ask SDL to quit with SIGTERM."""
    master,slave=pty.openpty()
    try:
        process=subprocess.Popen([str(launcher)],cwd=cwd,env=env,stdout=slave,stderr=slave)
    finally:
        os.close(slave)
    data=b""
    try:
        end=time.monotonic()+12
        while b"SDL video driver " not in data and time.monotonic()<end:
            if not select.select([master],[],[],.1)[0]:continue
            try: data+=os.read(master,8192)
            except OSError:break
        check(b"SDL video driver "+env["SDL_VIDEODRIVER"].encode() in data,
              "plain launch never presented the SDL driver: "+data.decode(errors="replace"))
        # SDL's default Unix SIGTERM handler queues SDL_QUIT for the production loop.
        process.send_signal(signal.SIGTERM)
        check(process.wait(timeout=8)==0,"zero-argument process did not exit normally")
        return data.decode(errors="replace").strip()
    finally:
        if process.poll() is None:
            process.kill();process.wait()
        os.close(master)


def verify(package, scratch, driver):
    case=scratch/driver
    case.mkdir()
    install=case/"Portable homestead"
    shutil.copytree(package,install,symlinks=True,ignore=shutil.ignore_patterns("saves","__pycache__"))
    launcher=install/"Earthmire"
    game_assets=snapshot(install,exclude=("saves",))
    cwd=case/"empty working directory";cwd.mkdir()
    roots={key:case/(key+" sandbox") for key in USER_DIRS}
    for directory in roots.values():
        directory.mkdir(mode=0o700)
        (directory/"untouched.txt").write_bytes(b"Existing user files.\n")
    protected=list(roots.values())+[cwd]
    before={p:snapshot(p) for p in protected}
    # No test-supplied driver cache suppression. The program must enforce its own portability.
    env={k:v for k,v in os.environ.items() if not k.startswith(("SDL_","MESA_","__GL_","XDG_","GALLIUM_","LIBGL_"))}
    env.update({k:str(v) for k,v in roots.items()})
    env.update(SDL_VIDEODRIVER=driver,SDL_AUDIODRIVER="dummy")
    watcher=Changes(protected)
    scenarios=[]
    def untouched(stage):
        events=watcher.read()
        diffs=[str(p) for p in protected if snapshot(p)!=before[p]]
        check(not events and not diffs, stage+" changed protected paths: "+str(diffs+events[:12]))
    def run(stage, lines, *flags, success=True):
        replay=case/(stage+".replay")
        replay.write_text("\n".join([*lines,"quit"])+"\n")
        result=subprocess.run([str(launcher),*map(str,flags),"--replay",str(replay)],
                              cwd=cwd,env=env,capture_output=True,text=True,timeout=20)
        stdout=result.stdout+result.stderr
        (case/(stage+".log")).write_text(stdout)
        check((result.returncode==0)==success,stage+" unexpected exit "+str(result.returncode)+": "+stdout)
        if success:
            check("SDL video driver "+driver in stdout and "quit" in stdout,stage+" missed native launch/quit")
        untouched(stage)
        scenarios.append(stage)
        return stdout

    try:
        (case/"plain.log").write_text(plain_start(launcher,env,cwd))
        untouched("plain-start")
        saves=install/"saves"
        check((saves/".in-use").is_file(),"zero-argument launcher did not use the sibling saves directory")
        scenarios.append("plain-start")
        run("first-action",["double-tile 9 14","settle","drag 280 260 341 283","wheel -1",
                            "key f5"])
        current=saves/"world.json";manual=saves/"checkpoint.json";view=saves/"settings.ini"
        first=world(current)
        check((first["actors"]["settler"]["player"]["x"],first["actors"]["settler"]["player"]["y"])==(9,14) and first["turn"]==1, "fresh character did not walk to the selected ground")
        check(world(manual)==first and view.read_text().split()[0] in {"view1","view2"}, "checkpoint or camera outside save slot")
        chosen_view=view.read_bytes()
        run("resume",["double-tile 10 14","settle"])
        progressed=world(current)
        check(progressed["actors"]["settler"]["player"]["x"]==10 and progressed["revision"]==first["revision"]+1,
              "default resume missed the first character")
        check(view.read_bytes()==chosen_view,"saved camera preferences changed at resume")
        run("checkpoint-restore",["key f9","settle"])
        check(world(current)==first and world(saves/"before-restore.json")==progressed, "restore backup did not stay in slot")

        # Carry the entire installation to another path, resume its existing slot
        # from the same unrelated working directory, and keep the pre-move settings.
        relocate=case/"Moved homestead"
        install.rename(relocate)
        install=relocate;launcher=install/"Earthmire";saves=install/"saves"
        current=saves/"world.json";manual=saves/"checkpoint.json";view=saves/"settings.ini"
        run("relocated-resume",["key f5"])
        check(world(manual)==first and current.read_bytes()==manual.read_bytes() and view.read_bytes()==chosen_view,
              "the moved installation lost its world, checkpoint or camera")

        # An intentional override is independent even when the default slot exists.
        original=snapshot(saves)
        alternate=case/"chosen slot"
        run("explicit-slot",["double-tile 9 14","settle","key f5"],
            "--data-dir",alternate)
        check(world(alternate/"world.json")==first and world(alternate/"checkpoint.json")==first,
              "explicit slot did not receive a complete independent save")
        check(snapshot(saves)==original,"explicit --data-dir modified the default slot")

        # A previous v2 world can be copied into the default slot, resumed and checkpointed.
        legacy=json.dumps(LEGACY,ensure_ascii=False).encode()
        current.write_bytes(legacy)
        run("legacy-resume",["double-tile 9 13","settle","key f5"])
        resumed=world(current);a=resumed["actors"]["settler"]
        check(resumed["seed"]==175 and resumed["turn"]==6 and resumed["revision"]==5 and
              a["bag"]["axe"]==[12] and (a["player"]["x"],a["player"]["y"])==(9,13),
              "pre-native v2 settlement did not resume through the launcher")
        check(world(manual)==resumed and not list(saves.glob("world-unreadable-*.json")),
              "legacy world was quarantined or lost during native save")

        damaged=b'{"version":2,"turn":'
        current.write_bytes(damaged)
        run("recover-damaged-autosave",["wait 4"])
        quarantined=list(saves.glob("world-unreadable-*.json"))
        check(len(quarantined)==1 and quarantined[0].read_bytes()==damaged and world(current)==resumed,
              "corrupt autosave was lost or the manual checkpoint was not recovered")
        hold=case/"hold.replay"
        ready=case/"holder.ppm"
        hold.write_text("capture "+str(ready)+"\nwait 1000\nquit\n")
        with (case/"holder.log").open("wb") as logfile:
            holder=subprocess.Popen([str(launcher),"--replay",str(hold)],cwd=cwd,env=env,stdout=logfile,stderr=logfile)
            try:
                deadline=time.monotonic()+12
                while not ready.exists() and holder.poll() is None and time.monotonic()<deadline:
                    time.sleep(.03)
                check(ready.exists() and holder.poll() is None,"first window did not open the profile")
                reply=run("block-second-writer",[],success=False)
                check("already in use" in reply and world(current)==resumed,"second writer entered the same profile")
            finally:
                if holder.poll() is None:holder.terminate()
                holder.wait(timeout=8)
        run("reopen-after-lock",["wait 2"])
        require_recovered=world(current)==resumed and world(manual)==resumed
        check(require_recovered,"reopening after single-writer exclusion changed the save")

        # Invalid path is portable even when testing as root; permissions test also applies to normal users.
        held=case/"before-invalid-slot"
        saves.rename(held)
        saves.write_bytes(b"existing file in the way")
        failed=run("invalid-slot",[],success=False)
        check("saves" in failed and saves.read_bytes()==b"existing file in the way", "invalid save path was clobbered or unexplained")
        run("explicit-while-default-invalid",["double-tile 10 14","settle"],"--data-dir",alternate)
        check(saves.read_bytes()==b"existing file in the way","explicit slot touched invalid default path")
        saves.unlink()
        if os.geteuid()!=0:
            mode=install.stat().st_mode&0o7777
            install.chmod(0o555)
            try:
                failed=run("unwritable-install",[],success=False)
                check("saves" in failed and not saves.exists(),"read-only installation silently redirected or created its default slot")
            finally:install.chmod(mode)
        else:
            scenarios.append("unwritable-install skipped for uid 0; invalid-slot denial exercised")
        held.rename(saves)
        if os.geteuid()!=0:
            mode=saves.stat().st_mode&0o7777
            saves.chmod(0o555)
            try:
                locked=snapshot(saves)
                failed=run("unwritable-existing-slot",[],success=False)
                check("saves" in failed and snapshot(saves)==locked,
                      "existing slot changed when its directory was read-only")
            finally:saves.chmod(mode)
        # Creating the saves/ subdirectory changes only the install root's mtime.
        assets_after=snapshot(install,exclude=("saves",))
        game_assets.pop(".");assets_after.pop(".")
        check(game_assets==assets_after,"a packaged file outside saves changed")
        untouched("final")
    finally:
        watcher.close()
    return {"driver":driver,"passed":scenarios,"protected":list(USER_DIRS)+["launch working directory"],
            "protected_events":0,"retained_user_changes":0,"default_slot":"<extracted package>/saves",
            "launcher_sha256":hashlib.sha256(launcher.read_bytes()).hexdigest(),
            "game_sha256":hashlib.sha256((install/"bin/earthmire").read_bytes()).hexdigest()}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package",type=Path,help="extracted Earthmire directory")
    parser.add_argument("--evidence",type=Path,help="new directory to retain private test installations, transcripts and report")
    args=parser.parse_args()
    package=args.package.resolve(strict=True)
    check((package/"Earthmire").is_file(),"pass the package directory containing Earthmire")
    def both(scratch):
        check(not scratch.is_relative_to(package),"QA output must be outside the package being copied")
        result=[verify(package,scratch,driver) for driver in ("dummy","offscreen")]
        report=json.dumps(result,indent=2)+"\n"
        (scratch/"portable-storage.json").write_text(report)
        print(report,end="")
    if args.evidence:
        scratch=args.evidence.resolve();scratch.mkdir(parents=True,exist_ok=False);both(scratch)
    else:
        with tempfile.TemporaryDirectory(prefix="earthmire-portable-") as directory:both(Path(directory))


if __name__=="__main__":main()
