#!/usr/bin/env python3
"""Earn three branches and six logs, raise a second cabin, and reopen both homes."""
import argparse
import os
from pathlib import Path

from test_direct_play import Session, items, pos, require, sha, write_json
from test_scale_play import PROTECTED

OLD = (8,13)
SITE = (10,14)
# Visible bark coordinates in the grove south of the earned homestead (seed 18431).
GROVE = [((6,16),(6.25649,16.24527)), ((7,17),(6.75373,17.24841)),
         ((8,18),(8.24575,17.75387))]


def tile(world,cell):
    return world["patch"][f"{cell[0]},{cell[1]}"]


def exercise(launcher,fixture,out,video):
    out.mkdir(parents=True,exist_ok=False)
    original=fixture.read_bytes()
    env=dict(os.environ,SDL_VIDEODRIVER=video,SDL_AUDIODRIVER="dummy")
    for key in PROTECTED:
        folder=out/"protected"/key
        folder.mkdir(parents=True,mode=0o700)
        env[key]=str(folder)
    run=Session(launcher,out,"new-roof",env,fixture)
    initial=run.world()
    require(items(initial,"axe") and not items(initial,"branch") and not items(initial,"log"),
            "Expected the earned roof with an axe and no timber in hand")
    old_home=tile(initial,OLD)
    old_stock=old_home["stores"]
    require(tile(initial,SITE)["kind"]=="grass","Expected a clear second site")
    run.run("step-out-and-face-grove",["drag 400 260 302 260","wheel -6","wait 3","key f5"])
    def walk(label,where):
        point=run.point(run.world(),where)
        fresh=run.run(label,["double-point "+point,"settle"])
        require(pos(fresh)==where, "Walking failed at "+str(where))
        return fresh
    # The stock on the old shelves is left in place. Work each actual trunk to
    # produce a marked stump, in addition to the one branch taken from each.
    for i,(cell,root) in enumerate(GROVE):
        land=walk("walk-to-birch-"+str(i+1),cell)
        pale_bark=run.point(land,root,14)
        got=run.run("take-branch-"+str(i+1),["point "+pale_bark,"key e","settle"])
        require(len(items(got,"branch"))==i+1 and pos(got)==cell,"Wrong birch picked while gathering")
        logs=run.run("fell-birch-"+str(i+1),["point "+pale_bark,"key tab","key e","settle"])
        require(len(items(logs,"log"))==(i+1)*2 and tile(logs,cell).get("stump"),"Standing timber did not become logs")
    land=walk("bring-timber-to-clearing",(11,14))
    where=run.point(land,SITE)
    new=run.run("raise-second-cabin",["point "+where,"key e","settle","key f5"],"standing")
    home=tile(new,SITE)
    require(home["kind"]=="cabin" and home.get("floorPlan",0)>0 and not items(new,"branch")
            and len(items(new,"log"))==1,"New cabin did not consume exactly three branches and five logs")
    require(home.get("entrances")==4,"Expected one clear south door on the new cabin")
    require(all(tile(new,OLD).get(k)==v for k,v in old_home.items()),"Prior cabin or its shelves changed while building")
    inside=walk("enter-the-new-room",SITE)
    rested=run.run("rest-inside",["key x","settle","key f5"])
    require(pos(rested)==SITE and "under the roof" in rested["actors"]["settler"]["log"][-1],"New roof failed to shelter the settler")
    run.idle_same("reopen-two-homes")
    require(tile(run.world(),SITE)==home and tile(run.world(),OLD)["stores"]==old_stock,"Reopen changed the new floor or old shelves")
    require(fixture.read_bytes()==original,"Original fixture changed")
    require(all(not any((out/"protected"/k).iterdir()) for k in PROTECTED),"HOME or XDG changed")
    report={"launcher_sha256":sha(launcher.read_bytes()),"elf_sha256":sha((launcher.parent/"bin"/"earthmire").read_bytes()),
            "driver":video,"starting_world_sha256":sha(original),"old_home":OLD,"old_stores":old_stock,
            "earned_branches":3,"earned_logs":6,"new_home":SITE,"new_floor_plan":tile(inside,SITE)["floorPlan"],"new_entrance_mask":home["entrances"],
            "position_on_reopen":pos(run.world()),"protected_paths_empty":list(PROTECTED),**run.result()}
    write_json(out/"new-cabin.json",report)
    print("Second cabin entered and reopened with plan",home["floorPlan"],"and original shelves",old_stock)
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("launcher",type=Path)
    parser.add_argument("--evidence",type=Path,required=True)
    parser.add_argument("--video",choices=("dummy","offscreen"),default="offscreen")
    args=parser.parse_args()
    entry=args.launcher.resolve(strict=True)
    exercise(entry,entry.parent/"evidence/earned-world.json",args.evidence.resolve(),args.video)
