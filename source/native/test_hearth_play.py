#!/usr/bin/env python3
"""Take an earned fishing pole back to the river and roast the new catch by contact."""
import argparse
import json
import os
from pathlib import Path

from test_direct_play import Session, actor, items, pos, require, sha, write_json


def exercise(launcher, output, old_save, video):
    output.mkdir(parents=True, exist_ok=False)
    env = dict(os.environ, SDL_VIDEODRIVER=video, SDL_AUDIODRIVER="dummy")
    for key in ("HOME", "XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME", "XDG_CONFIG_HOME", "XDG_RUNTIME_DIR"):
        path = output/"protected"/key
        path.mkdir(parents=True, mode=0o700)
        env[key] = str(path)
    run = Session(launcher, output, "river-hearth", env, old_save)
    run.size = (1280, 800)
    fire = (9, 13)
    river = (15, 13)
    def use(stage, point, tabs=0, picture=None, hand_height=0):
        where = run.point(run.world(), point, hand_height)
        return run.run(stage, ["point "+where] + ["key tab"]*tabs + ["key e", "settle"], picture)
    reference = old_save.read_bytes()
    original = json.loads(reference)
    require(items(original,"pole") and original["patch"]["9,13"]["kind"]=="fire", "expected earned camp and pole")
    base = run.run("reopen-early-homestead", ["move-pointer 600 300","wheel -1","wait 8","key f5"])
    require(base == original, "opening an old save changed the shared world")
    # Step clear of the fire so the visible stones can be selected directly.
    ground = run.point(base,(9,14))
    stepped = run.run("step-off-stones", ["double-point "+ground,"settle"])
    require(pos(stepped)==(9,14), "could not walk to the clearing")
    lit = use("feed-wood-from-cabin", fire)
    require(lit["patch"]["9,13"]["burnUntil"]>base["patch"]["9,13"]["burnUntil"],"hearth failed to take accessible wood")
    # The mature riverside canopy changes the distant sightline. Walk to the
    # open bank and select the water that is actually visible beside the settler.
    bank = (14,13)
    stood = run.run("walk-to-the-bank", ["double-point "+run.point(lit,bank),"settle"])
    require(pos(stood)==bank, "approach to fishing water was blocked")
    caught = use("cast-from-the-bank", river, picture="at-the-river")
    require(len(items(caught,"fish"))==1 and len(items(caught,"pole"))==1, "no catch at the river")
    quality = items(caught,"fish")[0]
    clearing = (9,14)
    back = run.run("walk-back-to-the-hearth", ["double-point "+run.point(caught,clearing),"settle"])
    require(pos(back)==clearing, "return path beside the fire was blocked")
    laid = use("set-catch-on-stones", fire, picture="catch-on-stones")
    hearth = lambda w: w["patch"]["9,13"]
    require(not items(laid,"fish") and "fish" in hearth(laid), "catch was not transferred from bag to hearth")
    (output/"fish-on-stones.json").write_bytes((run.slot/"world.json").read_bytes())
    run.idle_same("reopen-fish-on-stones")
    warmed = run.run("rest-during-roast",["key x","settle","key x","settle"], "hearth-at-rest")
    require(hearth(warmed)["fish"] != hearth(laid)["fish"], "local heat did not advance during work")
    taken = use("lift-hot-fish", fire)
    require(items(taken,"cookedFish")==[quality] and "fish" not in hearth(taken), "quality or original fish lost on lifting")
    # Select the settler's actual figure to choose a carried food.
    # This homestead also has a berry. The second edible item is the fresh supper.
    self_point = run.point(taken,pos(taken),23)
    fed = run.run("eat-roast-and-save",["point "+self_point,"key tab","key e","settle","key f5"])
    require(not items(fed,"cookedFish") and items(fed,"berry")==items(taken,"berry"),"failed to eat this supper")
    require(old_save.read_bytes()==reference,"original migration fixture changed")
    run.idle_same("reopen-after-supper")
    require(all(not any(p.iterdir()) for p in (output/"protected").iterdir()),"protected paths changed")
    report={"driver":video,"launcher_sha256":sha(launcher.read_bytes()),"game_sha256":sha((launcher.parent/"bin"/"earthmire").read_bytes()),
            "starting_world_sha256":sha(reference),"fire":fire,"fishing_water":river,"quality":quality,
            "on_stones":hearth(laid)["fish"],"after_rest":hearth(warmed)["fish"],"supper_energy":actor(fed)["player"]["energy"],
            "final_tick":fed["turn"],**run.result()}
    write_json(output/"hearth-play.json",report)
    print(f"River to hearth passed. Catch quality {quality}, supper at tick {fed['turn']}.")
if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("launcher",type=Path)
    parser.add_argument("--evidence",type=Path,required=True)
    parser.add_argument("--video",choices=["offscreen","dummy"],default="offscreen")
    parser.add_argument("--old-save",type=Path)
    args=parser.parse_args()
    launcher=args.launcher.resolve(strict=True)
    exercise(launcher,args.evidence.resolve(),(args.old_save or launcher.parent/"evidence"/"first-supper-world.json").resolve(strict=True),args.video)
