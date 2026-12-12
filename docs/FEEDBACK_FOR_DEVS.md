# Excavator & soil feedback for the Dirt Town team

From a player who spent several days tuning the excavator and the soil by feel, build after build (about 51 builds, each
tested in game). Game build **0.2.0 `5c25db8fe242`**, Mod Loader 2.4.0. Every value below is a key in your own files, so
it should be easy to try: the whole set is `mods/excavator_physics/mod.toml` (find/replace edits on your text).
Section 6 lists settings that looked good in the excavator but broke other things — probably the most useful part.
The per-build history, with measurements, is in `TEST_LOG.md`.

Nothing here is a complaint: the base sim is already great to tune. These are the changes that made the machine feel
right to me, and the places where I hit a limit.

---

## 1. The excavator (`machines/excavator.toml`)

| Key | Stock | Ours | Why / what it fixed |
|---|---|---|---|
| `pump_power` | 161000 | 80500 | The machine felt too strong and too quick under load. Half the pump makes combined moves and loaded lifts slow down the way a real one does. |
| `rise_s`, `pump_s` | 0.15, 0.15 | 0.3, 0.3 | Pressure builds up instead of snapping to full force; smoother, heavier response. |
| `load_rpm` | 400 | 600 | The engine lugs down sooner under load; you hear and feel the work. |
| `relief_load` | 2.0 | 1.4 | Relief opens a bit earlier when a ram is stalled. |
| `stick_force` | 97648 | 48824 | Crowding into the ground was far too easy. |
| `bucket_force` | 191700 | 57510 | Curling through dirt was far too easy; with this and the harder dirt below, a fast bite stalls and you have to dig properly. |
| `slew_torque` / `slew_brake` | 373957.5 / 2000000 | 145000 / 600000 | Swing was snappy and stopped dead. Now it builds up and coasts a little. |
| `boom_mass` / `stick_mass` | 1330 / 885 | 2400 / 1300 | The arm felt weightless; a heavier arm makes the whole machine react to it. |
| `house_com` | `[0, 1.1253, -1.5066]` | `[0, 1.1253, -1.22]` | Counterweight effect reduced so the machine **tips slightly** with a full bucket at full reach, boom low (measured: tail track pair unloads to 0 kN for a moment). Real machines do this. |
| `ground_hold` | 2.0 | 0.5 | Tracks held to the ground less, so the tipping can show. (We checked: it is not what makes the tracks lift when the boom pries the machine sideways — see 5.) |
| `tooth_thickness` | 0.0339 | 0.02 | Thinner teeth. |
| `tooth_bevel` | 0.10 | 0.18 | More tapered teeth. |
| bucket profile point | `[1.4017, 0.48]` | `[1.4017, 0.3355]` | **Soil stuck behind the teeth.** At full dump (-40°) the floor just behind the lip forms a small pocket; the last soil sat in a band 0.1–0.4 m behind the cutting edge whatever the friction (tested friction, rolling, cohesion, clumping, sleep — none helped; opening to -60° emptied it, but more rotation feels wrong). Straightening the floor at that point removed the pocket. |
| `lip_bevel` | 0.12 | 0.0 | **The last soil "peeled off like a sticker"** close to the teeth at the end of a dump. With a flat lip it slides off normally. Visually the bucket looks the same. |
| house paint | yellow | blue | Taste only. |

**Remaining issue:** at full dump the last soil on the **upper back wall** slides off slowly. It's the -40° limit
geometry; more bucket rotation fixes it but feels unrealistic. A slightly steeper back wall in the profile might do it.

## 2. Soil and grains

| File / key | Stock | Ours | Why |
|---|---|---|---|
| `materials.toml` dirt `repose_deg` | 50 | 38 | Piles looked too steep and blocky. |
| dirt `cohesion` | 1.2 | 2.4 | Clumps hold together a little more (the excavator gets its own harder dirt, see below). |
| dirt `shear_friction` / `tensile` | 1.0 / 25000 | 1.6 / 100000 | Digging resistance: the stock dirt was too easy to dig. |
| dirt `grain_friction` / `_dynamic` / `grain_rolling` | 0.85 / 0.68 / 1.11 | 0.45 / 0.35 / 0.35 | Loose soil slides and rolls like dry dirt instead of sticking to steel. |
| dirt `grain_cohesion` | 4.0 | 0.5 | Same. |
| `eject_settle_speed` | 1.0 | 3.0 | Dumped soil joins the ground sooner (measured: ~6 % of a cut still loose 2 s after dumping, vs 53–81 % at stock). |
| `grains.toml` `carry_share` | 0.5 | 0.75 | Bucket holds a fuller load; at 1.0 the soil could not be shaken out of the bucket. |
| `wall_correction` | 0.10 | 0.20 | Fewer grains poking through bucket walls. |
| `substeps` / `bonded_substeps` / `iterations` | 8 / 8 / 4 | 6 / 6 / 3 | Frame rate. With 5,250 grains moving: game step median 7 ms, grains under 6 ms. No visible change in behaviour. |

**Soil per machine.** The digging hardness that felt right for the excavator (dirt `cut` 400000, about 4× the stock value
here, with cohesion 2.9, shear 1.8, tensile 100000) made the **dozer unable to push soil**. We had to give each machine
its own dirt with a small code mod (`realistic_soil`: it swaps four dirt numbers while you drive an excavator). It would
be great if resistance could depend more on the tool (teeth vs a blade) rather than one global soil value.

**Load tilt per container.** The same mod also switches `[load] over_tilt_deg`: 20° while an excavator's bucket is
opening to dump (the last soil lets go sooner), the game's 45° the rest of the time. One global value can't serve both:
see 6.

**Measured, maybe useful:** in a deep bite the stall force (~73–77 kN at the stick) stays the same whatever the soil
settings — the load sits on the bucket's heel/underside (1.2 m behind the teeth), not on the teeth. So "harder soil" mostly
changes the first part of a cut, and the end of a cut is limited by the stick's hydraulics.

## 3. Planing bucket (`machines/planing_bucket.toml`)

- The cutting blade's collision box (`shell` row 12) was **wider than the bucket** (half-width 1.1865 vs 1.13), so it
  stuck out past the sides. Fixed by making it 1.13.
- Collision plates thickened (half-thickness ~0.015–0.024 → 0.035, side plates moved out so the inside width stays
  the same): fewer grains through the walls. Soil can still be seen through the bucket sometimes.
- `sharpness` 0.02 → 0.003. We were not sure what `sharpness` means exactly (we assumed lower = sharper); it did not
  change much.
- With a tiltrotator and the planing bucket rotated to the side, digging almost stalls.

## 4. Controls

- We measured that lever input is already **linear-proportional** (boom at half lever ≈ 7.9°/s, full ≈ 16.1°/s).
- On a flight stick, `controls.toml [stick] curve = 1.6` gives fine control near the centre and full speed at full
  deflection, which feels like real pilot controls. Gamepads already default to 1.5. **Suggestion: put the curve
  in the in-game settings.**

## 5. Behaviour we checked and that is fine

- When the boom presses down at the side, one track lifts off and a swing then pivots the machine on the other track.
  We tested ground_hold, track side friction and balance; nothing stops it — and a real excavator does the same, so we
  left it.

## 6. Settings that broke other things (the most useful part, probably)

These looked right on the excavator, then a player found what they broke elsewhere. All but the last are reverted in our release.

- **`[load] over_tilt_deg` is global.** 0 made the excavator bucket let its last soil go at once, but it also meant a
  dumper standing a few degrees off level could **never hold its load**: all 3,130 grains stayed awake and crept
  (~0.14 m/s) with the bed at 7.9°. Worse, any time it dropped (e.g. while an excavator dumps), every container's settled
  load was released: one dump turned a dumper's 6.6 m³ of settled soil back into 5,147 grains. Our workaround: a code
  mod sets it to 20° only while an excavator bucket is opening to dump. **Suggestion: a per-container (or per-machine)
  over_tilt.**
- **Ground leveling goes unstable.** `world.toml [ground] flow_k` 0.5 (with gravel `rate` 0.8) and dirt `rate` 2.0 (with
  flow_k 0.2) both gave **pillars and flicker**: neighbouring cells overshoot each other. In a dumper bed, single cells
  grew 5.5 m → 7.8 m → 10.6 m → 15.4 m of soil in one session; on a gravel pit, spiky columns. Back at flow_k 0.2 × rate 1.0
  it's stable. It looks like an explicit relaxation step without a limit: **clamping it (or sub-stepping above a threshold)
  would make it safe for modders**.
- **`[deposit] still_m` / `still_s` too loose (0.10 / 0.05)** freezes grains that are still sliding into the cell under
  them: a dumper bed ended with 1.7–1.9 m cells next to empty ones (holes and pillars side by side).
- **`[deposit] max_per_cell` 256** (with the unstable leveling above) gave a gravel pit spiky columns; reverting it
  fixed part of them, reverting `flow_k` the rest.
- **`eject_settle_speed` 3.0** (we kept it) makes dumped soil join the ground fast, which is great for dirt, but a fresh
  **gravel pile keeps a lumpy top**. Our guess (not verified): stones become ground where they land instead of rolling
  into a cone. We kept 3.0 for the dirt.

## 7. Notes from modding the new mod format (format 2)

We tried to bring the same feel to excavator mods in the new format (the CAT 335F and Doosan DX225 mods). Things we
found, in case they help:

- A Mod Loader `site_edit` must name one exact file, so a physics mod can't target "every excavator". The old
  loader-kit mods (a copy of `excavator.toml` under a new name) stopped spawning on this build, and format-2 excavators
  are separate machines built from bodies, joints and rams. **A physics mod currently has no way to apply to every
  excavator.** Shared, overridable components (an "excavator hydraulics" or "bucket" block that machines reference)
  would make that possible.
- While a format-2 machine runs, each ram's speed and force limit are read every step (changing them in memory took
  effect at once), but changing the engine `power` did nothing to ram speed while driving.
- Format 2 has no equivalent of `pump_power` / `rise_s` / `relief_load` / teeth / `lip_bevel`, so those feel settings
  can't be carried over. Mods such as the CAT 335F are built from your excavator's numbers (same masses and bucket
  profile), so the same issues (the pocket behind the teeth) come with them.

## 8. How to try our values

Install Mod Loader 2.4.0, copy `mods/excavator_physics` and `mods/realistic_soil` into the game's `mods` folder,
start the game. Or just copy the numbers from the tables above into your files.

Thank you for the game!
