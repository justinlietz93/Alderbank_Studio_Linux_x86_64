"""Capture an earned dwelling, mature birch, and settler together through SDL.

This developer witness uses the same launcher as the player. It walks from
an unedited legacy save, reopens that earned position for each camera angle,
checks readback against a separately painted ownership surface, and preserves
every event log, replay and unmodified full-window PNG.
"""
import argparse
import hashlib
import json
import math
import os
import shutil
import subprocess
from pathlib import Path
from compose_views import read_ppm, write_png


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def safe_environment(folder, driver):
    env = dict(os.environ, SDL_VIDEODRIVER=driver, SDL_AUDIODRIVER="dummy")
    for key in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME", "XDG_RUNTIME_DIR"):
        location=folder/key
        location.mkdir(mode=0o700,parents=True)
        env[key]=str(location)
    return env


def window(launcher, slot, folder, key, lines, env):
    script=folder/(key+".replay")
    script.write_text("\n".join(lines+["quit"])+"\n")
    run=subprocess.run([launcher,"--data-dir",slot,"--replay",script],env=env,cwd=folder,
                       capture_output=True,text=True,timeout=45)
    log=run.stdout+run.stderr
    (folder/(key+".log")).write_text(log)
    if run.returncode or "  quit " not in log:raise RuntimeError(log)


def angle_events(yaw, tilt):
    # Native right-drag sensitivity is in radians per display pixel.
    yaw_delta=math.remainder(math.radians(yaw-45),math.tau)
    dx=round(yaw_delta/.008)
    dy=round((tilt-.50)/.0016)
    return [f"drag 720 425 {720+dx} {425+dy}"] if dx or dy else []


def camera(zoom, yaw, tilt):
    wheel = (["wheel -6"]*3 if zoom=="far" else ["wheel 6"]*5 if zoom=="near" else
             ["wheel "+str(zoom)] if zoom else [])
    return ["resize 1600 900","wait 4",*angle_events(yaw,tilt),*wheel,
            "move-pointer -1 -1","wait 4","capture scene.ppm"]


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("launcher",type=Path)
    cli.add_argument("measurer",type=Path)
    cli.add_argument("output",type=Path,help="new folder inside the developer workspace")
    cli.add_argument("--video",default="offscreen",choices=("offscreen","dummy"))
    cli.add_argument("--bearing",type=float,default=-51.)
    cli.add_argument("--tilt",type=float,default=.62)
    cli.add_argument("--actor-x",type=int,default=7)
    cli.add_argument("--actor-y",type=int,default=15)
    cli.add_argument("--extra",action="store_true",help="include additional camera scouting angles")
    args=cli.parse_args()
    source=args.launcher.resolve(strict=True)
    game=source.parent/"bin"/"earthmire"
    game_hash=digest(game)
    saved=source.parent/"evidence"/"fish-on-stones.json"
    measurer=args.measurer.resolve(strict=True)
    out=args.output.resolve()
    out.mkdir(parents=True,exist_ok=False)
    env=safe_environment(out/"system-folders",args.video)
    viewport=(1600,900)
    walk=out/"approach"
    slot=walk/"profile"
    slot.mkdir(parents=True)
    origin_sha=digest(saved)
    shutil.copy2(saved,slot/"world.json")
    window(source,slot,walk,"walk-from-the-old-hearth",
           ["double-tile "+str(args.actor_x)+" "+str(args.actor_y),"settle","key f5"],env)
    earned=slot/"world.json"
    world=json.loads(earned.read_bytes())
    p=world["actors"]["settler"]["player"]
    if (p["x"],p["y"])!=(args.actor_x,args.actor_y):raise RuntimeError("Failed to reach the comparison site")
    earned_sha=digest(earned)
    shutil.copy2(earned,out/"settlement-scale-world.json")
    subjects={"settler":[p["x"],p["y"]],"birch":[6,16],"cabin":[8,13]}
    frames=[]
    bearing=args.bearing
    pitch=args.tilt
    scenes=[("far","far",bearing,pitch),("near","near",bearing,pitch),
            ("yard",1,bearing,pitch),("reverse","far",bearing+180,pitch),
            ("oblique","far",113.,pitch)]
    if args.extra:
        for y in [-58,-44,-32,-20,-8,7,18,31,50,80,140,190,215]:
            for tag,z in [("far","far"),("near","near")]:
                scenes.append((f"az{y:+04}-{tag}",z,y,.50))
    for key,zoom,yaw,tilt in scenes:
        run=out/key
        profile=run/"profile";profile.mkdir(parents=True)
        shutil.copy2(earned,profile/"world.json")
        window(source,profile,run,key,camera(zoom,yaw,tilt),env)
        ppm=run/"scene.ppm";png=run/(key+".png")
        width,height,rgb=read_ppm(ppm)
        if (width,height)!=viewport:raise RuntimeError("Native window size changed unexpectedly")
        write_png(png,width,height,rgb)
        if digest(profile/"world.json")!=earned_sha:raise RuntimeError("Camera advanced authoritative state")
        result=subprocess.run([measurer,profile/"world.json",profile/"settings.ini",ppm,"6","16","8","13"],
                              check=True,text=True,capture_output=True)
        fields=(profile/"settings.ini").read_text().split()
        scan=json.loads(result.stdout)
        if key in {"far","near","yard"}:
            for subject in ("settler","birch","cabin"):
                measured=scan[subject]
                if measured["matching_window_pixels"]<100 or measured["matching_window_pixels"]<.96*measured["painted_pixels"]:
                    raise RuntimeError(f"{key} did not reproduce the visible {subject}")
        frames.append({"name":key,"png":f"{key}/{png.name}","png_sha256":digest(png),
                       "rgb_sha256":hashlib.sha256(rgb).hexdigest(),"replay_sha256":digest(run/(key+".replay")),
                       "yaw_degrees":math.degrees(float(fields[1])),"tilt_control":float(fields[2]),
                       "zoom":float(fields[3]),**scan})
        ppm.unlink()
    if digest(saved)!=origin_sha or digest(game)!=game_hash:raise RuntimeError("Compared bytes changed during capture")
    if any(p for folder in (out/"system-folders").iterdir() for p in folder.iterdir()):
        raise RuntimeError("Observed a HOME/XDG write")
    report={"launcher_sha256":digest(source),"game_sha256":game_hash,"driver":args.video,
            "source_save":"evidence/fish-on-stones.json","source_save_sha256":origin_sha,
            "source_turn":json.loads(saved.read_bytes())["turn"],"capture_world_sha256":earned_sha,
            "capture_world_turn":world["turn"],"capture_world_revision":world["revision"],"subjects":subjects,
            "camera_only_reopens_unchanged":True,"protected_directories_empty":True,
            "method":"SDL software renderer readback compared in uncompressed RGB against a separate deterministic scene render. Bounds count visible pixels with both matching RGB and object ownership, and are inclusive. HUD overlays can obscure scene pixels.",
            "frames":frames}
    (out/"scale-frames.json").write_text(json.dumps(report,indent=2)+"\n")
    print("Captured",len(frames),"native views of",earned_sha,"at world tick",world["turn"])


if __name__=="__main__":
    main()
