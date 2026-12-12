# Excavator Lab test log

## 2026-12-08 — game update and pipeline check
- Steam update installed by the user, 2026-12-08 ~19:00. New exe SHA-256 180d7ec0…148423e (32,364,032 B),
  data.pack 051e4451…71ec9154325. Excavator, materials, grains, controls, rock files:
  byte-identical to the baseline. world.toml: +`free_within = 50.0`. Truck plow removed; cab curtains/nets added.
- Mod Loader 2.0.2 on this build: data overrides and site edits **work**; machine variants, catalog rows, F10
  spawner and code-mod events are **off** (log: "this dirttown.exe … is not the build the kit's engine changes are for").
- T0 (catalog variant `excavator_lab`): **not possible on this build**. Build 0.1 kept in configs/test/v0.1_catalog_variant.
- T1 (override pipeline), build 0.2: `override machines/excavator.toml -> mods/excavator_lab/... (ok)` logged
  for the excavator and each bucket attachment; excavator spawned on the new flat site "excavator_lab" shows the
  blue house. **PASS: the file override reaches the stock excavator spec.**
- Test site: `excavator_lab` (new site, flat dirt, 128 m), separate from Flower Hill / Valley / Cedar Creek saves.

## 2026-12-08 ~19:15 — measurement setup (A/B tests not started)
- In-game version string after the update: **Dirt Town 0.2.0 (8567e33bb70c)**.
- Excavator keys on this PC (in-game card): Boom J/N, Arm Shift+N/J, Bucket Shift+K/M, Swing K/M, Travel W/S, steer D/A.
- Telemetry available: machine card (range, travel speed only); pause menu shows the sim **tick** counter.
  No force, angle or load readout. Grade screen and code-mod events are off on this build; the Trainer menu key
  (Insert) cannot be sent by the remote-control tool.
- Test drive does not save state ("changes are not saved"); the site file holds only the editor recipe.
- Observed (stock physics, qualitative): house keeps swinging ~2-3 s after the swing key is released.
- Requested read access to the profile's `log` and `dumps` folders to look for telemetry: **denied by the
  permission check**; waiting for the user.

## 2026-12-08 ~19:20 — game log and dumps (user added the folders)
- `dumps\` is empty. `log\run.*.log` (9 runs) has **no per-tick arm angle, force or bucket-load telemetry**.
  The "tick N stick N at (x, z)" and "hold …" lines are the grade stakes and grade-hold, not the arm.
- Useful for Phase 7: `tick cost` (tick_ms, soil_ms, grains_ms, physics_ms, ground_ms, fps, grain count),
  `machine cost` (per-machine ms), `gpu cost` (grains_ms, scene_ms). Tick = 60 Hz. Rigid bodies: **Jolt Physics**, 5 workers.
- **Player-side hydraulics settings** (`settings.machine.toml`, in-game Settings) scale the excavator per function
  (speed, force): current values boom 0.50/1.00, stick 0.50/0.50, bucket 0.70/1.00, thumb 0.50/1.00,
  swing 0.85/0.65, swing_brake 1.00/0.5–0.95 (changed often), valve 0.80/1.00, tilt 0.80/0.80, rotate 0.80/0.80,
  tongs 0.50/1.00, tracks 0.50/0.50. The logs show these were adjusted many times (bucket force 0.50–1.05).
  Every A/B test must record these values, and they must stay fixed during a test series.

## 2026-12-08 ~19:22 — telemetry found: F8 debug dump
- Settings → **Debug overlay** on → **F8** writes `dumps\mark_<profile>-<time>_t<tick>.zip` (~0.6 MB).
  `history.txt` = per-tick record of the last 1200 ticks (20 s at 60 Hz) for every machine: body pose, per road wheel
  normal force (N), soil push force on each bucket part (P), joint angles (J), joint loads (L).
  `state.txt` = snapshot incl. `pump flow/load`, `rpm`, `engine_load`, `cut_depth`, `rams_kept`.
  Parser: `scripts/dump_metrics.py` (read only).
- Hydraulics multipliers set to 100 % (game default; reset icons disappear at 100 %). `[hydraulic_speed] excavator = 1.5`
  (joystick/keyboard lever gain, Controls page) left as is: dump shows `lever_gain 1.500`.

### T2 baseline — stock physics (Lab 0.2), multipliers 100 %, empty bucket, flat dirt, dump t32354
| Measure | Value | Spec | Note |
|---|---|---|---|
| Weight on tracks at rest | 302.6–303.5 kN = 30.9 t | `[body] mass = 31500` | |
| Boom raise, empty | 15.42 °/s steady, ~0.25 s to full speed | `boom_rate 0.269 rad/s = 15.41 °/s` | **`*_rate` = no-load joint speed, rad/s (verified)** |
| Boom hitting 65° end stop | one road wheel briefly 0 kN, front share 0.73 for ~1 tick | `boom_max_deg 65` | hard end-stop impact |
| Swing, empty | 38.75 °/s steady, ~0.25 s to full speed, ~0.25 s to stop | `slew_rate 0.676 rad/s = 38.75 °/s` | **`slew_rate` = rad/s (verified)**; very little felt inertia |
| Track load split with house at 112° | left 0.63 / right 0.37 | | weight transfer is simulated |

### T2–T4 — arm mass and swing torque (same spawn, same script: boom key 2 s, pause 1.5 s, swing key 2 s, F8)
Dumps: stock t2536, T3 t2552, T4 t2440 (20261208-1925…1928). Scored by `scripts/compare_runs.py`.

| metric | stock (0.2) | T3 boom+stick mass ×2 | T4 slew_torque ×0.4 |
|---|---|---|---|
| weight on tracks at rest (t) | 30.97 | 31.06 | 30.96 |
| boom speed (°/s) | 15.42 | 15.42 | 15.42 |
| boom time to 90 % speed (s) | 0.43 | 0.43 | 0.43 |
| boom stop time (s) | 0.27 | 0.28 | 0.22 |
| swing speed (°/s) | 38.82 | 38.82 | 38.88 |
| swing time to 90 % speed (s) | 0.25 | 0.25 | **0.45** |
| swing stop time (s) | 0.37 | 0.38 | **0.45** |
| track-load fluctuation while swinging (kN) | 10.6 | **19.3** | 4.6 |

Findings (verified):
1. `[body] mass` is the **total** machine mass. Section masses (`house_mass`, `boom_mass`, `stick_mass` …) split it, so raising
   them moves mass toward the arm without raising the machine's weight (+0.1 t for +2.2 t of arm mass).
2. Boom and swing are **speed-controlled up to a force/torque limit**: with stock forces, doubling arm mass changes neither
   speed nor acceleration. Heavier arm → bigger dynamic load swings on the tracks (+80 %).
3. `slew_torque` sets swing acceleration and braking: ×0.4 → 0.25 s to 0.45 s to full speed. Felt swing inertia is set
   mostly by this torque, not by mass, with stock values.

### T5–T7 + dig cycle (all from the same spawn on the flat dirt test site, Lab 0.2 base)
Dig script: Shift+M 1.2 s (open bucket), Shift+J 1.2 s (stick out), N 3 s (boom down into dirt), Shift+N 2.5 s (crowd),
Shift+K 1.5 s (curl), J 3 s (lift), wait, Shift+M 2 s (dump), wait, F8. Keys: J/N boom up/down, Shift+N/J stick in/out,
Shift+K/M bucket curl/dump.

New dump records decoded: `S` = soil cutting force on the bucket (N, contact points, points yielded); `C` = bucket–soil
contacts; `I` = inputs. Bucket tool line in state.txt: `cut_recent <m3> grains_recent <n> over <s>` → 1 grain ≈ 1.25 L.

| Run | Arm | Result |
|---|---|---|
| stock dig (t3325) | stock | stick crowds at **25.5 °/s (= no-load speed) while soil pushes up to 233 kN** – no slowing under load. Boom pressing down lifts ~75 kN off the tracks (front rollers carry it all). |
| T5 force ×0.4 (t3030) | boom/stick/bucket force ×0.4 | boom stops at 24.5° (cannot push into the ground, tips the machine), **stick stalls completely** (92.1→92.2° in 2.5 s). `*_force` = stall limit, verified. |
| T6 pump_power ×0.25 (t3046) | pump 40 kW | unloaded moves unchanged (57.6 / 25.6 °/s); boom pressing into soil ≈6 °/s (stock 15.4); stick crowd ≈12 → 10 °/s at peak resistance. **`pump_power` gives power-limited, load-dependent speed (verified).** Stock 161 kW never binds. |
| T7 soil weight 1.0 (t2195) + loaded F8 (t1633) | pump 40 kW | override served (log). Loaded bucket holds **230 grains ≈ 0.29 m³** after a cut of **1000 grains = 1.25 m³ → ~23 % retained**. Track-load difference loaded vs dumped was 0.1–0.25 t in every run (noise ±0.2 t): **effect of `[soil] weight` not shown yet.** |

Also seen: 2 s after dumping, 134 grains still ~2 m above ground at ~0.03 m/s next to the bucket (dirt stuck in the open
bucket, or slow falling) – to be separated in the settling tests.
Open: bucket-load measurement needs a same-pose empty reference and repeats.

### T7–T9 — what a loaded bucket weighs on the machine (2026-12-08 19:44–19:56)
Method: dig (stock arm), curl, lift, hold → **F8 (loaded)**, open bucket fully, curl back → **F8 (empty)**. Weight on the
tracks = mean of the last 40 still ticks of each dump; grains in the bucket = grains.csv rows with the bucket's container id.
`scripts/load_pair.py`. Restart of the game needed for each materials/grains change (read at start only).

| Config | grains loaded → after dump | ΔW | kg per grain that left |
|---|---|---|---|
| stock: [soil] weight 0.5, carry_share 0.5, [couple] weight 1 | 322 → 71 | 1.52 kN | 0.62 |
| [soil] weight 1.0 | 246 → 103 | 1.34 kN | 0.96 |
| carry_share 1.0 | 474 → 285 | 1.46 kN | 0.79 |
| carry_share 1.0 + [couple] weight 4.0 | 559 → 301 | 2.50 kN | 0.99 |
| same, repeat (bucket re-curled to the loaded angle) | 635 → 327 | 1.71 kN | 0.57 |

Findings:
1. **Carried dirt weighs ~0.6–1.0 kg per grain on the machine** in every config. One grain ≈ 1.25 L of cut soil (cut_recent /
   grains_recent), i.e. ≈2.0 kg at bulk_density 1600 → the machine feels roughly 30–50 % of the dirt. (Grain volume inferred.)
2. `[soil] weight`, `carry_share` and `[couple] weight` do **not** scale the felt load beyond run-to-run noise (±0.3 kg/grain,
   pose not perfectly matched). Not a lever for bucket weight – not verified as having any effect on it.
3. **`carry_share` 0.5 → 1.0 roughly doubles what the bucket keeps** (474–635 grains vs 246–322 in the same dig). Candidate for
   "bucket barely fills".
4. **Dirt sticks in the open bucket:** after opening fully for 3 s, 23–55 % of the grains are still in it (e.g. 327 of 635).
   With cohesion 4 and grain_clump on for dirt, this is the likely source of "soil hangs and falls slowly" for dirt.
5. Unexplained: weight on the tracks after a dig cycle (305–311 kN) is above the at-rest value (303.6 kN) even with the
   leftover grains counted; logged, not used in any conclusion.

### T10–T11 — dumping and settling (dump protocol: dig, lift, open bucket fully 3 s, F8 at +2 s and +7 s)
`scripts/dump_state.py`. "Loose" = grains still simulated as particles outside the bucket (not yet merged into terrain).

| Config | cut | in bucket +2 s | loose +2 s | loose +7 s |
|---|---|---|---|---|
| stock rep 1 (t2664) | 0.785 m³ / 628 | 8 | 328 (263 resting 0.58 m up) | – |
| stock rep 2 (t1990) | 0.428 m³ / 342 | 8 | 225 | – |
| T10 dirt grain_cohesion 4→1 (t1992/t2317) | 0.425 m³ / 340 | 11 | 263 | 173 (all at rest, 0.88 m up) |
| T11 eject_settle_speed 1→3 (t2374/t2701) | 2.075 m³ / 1660 | 3 | **105** | 82 |

Findings: falling itself finishes within ~2 s. Dumped dirt then **stays as a resting pile of loose grains** (0.6–0.9 m above
the terrain, ~0.01 m/s) that merges into the terrain slowly – this is the measurable "slow settling". Dirt cohesion 4→1 does
not change it. **`eject_settle_speed` 3 leaves ~6 % of the cut loose at +2 s vs 53–81 % at stock** (verified, 1 run each).
Pile shape / angle of repose after faster settling: **not measured** – needs a visual check.

## B1 — first feel build (2026-12-08 20:11), installed in mods\excavator_lab
pump_power 161000→64400, slew_torque ×0.4, boom_mass 1330→2400, stick_mass 885→1300 (machine total unchanged),
grains carry_share 0.5→1.0 (all machines), materials eject_settle_speed 1→3 (all materials). Loader: all 4 files served (ok).
Verification dig (t1810): boom pressing into soil 10.9 °/s; stick crowd through soil 14.2 °/s (stock 25.5); loaded boom lift
15.4 °/s; bucket curls fully to 119.8° and holds **478 grains**; loaded swing 0.58 s to full speed, 0.55 s to stop (stock
0.25/0.37); no instability (peak track load 442 kN at bucket breakout, stock 458 kN).

## User feel test of B1 (2026-12-08 20:20)
1. Boom/stick: "a bit heavier, not a lot, not slowed by the soil". 2. Swing: **"spot on, leave it"** → slew_torque ×0.4 locked.
3. Bucket fill: good. 4. Dumped pile: looks natural (as before). 5. Other machines: no problems.

### T12–T13 — soil resistance on the stick (standard dig, site reload only; `scripts/dig_metrics.py`)
| Run | stick crowd speed in the cut | soil force mean / peak | note |
|---|---|---|---|
| stock (t3325) | 20.9 °/s | 64 / 210 kN | |
| B1 (t1810) | 11.0 °/s | 84 / 213 kN | uniformly slower, same in or out of the soil → matches "not slowed by the soil" |
| T12 bucket sharpness 0.03→0.10, tooth_sharpness 0.01→0.05 (t1921) | 11.2 °/s | 70 / 218 kN | **no measurable effect**; reverted |
| T13 = B2: stick_force ×0.6, bucket_force ×0.75 (t1633) | 4.8 °/s avg: ~14 °/s for 7°, then **stalls in the cut** (2 s held at 99.9°) | 50 / 174 kN | bucket curl breaks out, lifts 496 grains |
B2 installed for the user's feel test.

## User feel test of B2 (20:30): soil resistance "too weak", shallow scrape easy, breaking out of a cut "feels easy".

### T14–T15 (standard deep dig; `scripts/dig_metrics.py`, contact sums from `C` records)
| Run | stick in the cut | bucket curl in the cut | other |
|---|---|---|---|
| B2 (t1633) | 4.8 °/s avg, stalls at 99.9° | 38.9 °/s | |
| T14: B2 + dirt `cut` ×2.5 (global) + bucket_force ×0.55 (t1984) | 9.8 °/s avg, stalls at 103° | 34.3 °/s | soil force and bucket–soil contact sums unchanged vs B2 → **`cut` shows no measurable effect on resistance; reverted (not shipped)** |
| T15: B2 + pump_power ×0.25 (40 kW) + bucket_force ×0.55, dirt stock (t1972) | **stalls at once in the deep bite** (91.2°) | ~53 °/s (55 kN soil push) | boom pressing into soil ~6 °/s, stops at 9.3°; loaded boom lift ~10 °/s (empty 15) |
Bucket curl through dirt is barely resisted by the soil in any config (soil push ≤ 55 kN) – breakout stays easy.
T15 installed for the user's feel test.

## User feel test of T15 (20:53): resistance "a bit too strong"; shallow scrape 6/10 ("harder but still easy");
loaded lift "a bit heavy" (real machines lift a normal full bucket near full speed); bucket breakout: "leave it how it is, make a
way to change without affecting when not digging".

### T16–T19 — pump power and bucket force (standard deep dig + free-air curl; `dig_metrics.py`)
| Run | stick in cut | curl in cut | free-air curl | loaded lift | bucket holds its load? |
|---|---|---|---|---|---|
| T16 pump ×0.3, stick ×0.6, bucket ×0.3 (t2153) | 7.2 °/s, ~10° bite then stall | 35 °/s | 59 °/s | 11–13 °/s | yes (curled to 118°, 449 grains) |
| T17 bucket ×0.15 (t1899) | 9.7 °/s | **12.6 °/s** | 59 °/s | – | **no**: sags 27°→13° in the air |
| T18 bucket ×0.22 (t1900) | 5.5 °/s | 9.5 °/s | 59 °/s | – | **no**: sags 55°→40°, spills (230 grains) |
| T19 bucket ×0.22 + hold_press ×3 (t1900) | 7.1 °/s | 9.7 °/s | – | – | **no**: same sag 52°→36° → `hold_press` is not a separate holding force |
Findings: bucket force never changes free-air speed (verified, 59 °/s in every run). One force governs curling through soil
and holding a full bucket; below ~0.3× the bucket can no longer hold a full load. **B3 = T16** chosen; installed.

## User feel test of B3 (21:11): resistance "a bit harder and it's perfect"; loaded lift "perfect"; reports soil
"gets stuck in the bucket, looks like it gets stuck on something".

### B4 = B3 + stick_force ×0.5 (only the stick; boom lift unchanged)
| Run | stick in cut | curl in cut | loaded → left in bucket +2 s after fully open | loose grains outside at +2 s |
|---|---|---|---|---|
| B3 deep dig (t2153) | 7.2 °/s | 35 °/s | – | – |
| B4 deep dig (t1685/t2043) | 3.2 °/s (stalls sooner) | 40 °/s | 109 → 0 | – |
| B4 shallower dig (t1685/t2044) | – | – | 187 → **0** | **0** |
Stuck dirt **not reproduced** by the scripted dump (bucket emptied completely, everything settled within 2 s). The 327/635
left in the bucket earlier came from the exaggerated T9 probe ([couple] weight 4), not from any user build.
Next: user presses F8 the moment soil looks stuck, so the dump shows exactly where the grains are.

## User report (21:21): soil stays "inside the bucket near its teeth", "feels like it has gravity or something resisting". F8 dump t7776.
User dump t7776: bucket fully open (-40°), stick 162°, gravity in the bucket frame 0.99 toward the lip; **322 grains resting in
the bucket, 308 of them in state 4 (asleep)**, ≤0.08 m/s, 0.9–1.4 m above ground. (Dump t12045 has a planing bucket fitted.)
Cause: grains fell asleep in the bucket (sleep_ticks 4) and were not woken while the bucket tipped further. `scripts/bucket_grains.py`.

### T20–T21 — slow steep dump (stick folded in, bucket tipped in 0.5 s pulses, F8 3 s after fully open)
| Build | grains left at the bucket | asleep | grains_ms mean / p95 | tick_ms mean / p95 |
|---|---|---|---|---|
| B4 (t2395) | 21 | 9 | 0.53 / 0.92 | 3.58 / 5.07 |
| T20: sleep_wake 2→0.5, sleep_ticks 4→20 (t2848) | 12 | 3 | 0.45 / 0.91 | 3.25 / 5.05 |
| T21: T20 + dirt grain_cohesion 4→2 (t2819) | **1** | 1 | – | – |
One run each (noisy), but a consistent trend. No performance cost seen. **B5** = B4 + T20 + T21, installed for the user.
Note: cohesion 2 changes how dirt clumps everywhere – pile look must be re-checked by the user.

## User feedback on B5 (21:40): 1. soil "slides out really slowly"; 2. digging right; 3. piles look natural; 4. dirt "not runny enough".
New script `scripts/bucket_slope.py`: floor slope of the bucket (from `[bucket] profile`) under each resting grain, relative to gravity.
Finding: leftover grains sit ~0.05–0.2 m above the shell on 45–65° floor, steeper than dirt's friction angle, so friction alone
should not hold them. `sleep_ticks` 6000 (T23) and `friction_anchor` 0 (T24) did NOT change it.

### T22–T26 — same dig, stick folded, bucket tipped 1.5 s + 1.5 s, then fully open (F8 at each step). One run each.
| Build | loaded | in bucket ~2.5 s into dump | left after full open |
|---|---|---|---|
| T22: dirt friction 0.7 / dyn 0.56 / rolling 0.7 / cohesion 1, sleep_ticks 120 | 145 | 56 (39%) | – (bucket only reached -26°) |
| T23: T22 + sleep_ticks 6000 | 211 | 98 (46%) | 45 (21%) |
| T24: T22 + friction_anchor 0, sleep_ticks 20 | ~210 | 75 | 35 (17%) |
| T25: T22 + carry_share 0.5 | 107 | 19 (18%) | 19 (18%) |
| **T26: T22 + [load] over_tilt_deg 45→15, carry_share 1.0** | 172 | **23 (13%)** | **18 (10%)** |
`[load] over_tilt_deg` is the clearest lever for how soon the load lets go of a tipping bucket. Frame cost unchanged (grains_ms ≈0.45).
Not effective: friction_anchor, sleep_ticks above 20. Residual ~10% resting on the steep floor near the lip is an engine limit for now.
**B6** = B5 excavator + T26 grains + T22 materials, installed for the user.

## User feedback on B6 (22:07): 1. slides out right; 2. piles good, dirt runny enough; 3. "remove the angle completely";
"we don't have any counterweight or feel any".
Cause of the missing counterweight: B1 put 1,485 kg more into the boom and stick while the machine total stays 31,500 kg,
which moved the balance toward the bucket. The game has no counterweight key; the house's mass centre (`house_com`) is the lever.

### T27 — house_com z -1.5066 → -2.0 (0.49 m toward the tail), slew_torque 149583 → 164500 (x1.1, keeps the approved swing),
### [load] over_tilt_deg 15 → 0. `scripts/balance.py`: track load per road wheel (0 = tail end, 6 = boom end of each track).
| Pose | B6 tail-end / boom-end wheel (kN) | T27 tail-end / boom-end wheel (kN) |
|---|---|---|
| Rest, arm tucked | 21.8 / 20.4 (even) | **27.1 / 15.1** (sits on its tail, like a real machine) |
| Empty arm at full reach | tail share 0.37 | tail share 0.44 |
| Loaded, full reach, boom low | 13.8 / 64.0 | **26.5 / 63.2** (pivots on the front idler, tail stays down) |
| Loaded, full reach, swung 106° to the side | – | one track carries 70%, middle wheels unloaded (less stable over the side, as real) |
Load still held through the swing with over_tilt_deg 0 (track load +9.6 kN loaded, +10.6 kN after the swing).
**B7** = T27 + B6 materials, installed for the user.

## User feedback on B7 (22:21): counterweight "too little, doesn't feel like it changed"; swing right; dirt right, no spill.
### T28 — house_com z -2.0 → -2.4 (0.89 m behind stock), slew_torque 164500 → 181000 (x1.21 of B4, keeps the swing),
### [body] ground_hold 2.0 → 1.0 (tracks held to the ground less). Same balance test as T27.
| Pose | T27 tail pair / boom-end pair (kN) | T28 tail pair / boom-end pair (kN) |
|---|---|---|
| Rest, arm tucked | 55.5 / 31.3 | **64.1 / 22.6** |
| Loaded, full reach | 43.4 / 156.2 (tail swings 27–79 over 4 s) | **70.1 / 161.5** (tail swings 44–111) |
| Loaded, swung 107° | 82.4 / 106.6 | 100.5 / 132.4 |
The machine stays a rigid body on its rollers: the load moves to the end rollers but nothing compresses, so the counterweight
shows in balance and stability, not in visible rocking (unless it actually tips). **B8** = T28, installed for the user.

## User feedback on B8 (22:27): heavier at the back now, but "want it lighter so it tips a bit when there's weight"; pry test lifts
the front and rocks back; swing right.
### T29–T31 — counterweight lighter, tracks held less. Same balance test (one run each). Tail pair = road wheels 0+7 (kN).
| Build | house_com z / ground_hold | rest tail / boom end | loaded reach: tail now (min–max over 4 s) | tail ever < 5 kN |
|---|---|---|---|---|
| T28 (B8) | -2.40 / 1.0 | 64.1 / 22.6 | 70.1 (43.7–110.9) | no |
| T29 | -1.90 / 1.0 | 53.3 / 33.5 | 37.5 (19.8–77.3) | no |
| **T30** | **-1.75 / 0.5** | 50.1 / 36.7 | **22.6 (11.6–58.5)** | no |
| T31 | -1.62 / 0.25 | 47.3 / 39.6 | 52.7 (37.9–93.2) – bucket likely on the pile, front pair 206 kN | no |
Finding: the tail never leaves the ground in any build. The load the engine lets the bucket put on the arm is only ~30–50%
of the soil's mass (measured earlier, no key changes it), about 1 t felt for a full bucket – not enough to lift the tail of a
31.5 t machine that still sits on its tail at rest. Tipping with a load would need a machine that is nose-heavy at rest.
**B9** = T30 (tail goes lightest under load while still sitting on its tail at rest), installed for the user.

## User feedback on B9 (22:35): counterweight "perfect"; yes to making it tip a bit with a load; "find out how to make the dirt
runny and not get stuck in the bucket".
### Stuck dirt — root cause found. Same slow-dump test, F8 2 s after the bucket is fully open (one run each).
| Build | change | left in bucket | note |
|---|---|---|---|
| T32 | dirt grain_clump false (+ bucket 1300 kg) | 157 | heavier bucket stalled at -7°, could not open – reverted |
| T33 | dirt grain_clump false | 37 of 152 | no better than with clumps (18 of 172) – reverted |
| T34 | probe: dirt friction 0.3 / rolling 0.3 / cohesion 0 | 22 of 71 | still stuck – **not friction** |
| T35 | grains sleep_move 0 | 84 of 165 | load no longer "carried", worse – reverted |
| **T36** | **bucket_min_deg -40 → -60** | **0 of 119** | bucket empties completely |
`bucket_slope.py` / positions: in every run the leftover sat in one band 0.1–0.4 m behind the cutting edge, across the full width,
whatever the friction. At the stock fully-open angle (-40°) the floor just behind the lip still forms a pocket, so that soil can't
leave. Opening the bucket 20° further tips the pocket out. Frame cost unchanged (grains_ms 0.44).
### Tipping under load (T33 house_com -1.22, i.e. 0.29 m toward the boom; slew_torque 145000; ground_hold 0.5)
| Pose | tail pair / boom-end pair (kN) | tail lifts (< 5 kN) |
|---|---|---|
| Rest | 38.7 / 48.3 (slightly nose-heavy) | – |
| Full bucket, full reach, boom up | 28.2 / 151.9 (min 13.9) | no |
| Full bucket, full reach, boom low | 23.9 / 152.9 (min 0.0) | **yes, briefly (14 of 240 ticks)** |
(T32 got the same with a 1300 kg bucket, but the bucket then could not open under load.)
**B10** = T36 machine (T33 balance + -60° dump) + B9 grains + B9 materials (clumps on), installed for the user.
Not yet checked: how the bucket linkage looks at -60° (camera could not be turned in the test).

## User feedback on B10 (23:03): 1. soil still stuck; wants soil to move with the machine's motion ("if I swing it back fast …
the soil didn't move"); 2. tipping perfect; 3. "turn [the -60° dump angle] back, it still doesn't work"; 4. swing fine.
Test "L/S/E": load, swing 1.5 s one way then 0.6 s hard the other way (F8 right after), then stick out and open fully.
| Build | grains loaded | soil shift across the bucket in the swing | asleep right after the swing | left after a stick-out dump |
|---|---|---|---|---|
| B10 (carry_share 1.0, sleep_wake 0.5, -60°) | 140 | 0.21 m | 39 | 0 |
| T37 (carry_share 0.5, sleep_wake 0.1, -40°) | 66 | 0.28 m | 7 | 0 |
T37 lets the soil move a little more but halves what the bucket keeps – not taken. In both builds a stick-out dump empties the
bucket completely; the leftover only shows with the stick folded in (as in the user's dump t17196, screenshot: clods resting
just behind the teeth). The user's own stuck case under B10 has no dump yet.
**B11** = B10 with bucket_min_deg back to stock -40 (user's request); grains/materials as B10.

## User feedback on B11 (23:33): stuck soil happens with the stick folded in; wants the soil to move with the machine (inertia).
### User dump t80058 (B11, folded stick): the fitted attachment is the **planing bucket** (delivered_planing_bucket), not the
standard bucket. Stick 165° (fully folded), bucket at its -40° stop, gravity in the bucket frame (0.01, -0.01, 1.00) – the
bucket points straight down. 1,102 dirt grains around it, 830 of them awake, max 0.23 m/s, reaching from inside the bucket
down past the lip toward the ground (bucket ~1.1 m above grade). Reading: the dumped soil piled up under the bucket and the
load is sitting on that pile – nothing in the bucket is holding it. Lifting the boom or swinging clear should let it fall.
### T38 — carried soil vs inertia. Same L/S test (load, swing 1.5 s, reverse hard 0.6 s, F8 right after).
| grains.toml | grains kept in the bucket | soil shift across the bucket in the swing |
|---|---|---|
| carry_share 1.0 (B11) | 140 | 0.21 m |
| carry_share 0.5 (T37) | 66 | 0.28 m |
| carry_speed 1.5 → 0.3 (T38a) | 37 | 0.19 m |
| carry_share 0.0 (T38b) | 18 | 0.38 m |
Finding: the engine keeps soil in a moving bucket by "carrying" it with the bucket. With less carrying the soil does move more
on a swing, but it no longer stays in the bucket at all (18 grains at 0) – contact alone can't hold it. Full soil inertia is not
reachable with data settings; it would need a native code change (loader 2.0.2 code mods are off on this game build).
B11 grains restored.

## User request (23:45): "look for any delayed soil moving, make the soil runny as possible so it feels like in real life".
### Everything that holds soil back or delays its movement (all real keys of this build, served by the loader):
| Where | Key (stock → mod) | What it delays |
|---|---|---|
| grains.toml | sleep_wake 2.0 → 0.5, sleep_ticks 4 → 20 (B5) | grains freezing in place ("asleep") |
| grains.toml | [load] over_tilt_deg 45 → 0 (B7) | load held in the bucket until it tips past an angle |
| grains.toml | carry_share 1.0 (B1) | soil riding rigidly with the bucket – needed, see T38 |
| materials.toml | eject_settle_speed 1 → 3 (B1) | loose dumped grains merging into the ground |
| materials.toml (dirt) | repose_deg **50 → 38**, cohesion **1.2 → 0.4**, rate **1 → 2** (T39) | how steep ground piles stand and how fast they slump |
| materials.toml (dirt) | grain_friction 0.85→**0.6**, dynamic 0.68→**0.45**, rolling 1.11→**0.5**, grain_cohesion 4→**0.5** | loose grains sliding/rolling |
| world.toml [ground] | flow_k **0.2 → 0.5** (T39) | speed at which ground slopes relax toward the repose angle |
Loose grains of a dump are all merged into the ground within 6 s in both B11 and T39; after that the pile shape is the
ground's slump (repose_deg + flow_k), which is why T39 targets those. Stock dirt stands at 50°, steeper than loose dug
earth (~35–40°).
### T39 measured against B11 (same dig and side dump)
| | grains in the bucket | loose 1 s after dump: spread / height | tick_ms mean/p95 | grains_ms | soil_ms |
|---|---|---|---|---|---|
| B11 | 146 | 0.33 m / 0.44 m | 3.41 / 5.14 | 0.46 | 0.50 |
| T39 | 143 | 0.39 m / 0.59 m | 3.18 / 5.10 | 0.40 | 0.49 |
Bucket fill unchanged, no extra cost. modloader.log: world.toml, materials.toml, grains.toml, excavator.toml all "(ok)".
**B12** = B11 + T39 (materials + world.toml), installed. Pile look/slump left to the user's eye (no ground-height export in dumps).

## User feedback on B12 (00:07): piles perfect; digging same; "at the end of the dump … the last bit of soil detaches weirdly
off the bucket close to the teeth, like it was stuck … like ripping off a sticker slowly".
New scripts: `pour_trace.py` (per-tick soil push on the bucket from history.txt), `pour_frames.py` (soil in the bucket by
band – back / middle / teeth – and state, per dump).
- Push trace (B12, stick-out side dump): the soil presses on the bucket at a steady ~7 kN all the way to -39°, then drops to 0
  within 0.1 s at the -40° stop. With carry_share 0.5 (T37) the trace looks the same, so the push record follows the bucket's
  motion, not the soil sliding – it does not show the "sticker".
- T40 (over_tilt_deg 0 → 5): same trace and same end; no effect – reverted.
- Pour frames (B12): at 27° almost all soil sits at the teeth moving ~2 m/s; at full open the last ~15 grains are still on the
  floor, sliding at only 0.4–0.6 m/s – that slow last slide is the "peel".
- **T41**: dirt grain_friction 0.6→0.45, dynamic 0.45→0.35, rolling 0.5→0.35 so the last soil slides off the steel sooner.
  One run; the band counts at full open mix falling soil with the pile below, so the gain is not cleanly measurable –
  user to judge. **B13** = B12 + T41 materials, installed.

## 2026-12-09 – Loader 2.3.0 installed; Discord item 1: "tracks turn instead of the cab when dragging material sideways"
Loader 2.3.0 serves all four excavator_lab files on game 0.2.0 6567e33bb70c (modloader.log "(ok)" for materials, world,
grains, machines/excavator.toml). New scripts: `side_scrape.py` (undercarriage yaw vs slew per tick), `side_lift.py` (load per
track; ticks with a whole track off the ground).
- Free-play drag (B13): house swung 25°, tracks turned 13°. Track loads showed **one whole track (wheels 0-6) at 0 kN the whole
  time**: the boom pushing down at the side had pried that track off the ground, so the machine pivoted on the other track.
- Shallow drags from a fresh spawn (B13 and T42) mostly stalled the swing outright (bucket held by the soil, tracks 0°).
- Repeatable "pry + swing": swing 90°, boom down 6 s at the side, then swing 3 s.
| Build | change | side track lifted | tracks turned / house swung |
|---|---|---|---|
| B13 | ground_hold 0.5 | 197/300 ticks | – (pry only) |
| T42 | ground_hold 2.0 (stock) | 199/300 ticks | 9.5° / 40° |
| T43 | T42 + tracks lateral_friction 0.85→1.3 | 300/300 | 7.3° / 33° (pivot-steer 25.8°/s vs ~27°/s) |
| T44 | T42 + house_com -1.75 (B9 balance) | 300/300 | 32.5° / 80° (boom pushed deeper, -38.7°) |
Finding: ground_hold does not change track lifting (B13 = T42); our ground_hold change is not the cause. Sideways track friction
helps only a little. Whenever the boom pries one track up, a swing pivots the machine on the other track – in every version,
which is also what a real excavator does when lifted on its bucket. No setting tested stops it; B13 kept (machine file restored).
"Barely scratching" with no boom-down pressure did not turn the tracks in any run.

## Discord item 2 — progressive digging resistance (2026-12-09, 18:47–18:54)
Protocol (deep cut): fresh test drive, bucket open 1.2 s, stick out 1.2 s, boom down 3 s, crowd (stick in) 5 s, F8. `scripts/breakout.py`.
| Run | contact | soil force mean / peak | peak/mean | collapses >50 % in 0.1 s | largest 0.1 s drop | stick moved |
|---|---|---|---|---|---|---|
| B13 (t1306) | 7.7 s | 76.1 / 126.8 kN | 1.7 | **0** | 54 kN | −6.1° |
| T45: grains `[yield] over` 2.5→1.5, `rate` 4→2 (t1696) | 7.7 s | 73.0 / 141.0 kN | 1.9 | **3** | 62 kN | −6.0° |
The stall in both runs is not intact ground holding: the bucket had cut ~0.55–0.57 m³ (437–455 grains) and was
pushing a heap of loose spoil in front of it (bucket tool `cover` 138–159 grains). A real full bucket pushed further
stalls the same way; the operator curls. B13 already rises and holds force with no spike-then-collapse; T45 made it
spikier (higher peak, 3 sudden collapses). **T45 rejected; B13 grains restored in the game.** One run each.
Earlier T14 showed dirt `cut` ×2.5 has no measurable effect on resistance, so it was not retried.

## Option 4 / breakthrough code mod (2026-12-09 19:45–20:00), deep-cut protocol, one run each
| Run | what | soil force mean/peak | stick moved | ground taken by the mod |
|---|---|---|---|---|
| B13 (t1306) | baseline | 76.1 / 126.8 kN | −6.1° | – |
| BT1 (t1740) | mod v0.1: lower ground at the teeth while force > 30 kN and teeth stalled (no key gate) | 71.0 / 155.3 | −5.8° | 0.35 m³, kept going after the keys were let go (fixed in v0.2) |
| BT2 (t1704) | v0.2: only while Shift+N / Shift+K is held; cuts 0–0.4 m ahead of the teeth | 72.2 / 136.4 | −6.4° | 0.31 m³, no effect on the stall |
| BT3 (t1707) | v0.3: lowers the ground under each heavily loaded bucket contact | 74.6 / 173.6 | −7.3° | 0 m³ (the loaded contacts are on the game's "field" layer, above the edited ground cells) |
| T46 (t1527) | data: dirt bearing 410000→205000, bearing_gain 200000→100000 (mod off) | 77.3 / 136.0 | −6.5° | – |
Findings: in this deep bite the load sits on the bucket's underside/heel (contact at 91.3 m, 1.2 m behind the teeth, normal
up), not on the teeth; the stall force (~73–77 kN) stays the same whatever the soil settings, i.e. the stick is at its
hydraulic limit while none of the ~55–61 soil contact points yield. Lowering the ground cells (game get/set cell,
verified working: cell layer sum = world height) does not free it. Mod left installed with strength = 0 (inactive);
dirt materials back to B13.

## B15 (2026-12-10), installed, NOT tested by me — the user tests
User feedback on B14: full bucket too heavy / boom too slow; dirt digs too easily since it was made runnier; lag with
many soil grains ("make it load up faster").
- pump_power x0.3 -> x0.5 of stock (48300 -> 80500), stock excavator and Pelle 335F.
- dirt ground cohesion 0.4 -> 0.8 (stock 1.2); repose 38, slump rate 2 and grain friction kept.
- grains: sleep_wake 0.5 -> 1.0 (stock 2.0), sleep_ticks 20 -> 8 (stock 4): fewer grains kept awake.
- grains [deposit] still_m 0.02 -> 0.04, still_s 0.1 -> 0.05: settled grains join the ground sooner.
Rollback: builds/B14_compat/mod.toml.
User verdict B15 (2026-12-10 20:35): 1 arm speed with full bucket good; 2 still digs really easy ("crank it a lot");
3 lag fixed; 4 dumping good.

## B16 (2026-12-10), installed, user tests
B15 + intact dirt much harder to dig: cohesion 0.8 -> 2.4 (stock 1.2), cut 100000 -> 300000, tensile 25000 -> 75000,
shear_friction 1.0 -> 1.6. Loose-soil (grain) settings unchanged, so dumping and pouring should stay the same.
Rollback: builds/B15_compat/mod.toml.
User verdict B16 (20:43): still too easy, "CRANK IT AGAIN"; piles okay.

## B17 (2026-12-10), installed, user tests
Intact dirt: cohesion 5.0 (B16 2.4), cut 800000 (x8 stock), tensile 200000 (x8), shear_friction 2.5. Rollback: B16_compat.
User verdict B17 (20:47): "really hard now, like too hard". User made F8 dumps (not analysed yet).

## B18 (2026-12-10), installed, user tests
Between B16 and B17: cohesion 3.5, cut 500000 (x5), tensile 125000 (x5), shear_friction 2.0. Rollback: B16/B17_compat.
User verdict B18 (20:54): digging hardness right, "leave it like that". New issue: tiltrotator + planing bucket rotated
to the right and digging: almost gets stuck.

## B19 (2026-12-10), installed, user tests
B18 + machines/planing_bucket.toml sharpness 0.02 -> 0.008 (edge cuts more easily). Meaning of `sharpness` not proven
(lower assumed sharper: teeth 0.01 < digging bucket 0.03). Rollback: B18_compat.
User verdict B19 (21:03): "its just the ground is too hard".

## B20 (2026-12-10), installed, user tests
Dirt between B16 and B18: cohesion 2.9, cut 400000 (x4), tensile 100000 (x4), shear_friction 1.8. Planing bucket
sharpness 0.008 kept from B19. Rollback: B18/B19_compat.
User verdict B20 (21:12): fast digging stalls - feels realistic, "dont change anything". B20 = reference build.

## B21 (2026-12-10), installed, user tests
B20 + machine feel (stock excavator and Pelle 335F): load_rpm 400 -> 600 (engine lugs under load), rise_s 0.15 -> 0.3,
pump_s 0.15 -> 0.3 (heavier lever response), relief_load 2.0 -> 1.4 (relief opens sooner, stock excavator only: the 335F
file has no relief_load), slew_brake 2000000 -> 600000 (swing coasts). Soil unchanged. Rollback: B20_compat.
Not done (user): other soils (next day), shared pump flow.
User verdict B21 (21:29): "leave it like that". New issue: the dozer can't push the soil, really hard.

## B22 (2026-12-10), installed, user tests
B21 + dozer blade sharpness 0.02 -> 0.008 (machines/dozer.toml; also dozer_d6xe.toml for the Cat D6XE mod, public
branch only). Cause: the B20 dirt is ~2.4-4x stock strength; the blade was cutting into it. Rollback: B21_compat.
User verdict B22 (21:33): sharper dozer blade "didn't do anything" -> reverted to B21 (installed again).

## One-setting-at-a-time hunt (user chose approach 2, 2026-12-10 21:35; user tests by feel)
Base B21 with dirt at B15 softness (cohesion 0.8, cut 100000, tensile 25000, shear_friction 1.0) except ONE setting at
its B20/B21 value. Built: B21A cut 400000 / B21B tensile 100000 / B21C shear_friction 1.8 / B21D cohesion 2.9.
Each: excavator digging (hard / easy?) and dozer pushing (ok / stuck?). B21A installed first.
B21A (cut 400000 only), user: excavator digging bucket really easy; dozer hard. => `cut` hits the dozer, not the
excavator: keep cut soft (stock 100000). B21B installed.
User skipped the remaining rounds ("set estimated balanced numbers").

## B23 (2026-12-10), installed, user tests
B21 with dirt: cut 100000 (stock; jams the dozer per B21A), tensile 100000 (x4, kept), cohesion 2.4, shear_friction 1.6.
Rollback: B21_compat. Single-setting variants B21B-D kept in builds/ if needed.
User verdict B23 (21:48): dozer fine again; excavator digs easy.

## B24 (2026-12-10), installed, user tests
B23 + tensile 100000 -> 250000 (x10 stock). Others: cut 100000, cohesion 2.4, shear_friction 1.6. Rollback: B23_compat.
User verdict B24 (21:55): change only the excavator; "B20 IS MINT for excavator".

## B25 (2026-12-10), installed, user tests
Dirt back to B23 (dozer confirmed fine: cut 100000, tensile 100000, cohesion 2.4, shear_friction 1.6).
Excavator only (stock + Pelle 335F): stick_force x0.5 -> x0.33 (32224), bucket_force x0.3 -> x0.2 (38340).
Pump, boom force, B21 feel settings unchanged. Rollback: B23/B21_compat.
User (22:00): "create a mod or a dll, literally anything that works, the soil settings apply to excavators only".

## B26 = physics pack B23 + code mod soil_by_machine 0.1 (installed, user tests)
Pack back to B23 (excavator forces x0.5/x0.3 as in B20/B21; dirt 2.4/100000/1.6/100000 for everyone).
soil_by_machine.dll: finds the parsed dirt record(s) in game memory (bearing 410000 at +0xC8, bearing_gain 200000 at
+0xD8, bulk 1600 at +0xC0, repose 38 at +0xA8; offsets from the materials parser game+0x557130, this build only) and,
while the controlled machine is an excavator, writes the B20 dirt (cohesion 2.9 +0xB0, cut 400000 +0xDC,
shear_friction 1.8 +0x104, tensile 100000 +0x118); back to B23 otherwise. Values in mod_configs\soil_by_machine.ini.
Unproven: whether the soil code reads this record live (it could copy it at site load). Check the log for "scan:".
22:05: user reported an "outdated" warning. Cause: the user switched Steam to the PUBLIC branch (game 0.1.0
9b728dc85f75, Steam build 27184849); soil_by_machine 0.1 / soil_breakthrough / soil_probe were made for 6567e33bb70c
and were not loaded. Also on public one pack edit was skipped (public excavator.toml has no relief_load), which took
rise_s / pump_power / pump_s with it.
Fixes:
- Pack B26: edits regenerated from the public files (load_rpm, rise_s, pump_power, pump_s, slew_brake... apply on
  both builds; relief_load is its own edit, staging only). Dirt B23. Checked against both builds' vanilla files.
- soil_by_machine 0.2: runs on 9b728dc85f75 and 6567e33bb70c (dirt record offsets read from both builds' materials
  parsers: identical, repose +0xA8 ... tensile +0x118); excavator found by machine name ("excavator*", "pelle*"), so
  it also covers the Pelle 335F. Not yet run in game.
User (22:12-22:18): soil_by_machine + B26 "things are good now. fixed." (excavator B20 feel, dozer fine).
soil_probe and soil_breakthrough switched off (enabled = false), not updated: diagnostic / no effect.
New issue (screenshot): soil visible through the planing bucket's floor / side plates.

## B27 (2026-12-10), installed, user tests
B26 + planing bucket collision plates 7 cm thick (floor/back plates half-thickness 0.015-0.024 -> 0.035; side plates
half 0.0169 -> 0.035, moved out so the inner face stays at load width 1.0961) + grains wall_correction 0.10 -> 0.20
(all machines). Rollback: B26_compat.
User verdict B27 (22:26): soil still visible through the planing bucket ("forget it for now").

## B28 (2026-12-10), installed, user tests
B27 + planing bucket sharpness 0.008 -> 0.003 (stock 0.02). Rollback: B27_compat.
User verdict B28 (22:33): sharper planing bucket "didn't help" -> separate softer dirt for the planing bucket:
B20 except a lower cut.

## soil_by_machine 0.3 (installed with pack B28, user tests)
Third mode: excavator with the planing bucket on -> dirt cohesion 2.9, cut 250000 (user, 22:35; B20 400000), shear 1.8, tensile
100000. Planing bucket found by looking through the excavator object for pointers to other machine objects (vtable in
the exe, name {ptr +0x08, len +0x10}) whose name contains "planing" - unproven: the attached bucket may not carry that
name. The log line "driving ... (tool ...)" shows what it found. Settings "planing ..." in the ini.
planing cut -> 320000 (user, 22:38), via mod_configs\soil_by_machine.ini
User (22:50): soil sticking in the bucket after the dump "is killing me"; wants the whole load to drop at once.

## B29 (2026-12-10), installed with soil_by_machine 0.3, user tests
B28 + loose dirt (grains): grain_cohesion 0.5 -> 0.0, grain_friction 0.45 -> 0.25, dynamic 0.35 -> 0.18,
grain_rolling 0.35 -> 0.2; grains sleep_wake 1.0 -> 0.5 (sleep_ticks 8, deposit settings kept for lag).
Intact-dirt numbers and soil_by_machine unchanged. Risk: lag back (sleep_wake), piles flatter. Rollback: B28_compat.
User verdict B29 (22:57): doesn't like it -> reverted to B28. Soil still hangs; user made 3 F8 dumps (22:53:32-43).
Dumps: soil left in the tipped planing bucket (pitch -20, delivered_planing_bucket) = 273 grains within 2 m, of which
227 ASLEEP (state 4), 31 carried (8), 8 state 6, 7 state 2; all near_tool, speeds ~0. => it is the sleep system,
not friction/cohesion (why every friction change failed).

## B30 (2026-12-10), installed, user tests
B28 + grains sleep_move 1.0 -> 0.3 (stock 1.0): grains must be really still before they sleep. Lag risk.
Rollback: B28_compat.
User (23:04): settling takes long and looks grain by grain - wants it in groups; NO release angle. B30 dropped.

## B31 (2026-12-10), installed, user tests
B28 (sleep_move 1.0 stock) + grains sleep_ticks 8 -> 4 (stock), [deposit] still_m 0.04 -> 0.06, max_per_cell
4 -> 16. Meaning of max_per_cell guessed (grains a ground cell takes in per step). Rollback: B28_compat.

## B32 (2026-12-10 23:08), installed: B31 with [deposit] max_per_cell 64, still_m 0.10 (user values). Rollback: B31_compat.
User (23:15): max_per_cell 128; after dumping into the dumper the soil "didn't go to sleep"; 2 dumps (23:11, 23:13).
Dump 23:13: 10163 grains in the hauler bed (container 1, payload 10159 kg = ~1 kg/grain): 7820 state 5, 2130 state 4,
all speed <= 0.1 (median 0). They are at rest; soil in a truck bed stays as particles (no ground cells to merge into),
which the deposit settings cannot change. 10k particles in the bed is a lag source.
## B33 (2026-12-10), installed: B32 with max_per_cell 128 (user). Rollback: B32_compat.
User (23:18): particles staying in the truck bed cause big FPS drops - wants a mod fix.
No grain-size key exists (grains.toml keys from the exe: substeps ... clump_min), no setting turns bed soil into a block.
## B34 (2026-12-10), installed: B33 + grains substeps 8 -> 6, bonded_substeps 8 -> 6, iterations 4 -> 3 (solver cost
~ -1/3). Risk: bouncier piles, more leaking. Rollback: B33_compat.

## B35 (2026-12-10 23:25), installed: B34 with max_per_cell 256 (user). Rollback: B34_compat.
User (23:30): found it - on the planing bucket the soil gets stuck on the white cutting blade.
Planing bucket shell entry 12 (the lip/blade plate, angle 76.4) is half-width 1.1865 vs the bucket's 1.13: it sticks
out 5.6 cm past each side plate (B27 also thickened it to 0.035): a ledge outside the bucket - matches the screenshot
(soil at the lower corners).
## B36 (2026-12-10), installed: blade plate half-width 1.1865 -> 1.13, thickness back to stock 0.0226. Rollback: B35.
User (23:41): same on the digging bucket - the teeth are the problem.
Digging bucket teeth do not stick out past the sides (5 teeth, pitch 0.2712: outer edge 0.57 m < half width 0.70).
## B37 (2026-12-10), installed: tooth_thickness 0.0339 -> 0.02, tooth_bevel 0.10 -> 0.30 (stock excavator and Pelle
335F). Meaning of tooth_bevel assumed (taper of the tooth). Rollback: B36_compat.
B37 first version crashed loading a site: game fatal "a bevelled tool part wants ... its bevel inside its length, got
sharpness 0.01, off ground 0, bevel 0.3 of 0.226" -> tooth_bevel is a LENGTH in m (< tooth_length 0.226).
B37.1 installed: tooth_bevel 0.18 (tooth_thickness 0.02 kept).
B37.1 user verdict (2026-12-11 00:06): "tested b37 and works fine". KEEP. Map loads, teeth 0.02 thick / bevel 0.18.
Open lead: grains hull plane table full at hull ~101 (logged since 12-04) -> later hulls collide as bounding boxes; possible cause of hanging soil. Not acted on.

## 2026-12-11 — arm_cushion 0.1 (new code mod, installed, UNTESTED)
Cylinder end cushioning. Found in the public exe (9b728dc85f75): excavator arm step game+0x1C5A70 (called from vtable
slot 3 game+0x1D9DF0); machine+0xE18 -> parsed spec (boom_rate +0x500, stick_rate +0x50C, bucket_rate +0x518, read every
step; limits deg at +0x4F8/0x4FC, 0x504/0x508, 0x510/0x514); joint angles (rad) machine+0x1028/0x102C/0x1030.
Mod scales the rate down near the end the joint is moving toward (smoothstep, defaults 8/8/10 deg, 30% at the end),
restores on leaving. Self-checks: vtable slot 3, spec sanity, angles inside limits -> else logs and turns off.

## 2026-12-11 07:36 — game updated to 0.2.0 5c25db8fe242 (public, Steam build 27290801); Mod Loader 2.4.0 installed
Loader 2.3.0 on 5c25: site edits (B37) apply, code mods + events off ("not the build the loader's engine changes are
for"). arm_cushion and soil_by_machine refused ("made for 9b728dc85f75"). 2.3.0 version.dll backed up to
backups\mod_loader_2.3.0\. 2.4.0 readme names 9b728dc85f75 / 48a77946f76f / 6567e33bb70c / d688fe6ae923, not 5c25:
check modloader.log after first start.
07:40 — Loader 2.4.0 DOES support 5c25db8fe242 ("light hooks in (tick frame spawner)"); both DLLs loaded "on trial" but
switched themselves off (own game check). Ported:
- arm_cushion 0.2: 5c25 offsets: arm step game+0x25ED70 via vtable slot 3 game+0x273050 (vtable game+0x1DC4EC0);
  machine+0x1040 spec, +0xFCD tilt flag, angles +0x1268/0x126C/0x1270; spec boom_length +0x880 (all arm fields +0x390
  vs 9b72); no tiltrotator curl cap in the arm step. Stronger per user ("can't feel any difference"): 15/15/20 deg,
  15% speed at the end (ini updated too).
- soil_by_machine 0.4: 5c25 allowed; materials parser game+0x5C2xxx, dirt fields same distances (repose..tensile).
07:51 — arm_cushion 0.2 CONFIRMED RUNNING on 5c25 (log: "excavator": boom 39.8 (-45..65) stick 94.4 (35..165) bucket -29.1
(-40..120), speeds 0.269 0.448 1.005). soil_by_machine 0.4 running (planing bucket mode seen). User: find a balance
between 8/8/10 @0.30 and 15/15/20 @0.15 -> ini set to 11/11/15 @0.20. Realism note: real end cushions act over
~25-50 mm of a ~1.3 m stroke (~3-6 deg of joint travel) and slow hard; ours is longer/softer so it can be felt.
08:10 — arm_cushion 0.3 (user: "closer to real life"): 5/5/6 deg, 15% at the stop, cubic curve (sharp bite at entry,
then creep) instead of smoothstep. 0.2 source kept as cush_v02.c.

## 2026-12-11 08:20 — Long Reach Excavator (format 2, AppData mods\long_reach_excavator, item pelle_longue) installed by user
- soil_by_machine 0.5: "excavator names" setting (comma list, name contains any; default "excavator, pelle" -> pelle_longue
  already matches).
- arm_cushion 0.4: format-2 READ-ONLY probe (5c25). RE so far: Luau machine table reg game+0x1C09Cxx (joint fn
  game+0x398780, ram game+0x398300, ask game+0x397950). Script iface vtable game+0x1BE0E48: iface+8 = machine;
  machine+0x1048 = item data; item+0x38/+0x40 vector of 0xC0 entries (joint name std::string +0/+8, ram name +0x68/+0x70,
  +0x20 has-angle, +0x8C ram valid?); joint angle via slot 12 game+0x1ABCE0 -> game+0x1AB7C0 (machine+0x1070/+0x1088
  physics). ask(): ctx+8 -> SoA, asks float[idx] at [SoA+0], clamped -1..1. rate_deg parsed * const (deg->rad?) at
  game+0x1E8D04. Probe logs each entry's 48 dwords every 5 s (4x) while driving a non-stock machine.
  Long reach toml: boom min -100 max 10 rate 10.5 relief 1.6e6; stick -120/0 18 5e5; bucket -110/100 55 3e5.
08:28 — probe result (long reach "delivered_pelle_longue", 7 entries slew, slew2, boom, stick, bucket, rocker, link):
entry +0x50/+0x54 limits rad (boom -1.74533/0.174533), +0x60 ram speed rad/s (boom 0.18326 = 10.5 deg/s, slew 0.541),
+0x64 relief (1.6e6), +0x40 axis. soil_by_machine DID apply to it (name contains "pelle"). User: "long reach is as the
default, no mods apply" (physics pack edits don't reach format-2 files; cushion not built yet) + "swing reversed".
- arm_cushion 0.5: real format-2 cushion: joints named boom/stick|arm|dipper/bucket, hinges only; position =
  machine+0x1070[j*0x30+0x10] (driven position, game+0x1ABD30), checked inside limits at entry; scales entry +0x60.
  Logs positions every 2 s for 20 s to verify they follow the arm. UNTESTED.
- Long reach swing flipped in its own file (AppData ...\mods\long_reach_excavator\pelle_longue.toml): swing_ctl key
  "D / A"->"A / D", pad "LS x"->"-LS x", stick "left x"->"-left x". Original in backups\long_reach_excavator\.
  Note: multiplayer needs identical mod files.

## B38 (2026-12-11 08:40), installed: digging bucket dump limit bucket_min_deg -40 -> -55 (excavator + Pelle 335F).
Evidence: dump mark_..._073146 (5c25, B37): during the dump the bucket joint sat at -39/-40 deg (its limit) for ~210 of
1200 ticks while soil still hung by the lip/teeth -> the operator could not tip further; floor by the lip not steep
enough for this soil (grain friction 0.45 + cohesion). Also noted: grains "hull plane table" cap 0x1000 planes
(cmp r15,0x1000 at game+0x12E540E) -> later hulls become AABBs; exe-patch idea offered, user chose geometry edit.
User said leave the Long Reach Excavator alone: its file restored to the original (swing flip undone).
Rollback: B37_compat.
08:40 — user verdict B38: "having more rotation feels game breaking" -> reverted to B37 (installed again).

## B39 (2026-12-11 08:43), installed: B37 + bucket profile point [1.4017, 0.48] -> [1.4017, 0.3355] (excavator + 335F).
The stock point bulges outward (opposite side of the p6-p8 line from the bucket's centroid), leaving an inner pocket:
facet p6->p7 at 53.8 deg vs lip 66.6 deg. Now p6->lip is one ~61.6 deg slope; collider moves ~7 cm inward there
(model unchanged). Rotation unchanged (-40). Rollback: B37_compat.
08:48 — user verdict B39: "it slides off nicely now, but not smooth like the planing bucket ... the last soil looks
like it detaches, like a sticker". KEEP B39 shape.
## B40 (installed): B39 + grains friction_anchor 0.005 -> 0.001 (static grip on surfaces lets go gradually).
carry_share 1.0 kept (it doubles the bucket fill, see the carry_share test). Rollback: B39_compat.
08:53 — user verdict B40: "detaches like a sticker peels off, same" + dump mark_..._085237_t390968 (raining; shot shows a
coherent layer sliding down the bucket face). grains.csv state is a hex bitfield (%x). friction_anchor not the cause.
## B41 (installed): B39 + grains member_detach 0.1 -> 0.03 (bonded clumps shed members sooner). B40 dropped.
Rollback: B39_compat.
08:57 — user verdict B41: "it still peels" -> member_detach not the cause; user does not want soil settings changed
for this -> reverted to B39 (installed). Planing vs digging soil (soil_by_machine) differ only in cut (unbroken ground).
Planing bucket: explicit [bucket] shell plates (+ profile); digging bucket: shell generated by the game from profile
(generator game+0x2536E0, used when spec+0xA60 shell is empty). Mapping found from planing_bucket.toml: shell row
[x, y=profile b, z=profile a, half_width, half_thick, half_len, angle=-atan2(db,da)], plate centre offset outward by
half_thick (normal (-db, da)); floor plates reach the side plates' outer face.
## B42 (2026-12-11 09:05), installed: B39 + explicit [bucket] shell for the digging bucket (excavator + 335F), 44 plates:
8 floor plates on the B39 profile (half width 0.658, half thick 0.02, lip 0.0226) + 2x18 side plates at x=+-0.6411
(0.0169), filling the profile outline (99.9% of a 1 cm grid; holes < 2.3 cm at the floor edge; nothing sticks out > 2 cm).
Generator scripts: scripts/gen.py, side.py, shell_B42.txt. Unknown: what rim_rise (0.339) adds to the generated walls
(side walls may be lower than before -> watch for spill over the sides of a heaped bucket). Rollback: B39_compat.
09:03 — user verdict B42: "its the same on the digging bucket" -> shell dropped. User: make the plate where the teeth
connect flat, visually the same.
## B43 (installed): B39 + lip_bevel 0.12 -> 0.0 (excavator + 335F). Risk: game may refuse 0 (cf. the tooth bevel fatal).
Rollback: B39_compat.
09:07 — user verdict B43 (lip_bevel 0): "its fixed" (no more peeling at the teeth); "now the soil gets stuck for a bit
in the upper bucket area" + dump mark_..._090706 (Pelle 335F; bucket opened only to -15 deg in the recording).
Profile check: point 1 [0.1921, 0.3955] is the only one bulging INTO the bucket (4 cm ridge at the top of the back
wall, 60 deg facet above a 75 deg one).
## B44 (installed): B43 + profile point [0.1921, 0.3955] -> [0.1921, 0.4972] (excavator + 335F). Rollback: B43_compat.
09:10 — user verdict B44: "same thing, not fixed" + dumps 091006/091008. 091006 caught the bucket mid-dump (-1.8);
091008 at -38.8 (full dump): ~60 grains left, all moving ~0.5 m/s with the bucket (sliding, not parked), lying on one
surface near the top of the bucket that is only ~40 deg from horizontal at full dump (upper back wall). Not a ridge:
geometry of the bucket at its -40 limit (more rotation rejected by user). B44 reverted -> B43 installed.
09:13 — user: shaking the bucket does not free the last soil ("the soil doesn't move enough in the bucket"); remove the
cushions completely -> arm_cushion switched off (enabled = false in its mod.toml; folder and ini kept). Note: grains
carry_share 1.0 (soil in contact takes all of the bucket's motion) is the likely reason the soil does not slosh when
shaken - offered to the user, not changed (soil setting; it also doubles the fill).
## B45 (09:14, installed): B43 + grains carry_share 1.0 -> 0.75 (user OK). Watch: bucket fill, spill on swing.
Rollback: B43_compat.
09:18 — user verdict B45 (carry_share 0.75): "it works good". KEEP.

## 2026-12-11 09:22 — stick_response 0.1 (new code mod, installed, UNTESTED), game 5c25 only
Progressive lever response: joint speed limit x |lever|^(response-1) each tick (default response 1.6 for boom, stick,
bucket; lever centred -> normal limit). RE (5c25): site+0x15770 machine pointer list; site+0x15978 input rows 0xE4 each,
same numbering (state dump writer game+0x10B1A93); lift +0x08, tilt +0x0C, slew +0x18, reach +0x1C (order of the
dump's "input" line); excavator step game+0x273050 reads lift at input+0x08. Speed limits spec+0x890/0x89C/0x8A8 as in
arm_cushion (which is off). Self-checks: machine in list, input rows sane, levers within +-1.5.
09:23 — user: game will not launch, crash without a popup (runs 092246, 092310: log stops right after the start-screen
backdrop, before "main menu"; no fatal line; modloader.log fine, stick_response "ready"). Only change since the good
091454 run: stick_response installed. Switched off (enabled = false) to confirm; cause not found in its code yet.
09:26 — crash report (crash_..._092310.zip, log.txt): "Application Error 1000: dirttown.exe ended on exception c0000005
in soil_by_machine.dll at offset 0x2280" = the background Scan thread's key compare (cmpl $0x48c83200,(%rax,%rdx,4))
reading a region the game freed mid-scan (race; intermittent; hit twice at startup). stick_response was NOT the cause.
- soil_by_machine 0.6: scan copies memory in 64 KB chunks with ReadProcessMemory and checks candidates on a copy
  (is_dirt_at); tick re-validation uses the copy too. v0.5 backed up (backups\soil_by_machine_v0.5).
- stick_response switched back on (enabled line removed).
09:29 — user: stick_response 0.1 "doesn't feel any different". Log: it found "excavator" (machine 2), speeds
0.269/0.448/1.005. Likely why: with B13 pump power x0.5 the pump is the limit; lowering a joint's speed limit lowers
its demand and the pump share hands the flow back (probably also why arm_cushion 0.1 felt like nothing).
- stick_response 0.2: bends the lever value in the input row (site+0x15978 row: +0x08/+0x1C/+0x0C) to
  sign*|x|^response; tracks its own written value to avoid bending twice; logs raw/bent and how often the game
  rewrote the row vs left ours (every 2 s while a lever is moved, 15 lines). UNTESTED.
09:32 — user: stick_response 0.2 "the same like without". Log: with a moving (and noisy analog) stick the game rewrites
the input row nearly every tick (e.g. stick 0.72 steady: rewrote 120/120, ours kept 0/120) -> the arm reads the fresh
raw value before our tick bends it; the bend only survives while the raw value is exactly unchanged. Tick-event
approach cannot reshape the response without patching the game (not done).
Measured from the F8 dump histories (I = input per tick, J = joint angles; 5 dumps, pre stick_response): the game is
ALREADY proportional and close to linear: boom lever 0.1/0.3/0.5/0.7/1.0 -> 1.6/4.6/7.9/10.6/16.1 deg/s; stick
2.9/8.9/13.2/17.6/27.1; bucket 6.2/19.2/30.5/45.7/60.8.
stick_response switched off (enabled = false), kept in the lab.
## B46 (09:40, installed): B45 + controls.toml [stick] curve 1.0 -> 1.6 (the game's own flight-stick response curve;
found via exe keys stick.curve/pad.curve, controls.toml extracted from the 5c25 data.pack: [pad] curve 1.5, [stick]
deadzone 0.05 curve 1.0 drive_throw 0.7 ram_gain 2.0, seat_ram_gain excavator 1.5). All machines on a flight stick.
Rollback: B45_compat.
09:45 — audit: no skipped edits, ~100 fps @ 7.7k grains, no hull-plane warnings. CURRENT_STATE.md written.

## 2026-12-11 — other excavator mods (summary)
- Loader-kit vehicle mods (Pelle 335F, CAT 323D, ...) no longer spawn on 0.2.0 `5c25db8fe242` (the loader: "this game has
  its own mods"). Excavator mods now come in the game's own format (MODS button).
- any_excavator test switch on the CAT 335F (mode measured in the log, user's feel): ram speed x0.3 -> stick 52 -> 16 deg/s
  (live); ram force x0.1 -> boom sagged, could not lift (live); item engine power x0.1 -> no change (not used while driving).
- Realistic copies (any_excavator 0.7) made for the CAT 335F and Doosan DX225; the copy on the PC matched the offline test
  (plus the "(Realistic)" name). Not driven in game yet.

## 2026-12-12 — bugs found by the user after release candidate 1.0.0 (B46 = 1.0.0 without the Pelle edits)
| Build | change | user verdict / measured |
|---|---|---|
| (pack off) | — | dumper load sleeps; gravel pit looks normal -> the pack causes both |
| B47 | grains `sleep_wake` back to 2.0, `[deposit] max_per_cell` 256 -> 4 | gravel pit partly fixed; dumper still awake. Dump t74988: bed lean 7.9 deg, all 3,130 grains awake, ~0.14 m/s -> cause is `[load] over_tilt_deg` 0 |
| B48 + soil_by_machine 0.8 | pack: over_tilt back to 45; sbm: 0 while driving an excavator (site+0x166dc) | dumper sleeps out of the excavator, wakes while in it; pillars + flicker in the bed |
| B49 | `world.toml flow_k` 0.5 -> 0.2 | **gravel fixed**; bed still pillars (dump t101030: 1.7–1.9 m cells next to empty ones) |
| B50 + sbm 0.9 | `[deposit] still_m/still_s` back to 0.02/0.1; sbm: low tilt only near fully open | pillars still (dumps t105518–t109288: single cells 5.5 -> 15.4 m); wakes on getting in (bucket parked open) |
| **B51** + sbm 0.10 | dirt `rate` 2.0 -> 1.0; sbm: bucket must be moving toward open (3 s hold) | **pillars fixed** (t122113: max cell 1.4 m, no spikes). A dump released the bed (6.6 m³ -> 5,147 grains, t123074) |
| B51 + sbm ini tilt 20 | excavator load tilt 0 -> 20 | **"the soil is fixed"**; fresh gravel pile tops a bit lumpy |
| B52 | `eject_settle_speed` 3 -> 1 | user: "revert to b51 and leave it like that" |

**Release 1.1.0 = B51 + soil_by_machine 1.1.0 (default excavator load tilt 20).** Frame cost with 5,250 grains moving
(t123074): game step median 7.1 ms, p95 12.8 ms; grains median 0.9 ms, max 5.9 ms.
