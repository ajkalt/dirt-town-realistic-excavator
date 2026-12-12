# Changelog

## 1.0.0 — 2026-12-12
First public release, for Dirt Town 0.2.0 (build `5c25db8fe242`), Mod Loader 2.4+. Author ignac, MIT licence.
- **excavator_physics** (physics pack): 25 key-level edits to the game's soil, grains, excavator, planing bucket and
  stick curve. No code.
- **realistic_soil** ("Realistic Excavator Physics - Soil & Load", code mod): harder digging dirt only while you drive an
  excavator; containers let their load go at 20° of tip only while an excavator's bucket opens to dump, so the bucket
  empties cleanly while a dumper keeps its load asleep. Settings in `mod_configs\realistic_soil.ini`.
- **any_excavator** 0.8 (experimental, not in the player download): gives excavators from other mods the same feel.
- Both DLLs carry file details and build byte-for-byte from `src/` (see `src/BUILD.md`).

Development history (builds B1–B52, every test verdict, including the bugs fixed before release and the code mod's old
name `soil_by_machine`): `docs/TEST_LOG.md`.
