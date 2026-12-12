# Realistic Excavator Physics & Soil — Dirt Town

By **ignac** · MIT licence · for **Dirt Town 0.2.0** (build `5c25db8fe242`) with **Dirt Town Mod Loader 2.4.0+**

Makes the excavator dig, lift, swing and dump closer to a real machine, and the soil behave more like real dirt. Tuned
by feel over about 50 builds in the game; the full history is in [`docs/TEST_LOG.md`](docs/TEST_LOG.md).

**For the Dirt Town team:** see [`docs/FEEDBACK_FOR_DEVS.md`](docs/FEEDBACK_FOR_DEVS.md) — every value we changed and
why, plus the settings that looked good but broke other things (section 6).

## What's in here

| Folder | What it is | Status |
|---|---|---|
| `mods/excavator_physics` | **The physics pack 1.0.0**: 25 key-level edits to the game's own files (soil, grains, the excavator, the planing bucket, stick curve). No code. | Tested |
| `mods/realistic_soil` | **Code mod 1.0.0**: harder digging dirt only while you drive an excavator; the bucket lets its last soil go when you dump while a dumper keeps its load asleep. | Tested |
| `mods/any_excavator` | **Code mod 0.8, experimental**: makes a "(Realistic)" copy of excavator mods in the game's own mod format with the pack's values, plus a shared-pump model while you drive them. | **Not tested in game yet** — not part of the public download |
| `src/` | Source of the code mods, with build steps. | Rebuilds the shipped DLLs exactly (except the build timestamp) |
| `docs/` | Feedback for the developers, full test log. | |

## Install

1. Install **Dirt Town Mod Loader 2.4.0** or newer.
2. Copy `mods/excavator_physics` and `mods/realistic_soil` into the game's `mods` folder
   (`...\steamapps\common\Dirt Town\mods\`). Install both: realistic_soil relies on the pack's dirt.
3. Start the game. `mods\modloader.log` lists every edit that applied; code mod settings appear in `mod_configs\`.

Turn a part off by putting `_` in front of its folder name, or delete the folder. The game's own files on disk are never
changed: the loader applies the edits in memory.

## What it changes

- **Soil:** dirt slumps to a lower slope and slides off steel more easily, the bucket holds a fuller load, dumped soil
  joins the ground sooner, and the grain solver is lighter (game step ~7 ms with 5,000 grains moving in our test).
- **Excavator (the game's own):** half the pump power and slower pressure rise, so it lugs under load; weaker stick and
  bucket rams; heavier boom and stick; tips a little with a full bucket at full reach; a swing that coasts; thinner
  tapered teeth; a bucket floor and lip that let the last soil slide out; blue house paint.
- **Under the excavator only (realistic_soil):** harder digging dirt (a dozer can still push the normal dirt).
- **Planing bucket:** the blade no longer sticks out past the sides.
- **Flight sticks:** a progressive response curve (1.6, the game's own setting).

## Known issues

- Fresh **gravel piles** have a slightly lumpy top.
- At full dump the **last soil on the bucket's upper back wall** slides off slowly (the game's -40° dump limit).
- **Excavators from other mods** keep their own physics (they're separate machines in the game's mod format).
  any_excavator is the experimental way around this.
- A **game update** can stop the code mods: they check the game build and switch themselves off on one they don't
  know, until they're updated. The physics pack skips (and logs) any edit whose text it can't find.
- While you dump with the excavator, a dumper tipped more than 20° also lets its load go (setting:
  `excavator load tilt` in `mod_configs\realistic_soil.ini`).

## Licence

MIT — see [`LICENSE`](LICENSE). The Mod Loader SDK header in `src/` and the game's own files are not covered. No files
from the game or from other people's mods are in this repository.
