# Making an Alderbank asset

Start in **Alderbank-Studio**. Keep your own model in your project folder. The two waypost files here are the live preview slot. Make a reference capture with F4 before overwriting them.

## Try one change

At the starting cabin press **3** then **V**. In `waypost.mtl`, find `newmtl verdigris` and change the next line to `Kd 0.31 0.35 0.52`. Save the file. Press **F3**. The painted river sign changes from teal to slate blue. Zoom out with **1**. Can you still distinguish the river sign from the home sign before you can read the markings? Turn it with **T** and try again from the path.

## Bring in a prop from Blender

- Model in metres. The settler is 1.75 m tall. The sample post is 2.048 m. Put the base at the origin and apply scale and rotation. Keep the prop within a horizontal radius of 1.5 m and between −0.2 and 4 m high.
- Export a Wavefront OBJ with **Y up** and **−Z forward** from a Blender scene. Include materials. Triangulate the mesh. The preview's ground plane uses X and Z, with Y for height. Turn the model in the game if the front faces away.
- Use solid diffuse colors. Export the geometry as `waypost.obj` and its matching material table as `waypost.mtl`. Both filenames are fixed. The reader handles vertices, faces, material assignment and Kd triples. Kd values are treated as display RGB from 0 to 1. Texture maps, custom normals, rigs, emission, transparency and PBR channels have no effect. Check the material file if an export looks darker than expected.
- Use triangles or convex polygons. Faces accept positive or relative position indices and the position part of slash-separated references. Keep each file below 4 MiB and the model within 12,000 vertices and 12,000 triangles. A few hundred triangles can already carry a strong shape. The sample uses 995 triangles and 27 materials.
- Press **F3** after both files finish writing. Point at grass and press **P**. Press **T** for a 15-degree turn. If you moved away from the original cabin, P brings the model to your current view. Choose **G** for visibility.

The supplied sign is built from a timber post, two painted boards, a hanging lantern, cloth and stones. Its [generator](../studio-src/make_waypost.py) can generate a fresh example with `python3 studio-src/make_waypost.py ./spare-waypost` from the game folder. Use a new destination to preserve edits.

## Work in colors and motion

Edit `paint.ini`. The 11 named rows are ordered from shadow to highlight. Each canopy row is a family of five shades. Preserve the names and swatch counts. `original.ini` gives you the source colors for individual rows. F3 loads the edits, C enables or disables them, and V switches to the original art. The included October study changes the canopy, bark, ground, water, cabin, coat and scarf. These two frames show the same scene.

![Original](examples/grove.png)

![October](examples/october.png)

Edit `feel.ini` to tune Ramble and Brisk. Each row sets the repeat interval in milliseconds, animation duration in milliseconds, drag multiplier, wheel factor and easing. At easing 0 a step has uniform speed. At 1 it starts and ends softly. A duration near the interval reduces the pause between steps. Use **F** to change presets. For a fair comparison, walk the same stretch of riverbank, orbit the cabin and enter the doorway. Check whether you overshoot the target, lose sight of the feet or need to correct the camera. **M** turns the walking animation off or on.

## Save and recover

F3 accepts a complete kit together. A parsing error preserves the running kit and shows a message. Fix the named file and retry. If the game opens with a broken kit, the reference is still playable. F4 retains the exact four inputs last loaded successfully. To revisit one study later, close Studio, copy those files from the shot's `workshop/` to the live folder and copy the shot's world, settings and studio files to a new profile. Launch with `--data-dir` pointing to that new profile. The captured BMPs preserve the exact instant, including a mid-step pose. Play resumes on the committed tile.

The remaining examples compare the [settler alone](examples/original.png), [original paint with the new sign](examples/waypost.png) and [both changes together](examples/recolored.png).
