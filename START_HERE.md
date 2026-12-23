# Earthmire · The birches at Alderbank

Extract the whole folder onto a writable part of your external IronWolf drive. Open **Earthmire** inside it, or run `./Earthmire` in that folder. It opens a resizable Linux desktop window. Keep the launcher, `assets/`, `bin/` and `lib/` together. If the extractor dropped Unix permissions, run `chmod +x Earthmire bin/earthmire lib/ld-linux-x86-64.so.2` there.

## Finding your way through the settlement

Look for pale trunks beneath the canopy. Mature river birches stand roughly six to seven settlers tall. Younger birches have narrow trunks and lower crowns. Click visible bark or leaves and press **E**. The settler walks up beside that tree to take a branch or use the axe. A stump marks the same roots after felling.

Use the cabin's doorway to enter. Click the building and choose **Rest under roof** to let the settler find the approach, or walk through the opening yourself. The roof cuts away indoors so you can see the floor and shelves. Both camera distances use the same world dimensions. Zoom out to compare a tree with the roofline, or move close to work at its base.

## Your first few minutes

The clearing opens between a pale birch, a berry bush and a stone outcrop. Point at the leaves of the bush and tap the right mouse button to pick a berry. Check the satchel to see what you carried away. Zoom out to find the river and zoom in to work inside the clearing.

Click the birch and press **E** to walk within reach and take a branch. Chip a stone from the outcrop the same way. With both in hand, select the outcrop again and choose **Knap stone axe**. Back at the birch, **Tab** turns from taking a branch to felling the tree. The axe stays in your hands, the timber goes into the satchel, and the stump stays in the clearing.

Collect five branches and use a clear patch to build a hearth. A cabin needs three branches and five logs. Leave a clear spot beside the hearth if you want the cabin shelves within reach of the fire. A branch can rekindle cold stones. A lit hearth takes a log when there is room for fuel.

At the waterline, gather two reeds and a branch and bind a fishing pole. Use the pole on the water, return to the hearth and set the fish on the stones. Rest or work nearby. Examine it again to see whether the flesh has roasted. You can lift it early or leave it there through a save and return. Choose a meal on your character to eat it.

## Controls

| Input | In the world |
| --- | --- |
| W A S D or arrow keys | Walk relative to the view. Hold two directions together for a diagonal heading. |
| Left click | Select the object or ground under the pointer. |
| E or tap right mouse | Use the current selection with E or work directly under the pointer with right mouse. |
| Tab | Cycle the available actions on the selected subject. |
| Double left click | Walk to the ground there. |
| Right or middle mouse drag | Orbit horizontally and change tilt vertically. |
| Mouse wheel | Move between the clearing view and close work. |
| I / F1 | Open your satchel or the controls. |
| X / period | Catch your breath or wait one world tick. |
| Q and R / [ and ] / − and + | Adjust yaw, tilt and distance from the keyboard. |
| 0 / M | Reset the view or toggle walking animation. |
| Esc | Cancel travel or pending work and dismiss an open overlay. |
| F5 / F9 | Set or restore a manual checkpoint. |

## Keeping your homestead

The launcher keeps `world.json`, view settings and checkpoints inside `saves/` next to the game. Accepted world actions save automatically. Time advances through actions, so you can close the game while a fish is on the hearth. Restoring a manual checkpoint keeps the displaced world as `before-restore.json`.

To carry your progress from Alderbank Direct Play, close that game and copy its `saves/` into the new, empty installation on the external drive. Your older installation remains available.

For a separate profile, run `./Earthmire --data-dir "../Earthmire-second"` from the extracted game folder on the IronWolf. An explicit folder is also useful on a read-only installation. To continue an older pre-visitor v2 world, copy it into a new folder on that drive as `world.json`, then launch with that folder as your data directory.

The game includes its Linux x86-64 runtime and original editable art. The ordinary launch requires only the game files, local storage and a desktop display. See DEVELOPMENT.md for the optional source build and recorded play.

To try an existing homestead, copy `evidence/fish-on-stones.json` to an empty external profile as `world.json`. At that save the quality-14 catch has just been set on a still-lit hearth. The default new game starts empty-handed.
