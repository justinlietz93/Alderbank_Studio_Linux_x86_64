#!/usr/bin/env python3
"""Use the native game to walk around, enter and work beside a full-size cabin.

This replay starts from an untouched Alderbank save earned in the predecessor.
World position, held supplies and structure stock are checked after input.
No replay command can alter the world except through the window's player controls.
"""
import argparse
import json
import math
import os
from pathlib import Path

from test_direct_play import Session, items, pos, require, sha, write_json


HOME = (8, 13)
DOORSTEP = (8, 14)
FIRE = (9, 13)
LEGACY_TURN = 51
PROTECTED = ("HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR")


def check_objects(expected, actual):
    for xy in (HOME, FIRE, (8, 12)):
        key = f"{xy[0]},{xy[1]}"
        old = expected["patch"][key]
        new = actual["patch"][key]
        require(new == old, "An existing object changed during navigation at "+key)


def visit(launcher, output, name, env, fixture, close):
    run = Session(launcher, output, name, env, fixture)
    original = fixture.read_bytes()
    old = json.loads(original)
    require(old["turn"]==LEGACY_TURN and pos(old)==HOME, "Expected the original occupied cabin save.")
    require(items(old,"axe") and old["patch"]["8,13"]["stores"]["log"], "The earned home must have supplies.")
    yaw,tilt,zoom=run.set_view(close)
    require((run.slot/"world.json").read_bytes()==original, "Opening the old homestead rewrote it.")
    # At 113 degrees a fresh tap of D crosses north, and A crosses south.
    # A blocked step must spend neither a world tick nor energy.
    north=run.run("walk-into-back-wall",["key d","settle","key f5"],"back-wall")
    require(north==old,"The back wall allowed a step out of the house.")
    south=run.run("walk-out-through-front-opening",["key a","settle"],"outside")
    require(pos(south)==DOORSTEP and south["turn"]==LEGACY_TURN+1,
            "The same settler must be able to leave through the south doorway.")
    # Walk around to the eastern side by ground before aiming at the exposed wall.
    corner=run.point(south,(9,14))
    around=run.run("round-the-outside-corner",["double-point "+corner,"settle"])
    require(pos(around)==(9,14),"The corner squeezed off the neighboring path.")
    fire_side=run.point(around,FIRE)
    at_fire=run.run("reach-the-old-fire-side",["double-point "+fire_side,"settle"])
    require(pos(at_fire)==FIRE,"The existing hearth no longer has its original access.")
    denied=run.run("try-side-wall-from-without",["key w","settle"])
    require(denied==at_fire,"Walking west entered the cabin through its east wall.")
    # Resize and point into the face facing the hearth, then ask to work inside.
    # The leading pointer event is in the rebuilt window coordinate system.
    run.size=(1311,793)
    side=run.point(denied,(8.58,13),18)
    inside=run.run("select-wall-and-route-to-door",["point "+side,"key e","settle"],"inside")
    require(pos(inside)==HOME and inside["turn"]==at_fire["turn"]+7,
            "Clicking the house must walk around the outside, enter the gate and rest under the roof.")
    require(inside["actors"]["settler"]["log"][-1].startswith("A rest by the fire")
            or "under the roof" in inside["actors"]["settler"]["log"][-1],"Roof rest was not performed.")
    check_objects(old,inside)
    require(inside["actors"]["settler"]["bag"]==old["actors"]["settler"]["bag"],"Navigation altered carried supplies.")
    run.idle_same("reopen-after-entering")
    require(run.settings()==(yaw,tilt,zoom),"Resize or reopen changed the recorded zoom or yaw.")
    require(fixture.read_bytes()==original,"The previous release's fixture changed.")
    return {"yaw_degrees":math.degrees(yaw),"zoom":zoom,"gate":DOORSTEP,
            "rear_and_side_rejections":2,"selected_wall_at":side,
            "side_to_indoor_rest_ticks":inside["turn"]-at_fire["turn"],
            "unchanged_stock":inside["patch"]["8,13"]["stores"],
            "loaded_world_sha256":sha(original),**run.result()}


def exercise(launcher,output,fixture,driver):
    output.mkdir(parents=True,exist_ok=False)
    env=dict(os.environ,SDL_VIDEODRIVER=driver,SDL_AUDIODRIVER="dummy")
    for key in PROTECTED:
        folder=output/"protected"/key
        folder.mkdir(parents=True,mode=0o700)
        env[key]=str(folder)
    result={name:visit(launcher,output,name,env,fixture,name=="near") for name in ("far","near")}
    require(result["near"]["final_world_sha256"]==result["far"]["final_world_sha256"],"Zoom altered the saved homestead.")
    require(all(not any((output/"protected"/key).iterdir()) for key in PROTECTED),"HOME or XDG changed during the visit.")
    report={"launcher_sha256":sha(launcher.read_bytes()),"elf_sha256":sha((launcher.parent/"bin"/"earthmire").read_bytes()),
            "driver":driver,"protected_directories_empty":list(PROTECTED),"visits":result,
            "native_launches":sum(len(r["stages"]) for r in result.values())}
    write_json(output/"scale-play.json",report)
    print(json.dumps({k:report[k] for k in ("driver","elf_sha256","native_launches")},indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("launcher",type=Path)
    p.add_argument("--evidence",type=Path,required=True)
    p.add_argument("--video",choices=("dummy","offscreen"),default="offscreen")
    p.add_argument("--world",type=Path)
    args=p.parse_args()
    launcher=args.launcher.resolve(strict=True)
    exercise(launcher,args.evidence.resolve(),(args.world or launcher.parent/"evidence"/"earned-world.json").resolve(strict=True),args.video)
