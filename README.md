# Alderbank Studio
<img width="1099" height="740" alt="2026-12-23_07-18" src="https://github.com/user-attachments/assets/f84169f8-e199-41ea-b425-bcc46532841d" />


Use the original birch clearing to try a new prop, an art direction or a different walking rhythm. The two launchers share the bundled offline Linux x86-64 runtime. Each has its own saves.

**Extract this entire folder to a writable location on IronWolf. Open Alderbank-Studio.** You can also open a terminal inside this folder and run

```sh
./Alderbank-Studio
```

If the extractor dropped executable permissions, run `chmod +x Alderbank-Studio Earthmire bin/studio bin/earthmire lib/ld-linux-x86-64.so.2`. The drive must allow execution. The first studio session opens the day-five reference homestead with an axe, a cabin and a lit hearth. The original `Earthmire` launcher starts the untouched demo from its own profile.

## The first comparison

1. Press **3** for the close view, then **V**. Look left of the settler for the painted trail sign. Press **V** again to judge the silhouette against the original frame.
2. Press **C** to try the autumn colors, then **1** for the grove. Compare how quickly you can find the settler, the path and the river with **V**. In B, **G** hides or shows the sign so you can judge color alone.
3. Press **2**, walk with **WASD** and orbit with a right drag. Use **F** to compare the same approach to the cabin at three paces. Try following the trail by double-clicking the ground as well.
4. Press **F4** for a matched pair. Both shots use one pose and camera. Open the newest folder in `studio-saves/studies/`. It contains A.bmp, B.bmp, the world, view, settings, a pose note and copies of the four active workshop files. Aim for a window of 5.3 megapixels or less.

![Close view of the studio waypost in the original colors](workshop/examples/waypost.png)

## Controls

| Key | Action |
|---|---|
| 1, 2, 3 | Reset bearing and tilt to the reference. Use grove, yard or detail zoom around your current position. |
| V | A shows the original art. B shows your combination of paint and prop. Movement stays independent. |
| C | Switch between the editable palette and original colors in B. |
| P | Place the single preview prop on clear grass under the pointer. |
| T, G | Turn the prop 15 degrees or change its visibility. |
| F | Original, Ramble, Brisk. Each changes step interval, animation, mouse drag and zoom response. |
| F2, H | Toggle the studio key guide or hide all labels. Esc clears a selected object. |
| F3 | Read the workshop again and enter B. Edit while the game is running. |
| F4 | Save matching reference and trial frames without labels, selection marks or route lines. |
| F5, F9 | Save or restore a gameplay checkpoint. Art choices stay independent. |
| F1, I | Game controls and satchel. |

Use the mouse wheel to zoom. Left-click selects, E acts, Tab cycles actions and a right tap works directly under the pointer. See [the original play guide](START_HERE.md) for fishing, building, gathering and rest.

**Make your own asset** with the [workshop guide](workshop/README.md). The files you edit live are inside `workshop/`. For another untouched comparison from day five, use an unused profile name, for example `./Alderbank-Studio --data-dir ./take-02`. The game saves accepted actions automatically. New profile folders go wherever you specify.

## What you are testing

Alderbank uses the original C++17 software renderer and SDL2. The terrain is painted from seeded fields. The cabin and birches are drawn from projected geometry. The articulated settler is drawn in camera space. The original game uses a three-metre grid, camera-relative stepping and time advanced by actions. Animation eases between accepted steps. Changing speed preserves those rules.

The prop is a visual study. It occupies one grass tile visually, with its own depth buffer inside the mesh. The rest of the scene orders whole objects by their position on the ground. The settler keeps visual priority when overlapping the prop. You can walk through it. It has no collision, inventory or quest behavior. Building on its tile conceals it. Press P over clear grass to move it.

## Source and checks

- The December 10 World Scale release is intact, including its 237 original files. [Development notes](DEVELOPMENT.md) and `source/` describe the reference build. Run `sha256sum -c SHA256SUMS` for its original manifest.
- [Studio source](studio-src/) builds the separate executable and uses the same world, storage, UI, engine projection, font and libraries. The [source map](studio-src/README.md) identifies the files to change. The studio loads the workshop files without rebuilding.
- The normal save paths are `studio-saves/` and `saves/` right here. Leave `bin/`, `lib/`, `assets/`, `evidence/` and `workshop/` together. No global install, account, network, Cortex checkout or separate game engine is needed.
