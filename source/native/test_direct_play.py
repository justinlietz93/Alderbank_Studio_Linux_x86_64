#!/usr/bin/env python3
"""Play Earthmire by aiming the mouse at the scene and posting real native input.

Both camera distances start empty-handed. All profiles come from player actions
or the unedited earlier homestead save. The replay can observe the clock and
read the SDL surface, never grant an item, edit terrain, teleport or call rules.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from tools.compose_views import read_ppm, write_png


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def actor(world):
    return world["actors"]["settler"]


def pos(world):
    a = actor(world)["player"]
    return a["x"], a["y"]


def items(world, name):
    return actor(world)["bag"].get(name, [])


def write_json(path, obj):
    path.write_text(json.dumps(obj, indent=2) + "\n")


def aim(position, tile, camera, size, height=0):
    """Aim at a visible point on a natural object, independently of replay's tile picker."""
    width, height_px = size
    scale = min(1.0, 1120/width, 720/height_px)
    w = math.floor(width*scale+.5)
    h = math.floor(height_px*scale+.5)
    yaw, tilt, zoom = camera
    c, s = math.cos(yaw), math.sin(yaw)
    dx, dy = tile[0]-position[0], tile[1]-position[1]
    t = max(0.,min(1.,(zoom-1.7)/(11.5-1.7)))
    close = t*t*(3.-2.*t)
    z = zoom*h/720.
    tilt = max(.16,tilt-.24*close)
    stretch = 48.08326112*z
    x = round((w*.5 + (dx*c-dy*s)*stretch)*width/w)
    y = round((h*(.54+.26*close) + (dx*s+dy*c)*stretch*tilt-height*z)*height_px/h)
    require(1<=x<width-1 and 1<=y<height_px-1, f"target {tile} is outside the native view ({x},{y})")
    return x, y


class Session:
    def __init__(self, launcher, output, name, environment, source=None):
        self.launcher = launcher
        self.folder = output/name
        self.slot = self.folder/"profile"
        self.slot.mkdir(parents=True)
        self.environment = environment
        self.record = []
        self.images = []
        self.size = (1600,900)
        if source:
            shutil.copyfile(source,self.slot/"world.json")

    def world(self):
        save = self.slot/"world.json"
        path = save if save.exists() else self.slot/"checkpoint.json"
        return json.loads(path.read_bytes())

    def settings(self):
        _, yaw, tilt, zoom, _ = (self.slot/"settings.ini").read_text().split()
        return tuple(map(float, (yaw,tilt,zoom)))

    def run(self, label, events, image=None):
        stem = f"{len(self.record)+1:02d}-{label}"
        lines = [f"resize {self.size[0]} {self.size[1]}", "wait 4", *events]
        if image:
            lines.extend(["move-pointer 12 12", "wait 3", f"capture {image}.ppm"])
        script = self.folder/(stem+".replay")
        script.write_text("\n".join(lines+["quit"])+"\n")
        run = subprocess.run([str(self.launcher), "--data-dir", str(self.slot), "--replay", str(script)],
                             cwd=self.folder, env=self.environment, text=True, capture_output=True, timeout=75)
        log = run.stdout + run.stderr
        (self.folder/(stem+".log")).write_text(log)
        require(run.returncode==0 and "  quit " in log, stem+" failed:\n"+log[-2200:])
        if image:
            raw = self.folder/(image+".ppm")
            width,height,rgb = read_ppm(raw)
            require((width,height)==self.size, f"SDL resize did not reach {self.size}: got {(width,height)}")
            png = self.folder/(image+".png")
            write_png(png,width,height,rgb)
            self.images.append({"file":png.name,"size":[width,height],"rgb_sha256":sha(rgb),"png_sha256":sha(png.read_bytes())})
            raw.unlink()
        w = self.world()
        self.record.append({"stage":label,"tick":w["turn"],"revision":w["revision"],"position":pos(w),"inputs":lines})
        return w

    def point(self, world, tile, height=0):
        x,y = aim(pos(world),tile,self.settings(),self.size,height)
        return f"{x} {y}"

    def set_view(self, close, intermediate=True):
        # These are actual mouse gestures; the clamps and saved angle are observed.
        sign = 6 if close else -6
        orbit=["drag 280 270 429 270"] if intermediate else []
        self.run("frame-and-checkpoint", orbit+["move-pointer 405 281"]+
                 [f"wheel {sign}"]*8+["wait 4","key f5"], "waking")
        yaw,tilt,zoom=self.settings()
        expected=113.296 if intermediate else 45.
        require(abs(math.degrees(yaw)-expected)<.1, f"unexpected yaw: {math.degrees(yaw)}")
        return yaw,tilt,zoom

    def idle_same(self,label):
        before=(self.slot/"world.json").read_bytes()
        self.run(label,["wait 40"])
        require((self.slot/"world.json").read_bytes()==before,"idle or reopen changed the save")

    def result(self):
        return {"stages":self.record,"captures":self.images,
                "final_world_sha256":sha((self.slot/"world.json").read_bytes())}


def fresh_work(session, close):
    yaw,tilt,zoom=session.set_view(close,intermediate=False)
    w=session.world()
    require(w["turn"]==0 and not any(actor(w)["bag"].values()), "fresh fork must start empty")
    # Plain ground beside the physical bole shares its historic logical cell.
    # A quick use on bare ground must not steal a branch from the standing tree.
    bare=session.point(w,(8.0,13.0))
    missed=session.run("plain-ground-beside-birch",["move-pointer "+bare,"mouse-down 3 "+bare,
                       "mouse-up 3 "+bare,"settle","key f5"])
    require(missed==w,"A click on plain earth beside the bole performed tree work.")
    # Pin and work the same visible berry shrub on both sides of a live resize.
    # The second pick is a quick RMB at its new physical pixel, in the same process.
    small=(1100,720)
    bx,by=aim(pos(w),(10,13),session.settings(),small,4)
    berry=session.point(w,(10,13),4)
    w=session.run("pick-berries-across-resize",["resize 1100 720","wait 4",f"point {bx} {by}",
                  "key e","settle",f"resize {session.size[0]} {session.size[1]}","wait 4",
                  "move-pointer "+berry,"mouse-down 3 "+berry,"mouse-up 3 "+berry,"settle"],"pick-after-resize")
    require(len(items(w,"berry"))==2 and w["patch"]["10,13"]["left"]==1,
            "direct picks before and after resize must each take one berry from the same shrub")
    # Click the actor's rendered torso to use one of those actual berries.
    torso=session.point(w,pos(w),16)
    before=actor(w)["player"]["energy"]
    w=session.run("eat-carried-berry",["point "+torso,"key e","settle"])
    require(len(items(w,"berry"))==1 and actor(w)["player"]["energy"]>before,
            "using the berry on the actor must consume one and restore energy")
    meal={"berries_left":len(items(w,"berry")),"energy_before":before,"energy_after":actor(w)["player"]["energy"]}
    # A ground double-click intentionally stands beyond immediate reach of the birch.
    ground=session.point(w,(9,14))
    w=session.run("step-into-clearing",["double-point "+ground,"settle"])
    require(pos(w)==(9,14),"double-click did not enter the clearing")
    # Seed 18431 has a mature birch rooted off the centre of its logical cell.
    # The projected point is on its bark. The settler walks to the lane beside it.
    birch_bole = (8.25597,12.75308)
    stem=session.point(w,birch_bole,15)
    picked=session.run("approach-and-gather",["point "+stem,"key e","settle"],"gathered")
    require(len(items(picked,"branch"))==1 and picked["patch"]["8,13"]["left"]==6 and pos(picked)==(8,13),
            "visible birch click failed to approach and gather from that tree")
    # Crossing the old adjacent stop spends one stride but takes no more branches.
    lane=session.point(picked,(9,13))
    passed=session.run("leave-tree-without-working",["double-point "+lane,"settle"])
    require(pos(passed)==(9,13) and passed["patch"]["8,13"]==picked["patch"]["8,13"]
            and items(passed,"branch")==items(picked,"branch"), "Crossing the tree's lane consumed stock")
    slab=session.point(passed,(9,12),5)
    chipped=session.run("chip-outcrop",["point "+slab,"key e","settle"])
    require(len(items(chipped,"stone"))==1 and chipped["patch"]["9,12"]["left"]==8,
            "the outcrop did not supply one real stone")
    slab=session.point(chipped,(9,12),5)
    axe=session.run("knap-axe",["point "+slab,"key e","settle"],"knapped")
    require(len(items(axe,"axe"))==1 and not items(axe,"branch") and not items(axe,"stone"),
            "the axe must use the gathered branch and stone")
    stem=session.point(axe,birch_bole,15)
    felled=session.run("fell-birch",["point "+stem,"key tab","key e","settle","key f5"],"felled")
    require(len(items(felled,"log"))==2 and felled["patch"]["8,13"].get("stump") and pos(felled)==(8,13),
            "the new axe should fell the original birch into two logs and a stump")
    session.idle_same("reopen-stump")
    require(session.settings()==(yaw,tilt,zoom),"camera changed on reopen")
    require((session.slot/"checkpoint.json").read_bytes()==(session.slot/"world.json").read_bytes(),
            "manual checkpoint lost earned supplies")
    return {"yaw_degrees":math.degrees(yaw),"tilt":tilt,"zoom":zoom,
            "meal":meal,
            "materials":{"branch":items(picked,"branch"),"stone":items(chipped,"stone"),
                         "axe":items(axe,"axe"),"logs":items(felled,"log")},
            "ticks":[p["tick"] for p in session.record], **session.result()}


def uninterrupted(session, snapshot_run):
    # Re-use exactly the physical gestures that earned each observed snapshot.
    # This time the window and target selection persist for the entire trip.
    events=[]
    for stage in snapshot_run["stages"]:
        if stage["stage"]=="reopen-stump":
            break
        for line in stage["inputs"][2:]:
            if not line.startswith("capture "):
                events.append(line)
        events.append(f'until-turn {stage["tick"]}')
    final=session.run("uninterrupted-work",events,"whole-trip")
    require(sha((session.slot/"world.json").read_bytes())==snapshot_run["final_world_sha256"],
            "continuous play diverged from the verified step-by-step world")
    require(final["patch"]["8,13"].get("stump"),"original tree must be a permanent stump")
    session.idle_same("reopen-whole-trip")
    return session.result()


def orbit_and_route(session):
    yaw,tilt,zoom=session.set_view(False)
    start=pos(session.world())
    angles=[]
    for i,shift in enumerate((-160,250,-150,13)):
        session.run("turn-"+str(i+1),[f"drag 280 270 476 {270+shift}","wait 2","key f5"])
        yaw=math.remainder(yaw+196*.008,math.tau)
        tilt=min(.72,max(.32,tilt+shift*.0016))
        actual_yaw,actual_tilt,_=session.settings()
        require(abs(actual_yaw-yaw)<.0001 and abs(actual_tilt-tilt)<.0001,
                "native drag failed to rotate and tilt through the expected continuous angle")
        angles.append([math.degrees(actual_yaw),actual_tilt])
    destination=(9,17)
    ground=session.point(session.world(),destination)
    w=session.run("interrupt-ground-route",["double-point "+ground,"until-turn 1","focus lost","focus gained",
                                          "wait 130","key f5"])
    require(w["turn"]==1 and pos(w)!=destination and pos(w)!=start,
            "ground route continued while focus was lost or resumed without input")
    shrub=session.point(w,(10,13),4)
    picked=session.run("work-after-focus",["point "+shrub,"key e","settle","key f5"],"reedbank-orbit")
    require(len(items(picked,"berry"))==1 and picked["patch"]["10,13"]["left"]==2,
            "intermediate-angle fresh input failed to approach and gather after regained focus")
    session.idle_same("reopen-orbit")
    return {"angles_and_tilts":angles,"cumulative_drag_degrees":math.degrees(4*196*.008),
            "interrupted_route":{"from":start,"to":destination,"stopped_at":pos(w)},
            "work_position":pos(picked),**session.result()}


def held(session, close, keys):
    yaw,tilt,zoom=session.set_view(close)
    initial=session.world()
    start=pos(initial)
    # Release at a measured world tick, independently of machine render speed.
    steps=5
    end=session.run("walk-with-"+keys,["keys-down "+keys, f"until-turn {steps}", "keys-up "+keys, "settle"])
    dx,dy=pos(end)[0]-start[0],pos(end)[1]-start[1]
    c,s=math.cos(yaw),math.sin(yaw)
    effective_tilt=max(.16,tilt-(.24 if close else 0))
    screen=((dx*c-dy*s), (dx*s+dy*c)*effective_tilt)
    require(end["turn"]==steps and dx<0 and ((dy>0) if keys=="w" else (dy<0)),
            f"wrong camera-relative held displacement for {keys}: {(dx,dy)} at {math.degrees(yaw):.2f}°")
    # Sampling continuous intent with only five cardinal authority steps
    # permits at most half a tile of transverse rounding.
    require(screen[1]<0 and (abs(screen[0]) < .72 if keys=="w" else screen[0]>0),
            "held screen direction disagrees with the keys")
    # While the key remains held, explicitly lose and regain focus, then send
    # an OS repeat. Only real input after release may start walking again.
    session.run("interrupted-hold",["keys-down d",f"until-turn {steps+1}","focus lost","focus gained",
                                     "repeat d","key-up d","wait 120","key f5"])
    stopped=session.world()
    require(stopped["turn"]==steps+1,"focus loss allowed an extra step or stale repeat")
    session.idle_same("idle-after-focus")
    return {"keys":keys,"start":start,"end":pos(end),"steps":steps,"world_delta":[dx,dy],
            "projected_delta":screen, "yaw_degrees":math.degrees(yaw),"zoom":zoom,
            "tick_after_focus":stopped["turn"],**session.result()}


def old_save(session,source):
    original=source.read_bytes()
    w=json.loads(original)
    expected=pos(w)
    require(w["patch"][f"{expected[0]},{expected[1]}"]["kind"]=="cabin", "expected earned roof")
    session.run("old-world-reopened",["wait 35"],"old-roof")
    require((session.slot/"world.json").read_bytes()==original,"old save rewritten while idle")
    session.run("checkpoint-old-world",["key f5"])
    # Rest is an existing world operation; the actor earned the cabin and fire.
    restored=session.run("rest-restore",["key x","settle","key f9","settle"])
    require(restored==w and json.loads((session.slot/"before-restore.json").read_bytes())["turn"]>w["turn"],
            "checkpoint failed to preserve and restore the old world")
    return {"source_sha256":sha(original),"old_tick":w["turn"],"old_position":expected,**session.result()}


def exercise(launcher,folder,driver,source):
    elf=launcher.parent/"bin"/"earthmire"
    expected_elf=sha(elf.read_bytes())
    safe=folder/"system-folders"
    keys=("HOME","XDG_DATA_HOME","XDG_CONFIG_HOME","XDG_STATE_HOME","XDG_CACHE_HOME","XDG_RUNTIME_DIR")
    environment=dict(os.environ,SDL_VIDEODRIVER=driver,SDL_AUDIODRIVER="dummy")
    for key in keys:
        path=safe/key;path.mkdir(parents=True,mode=0o700);environment[key]=str(path)
    def make(name,save=None):
        return Session(launcher,folder,name,environment,save)
    runs={name:fresh_work(make(name),name=="close") for name in ("wide","close")}
    require(runs["wide"]["final_world_sha256"]==runs["close"]["final_world_sha256"],
            "equivalent native work at the two camera distances produced different saves")
    require(runs["close"]["zoom"]/runs["wide"]["zoom"]>=5,"the two framing endpoints are too similar")
    continuous={name:uninterrupted(make(name+"-whole"),r) for name,r in runs.items()}
    orbit=orbit_and_route(make("orbit"))
    movement=[held(make(("close" if close else "wide")+"-"+chord),close,chord)
              for close in (False,True) for chord in ("w","wd")]
    legacy=old_save(make("old-homestead",source),source)
    require(all(not list((safe/k).iterdir()) for k in keys),"game wrote into protected home/XDG")
    require(expected_elf==sha(elf.read_bytes()),"game ELF changed during the run")
    report={"driver":driver,"launcher_sha256":sha(launcher.read_bytes()),"game_sha256":expected_elf,
            "native_window":[1600,900],"work":runs,"uninterrupted":continuous,"orbit":orbit,
            "movement":movement,"legacy":legacy,
            "matched_worlds":True,"protected_directories_empty_after_play":list(keys),
            "native_launches":sum(len(x["stages"]) for x in [*runs.values(),*continuous.values(),orbit,*movement,legacy])}
    write_json(folder/"direct-play.json",report)
    print(json.dumps({k:report[k] for k in ("driver","game_sha256","native_launches","matched_worlds")},indent=2))


if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("launcher",type=Path)
    cli.add_argument("--video",choices=("dummy","offscreen"),default="dummy")
    cli.add_argument("--evidence",type=Path,help="new folder for event transcripts, saves and screenshots")
    cli.add_argument("--old-save",type=Path,help="earned pre-visitor homestead world")
    a=cli.parse_args()
    launcher=a.launcher.resolve(strict=True)
    source=(a.old_save or launcher.parent/"evidence/earned-world.json").resolve(strict=True)
    if a.evidence:
        a.evidence.mkdir(parents=True,exist_ok=False)
        exercise(launcher,a.evidence.resolve(),a.video,source)
    else:
        with tempfile.TemporaryDirectory(prefix="earthmire-native-play-") as scratch:
            exercise(launcher,Path(scratch),a.video,source)
