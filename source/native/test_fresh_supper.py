"""Run the shipped empty-handed river journey against a chosen, read-only installation."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.dont_write_bytecode=True
root=Path(sys.argv[1]).resolve(strict=True)
out=Path(sys.argv[2]).resolve();out.mkdir(parents=True,exist_ok=False)
driver=sys.argv[3] if len(sys.argv)>3 else "offscreen"
env=dict(os.environ,SDL_VIDEODRIVER=driver,SDL_AUDIODRIVER="dummy",PYTHONDONTWRITEBYTECODE="1")
protected=("HOME","XDG_CONFIG_HOME","XDG_DATA_HOME","XDG_CACHE_HOME","XDG_STATE_HOME","XDG_RUNTIME_DIR")
for name in protected:
    p=out/"system-folders"/name;p.mkdir(mode=0o700,parents=True);env[name]=str(p)
source=root/"source/tests/fixtures/from-empty-hearth.replay"
slot=out/"profile"
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
game_sha=digest(root/"bin/earthmire")
def run(name,script):
    with (out/(name+".log")).open("w") as log:
        subprocess.run([root/"Earthmire","--data-dir",slot,"--replay",script],cwd=out,env=env,
                       stdout=log,stderr=subprocess.STDOUT,check=True,timeout=50)
    data=(out/(name+".log")).read_text()
    assert "SDL video driver "+driver in data and "  quit " in data
    return (slot/"world.json").read_bytes()
shutil.copy2(source,out/"supper.replay")
raw=run("supper",out/"supper.replay")
final=json.loads(raw)
saved=slot/"checkpoint.json"
marked=json.loads(saved.read_bytes())
actor=final["actors"]["settler"]
fire=marked["patch"]["12,14"]
assert (marked["turn"],final["turn"])==(27,31) and fire["fish"]=={"quality":11,"exposure":2}
assert fire["burnUntil"]==44 and "fish" not in final["patch"]["12,14"]
assert actor["bag"]["pole"]==[11] and not any(actor["bag"].get(k) for k in ("fish","cookedFish","branch","reed"))
assert actor["log"].count("Gathered branch · q10.")==6
assert actor["log"].count("Gathered reed · q12.")==2
assert actor["log"][-1]=="You eat roasted fish." and actor["player"]["energy"]==100
(out/"reopen.replay").write_text("wait 12\nquit\n")
assert run("reopen",out/"reopen.replay")==raw
assert all(not any((out/"system-folders"/name).iterdir()) for name in protected)
assert digest(root/"bin/earthmire")==game_sha
sys.path.insert(0,str(root/"source/native/tools"))
from compose_views import read_ppm,write_png
frames={}
for stem in ("fish-on-stones","supper"):
    file=out/(stem+".ppm")
    w,h,rgb=read_ppm(file);assert(w,h)==(1100,720)
    image=out/(stem+".png");write_png(image,w,h,rgb)
    frames[image.name]={"size":[w,h],"rgb_sha256":hashlib.sha256(rgb).hexdigest(),"png_sha256":digest(image)}
    file.unlink()
report={"driver":driver,"launcher_sha256":digest(root/"Earthmire"),"game_sha256":game_sha,
        "replay_sha256":digest(source),"start":"No world or inventory; default seed, 1100 x 720 window.",
        "inputs":"Raw bark click, walk to the trunk, direct reedbed and water targets, drag to open a sightline, walk back to the fire, E to work, period to wait, F5 on the stones, click the settler and E to eat. Both captures read the submitted SDL renderer.",
        "stages":actor["log"],"fish_on_stones":{"tile":[12,14],"world_tick":25,"fuel_until":42,**fire["fish"]},
        "after_supper":{"tick":final["turn"],"revision":final["revision"],"player":actor["player"],"bag":actor["bag"]},
        "checkpoint_sha256":digest(saved),"final_save_sha256":digest(slot/"world.json"),"reopen_match":True,
        "protected_directories_empty":list(protected),"frames":frames}
(out/"empty-to-supper.json").write_text(json.dumps(report,indent=2)+"\n")
print(game_sha, report["final_save_sha256"], final["turn"], final["revision"])
