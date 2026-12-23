# Earthmire development

This checkpoint builds on the verified Alderbank Direct Play ZIP, SHA-256 `8f71fa3320f32ce90616fe27c57ccff6fbf6764df0613d8a74b8b2df90a7381a`. Its earned v2 worlds remain fixtures in `evidence/`.

## Where to make a change

* **Camera, steering and thermal exposure.** `source/engine/` contains the general routines exercised by this game. They can be built without a game world or window. The game uses their output for map presentation, movement intent and cooking.
* **World rules.** `source/native/world.cpp` applies commands to a named actor at an expected revision. It owns the material on a tile, the things carried or shelved, heat sources, reach, fatigue and elapsed turns. Rejected commands leave the authoritative state intact. Heat advances on accepted world time. A partly heated fish retains its own state when handled.
* **Play and input.** `source/native/interaction.hpp` derives local actions from the selected subject and the actor's belongings. `play.hpp` approaches a target and submits the work on arrival. `main.cpp` translates SDL window events to input and presents pixels. A route, an orbit and a mouse hover are client-side state.
* **Art and storage.** `source/native/landscape.cpp` and `frame.hpp` draw the original low-resolution art. The drawn objects and the mouse share a pixel ownership surface. `ui.cpp` draws the field labels and optional overlays. The editable field lettering is in `assets/field.font`. `persistence.cpp` and `local_files.hpp` handle world serialization, single-writer locking, atomic files, checkpoint restores and preservation of damaged saves.
* **Runtime.** `source/native/launcher.c` starts the included x86-64 loader. `runtime-inventory.json` lists the ELF libraries. Their distribution notices are under `notices/`.
* **Historical rule fixtures.** The JavaScript under `source/` supplies an independent reference for existing rules, terrain and v2 migration. The desktop game runs compiled C++.

## Native rebuild and checks

Developer tools used here were GCC/G++ 14.2.0 and GNU ld 2.44 on Debian 13 x86-64. Node, GNU make, Python 3 and readelf are used for the optional checks. The player launches the included native build directly. These commands assume an extracted folder on your external drive.

```sh
mkdir -p ../Earthmire-development
export TMPDIR="$(cd ../Earthmire-development && pwd)"
ln -sfn "$PWD/lib" "$TMPDIR/lib"
export PYTHONDONTWRITEBYTECODE=1
make -C source -j2 OUT="$TMPDIR/rebuilt" all launcher verify
cmp "$TMPDIR"/rebuilt/earthmire bin/earthmire
cmp "$TMPDIR"/rebuilt/Earthmire-launcher Earthmire
python3 source/native/test_raise_cabin.py ./Earthmire --video offscreen --evidence "$TMPDIR/construction"
python3 source/native/test_scale_play.py ./Earthmire --video offscreen --evidence "$TMPDIR/doorway"
python3 source/native/test_direct_play.py ./Earthmire --video dummy --evidence "$TMPDIR/ordinary"
python3 source/native/test_hearth_play.py ./Earthmire --video offscreen --evidence "$TMPDIR/supper"
python3 source/native/test_fresh_supper.py . "$TMPDIR/first-supper"
python3 source/native/test_portable_storage.py .
python3 source/native/tools/verify-runtime.py .
sha256sum -c SHA256SUMS
```

Use fresh evidence directories for reruns. Different compiler versions can change ELF bytes. To regenerate the ZIP of an untouched release directory, pass that directory and a new output name outside it to `source/native/tools/zip-release.py`.

## World dimensions

The settler is 1.75 m tall on a three-metre navigation grid. The ordinary camera limits are the same as in Alderbank Direct Play. A mature birch has a 9.8–12.8 m height, a 0.34–0.49 m bole diameter and a 3.6–5.1 m crown spread. The younger birches stand 3.5–4.8 m. See `source/native/tree_scale.hpp` for their seeded dimensions and root placements. Felling preserves the root position.

The cabin's nominal floor measures 4.20 × 4.56 m. Wall height is 2.50 m, ridge height 3.85 m, and the clear opening measures 1.00 × 2.05 m above the 0.10 m sill. On confined sites the footprint makes room for existing features. `source/native/world_scale.hpp` supplies the dimensions shared by the cabin drawing and navigation. The house test uses the occupied old homestead as well as the new rules.

The raw input transcripts, actual camera settings and independent scene measurements are recorded under `evidence/`. The original SDL window captures and their corresponding world state can be used to compare both views from the same moment.

On rebuilding the exact scene from a captured save, `source/native/tools/capture_settlement_scale.py` controls the ordinary launcher and runs `source/tests/measure-scale-frame.cpp` in a separate process. See the actual angles, zoom and readback hashes in `evidence/views/scale-frames.json`. The known old houses fit 3.72 × 3.90 m, with their south entrance and old shelf contents. Their footprint persists as nearby tiles change use. A legacy house occupying the only passable route can retain a second doorway.

To recreate the five camera views with the shipped executable, first build the developer measurement tool, then give it and the game to the capture utility. The latter uses a new sibling evidence directory.

```sh
make -C source OUT="$TMPDIR/rebuilt" "$TMPDIR/rebuilt/measure-scale-frame"
python3 source/native/tools/capture_settlement_scale.py ./Earthmire "$TMPDIR/rebuilt/measure-scale-frame" "$TMPDIR/views" --video offscreen
```
