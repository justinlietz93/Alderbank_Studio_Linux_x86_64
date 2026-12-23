# Studio source map

The original Linux x86-64 release is Earthmire, The Birches at Alderbank, World Scale, December 10, 2026. The file identity is in [verified-original.json](verified-original.json). This folder owns the experimental client. Each source with a matching name in the original is the studio version compiled by this Makefile. Changes here leave the reference launcher and save path intact.

| Task | Studio owner |
|---|---|
| Live settings and validation | study.hpp, mesh.hpp |
| Model parsing, projection, lighting and depth buffer | mesh.hpp |
| Painted landscape, prop integration and animated settler | landscape.cpp |
| Birch silhouettes and cabin drawing | birch.inc, cabin_art.hpp |
| Timing, turning and input | play.hpp, stride.hpp, main.cpp |
| Profile seed, paired frame export and guide | tools.hpp |
| Replay input and launch target | replay.cpp, launcher.c |

The client shares the original projection, picking, frame, cutaway, drawing helpers, game UI, persistence and world rules from ../source. The visual mesh has its own per-pixel depth inside the usual object drawing pass. Preview movement uses the actual keyboard and path-following timing. One shared preset supplies their cadence. The paint and model never write world state.

## Rebuild and test

In the top folder on a writable Linux drive, run

```sh
mkdir -p .build-tmp
export TMPDIR="$PWD/.build-tmp"
make -B -C studio-src -j2
python3 -B studio-src/check.py
```

The supplied build used GCC and G++ 14.2.0 with the packaged SDL2 and json-c libraries. The tests use Python 3, SDL offscreen and a temporary game copy next to the package. They expect the shipped workshop files. Keep a clean copy for regression tests. The main checks compare RGB readbacks, overlay removal, prop placement and turning, live palette edits, rejection and recovery, automatic save, profile isolation and both matched images at a known player overlap. An earlier capture skipped the live visibility check at this overlap. The test now compares both images to real window readbacks.

The original build and play tests are documented in ../DEVELOPMENT.md. Their original output files and library notices are preserved. The reference launcher uses bin/earthmire. The studio launcher uses bin/studio. No changes were made to either source project outside this copy. The tests cover offscreen execution. Desktop input latency, display pacing and performance on the Acer require the physical machine.

[Earthmire_Alderbank_World_Scale_Linux_x86_64_20261210.zip](https://chatgpt.com/library?file_id=libfile_fde3_f-2f31803f7b30819197601c32be4bb3bb_d92aa05a2e388191b1a464715c33a8d2&account_id=personal) is the archived reference. Its files are already inside this folder. The receipt for this archive names Direct Play as its immediate predecessor.
