# Incluse

> *Full disclosure: made by a programmer with the assistance of AI. Will hopefully be getting consistent updates, as long as there's interest, and time (I do still have to maintain my programming job).
This is not an example of my programming, rather just a fun personal project, that I hope other people may be able to use to have fun*

All building and testing I do is on windows, there may be issues with other operating systems at the moment.
If anyone wants to join me in making this, maybe in the future, maybe for otger platform testing and fixes.

Incluse is a Geode mod that brings **Death Tracker** (`elohmrow.death_tracker`) and **Attempt Playback** (`manshoety.attemptplayback`) together into one screen, so you can click on any tracked run and actually watch that specific attempt play back, and see your Death Tracker stats while browsing recordings.

It runs right alongside both official mods (both are required dependencies) and adds its own button on the level screen and pause menu, so you can keep using the regular mods as normal.

## What it does
- **Unified screen:** Uses Death Tracker's layout as the main view, with green Play buttons next to your tracked deaths, runs (like `59-100`), decimal occurrences, recent deaths, and linked-level runs whenever a matching Attempt Playback recording exists.
- **Play back any specific run:** Clicking a grouped run plays the most recent matching recording solo. If you open Incluse from the level screen (or click a run from a linked startpos copy), it automatically loads into the level and starts at that run's start position. When the run finishes, you can replay it again, head back to Incluse, or exit.
- **Stats in the Recordings screen:** Open **Recordings** from the bottom toolbar to browse your normal runs and practice sessions with **Deaths at end %**, **Passrate & Reachrate**, and **New Best** badges right next to each attempt.
- **Strictly read-only & always Safe Mode:** Incluse strips out all saving, recording, and editing logic from both mods. It only reads the existing save files that the official Death Tracker and Attempt Playback create, and keeps Safe Mode on at all times during playback (temporarily pausing stock Death Tracker logging and Attempt Playback recording while a replay runs).
- **Version check:** Since Incluse bundles adapted code from specific versions of Geode, Attempt Playback, and Death Tracker, it checks those versions when you open the menu and warns you if anything changed so you don't run into unexpected breakage.

## Project structure
- `src/incluse/` — Version check, cross-mod save path lookup, Safe Mode guard, run-to-recording matching, replay launcher, and menu buttons.
- `src/ap/` — Adapted Attempt Playback engine (read-only, plus single-attempt playback).
- `src/dt/` — Adapted Death Tracker stats reader and unified UI (read-only, plus inline Play buttons).

Changes inside `src/ap/` and `src/dt/` are marked with `// [INCLUSE]` so pulling in future upstream updates stays manageable.

## Building
Requires the [Geode SDK](https://docs.geode-sdk.org) (`GEODE_SDK` set) and Geode CLI:

```powershell
cd incluse
geode build
```

There's also a GitHub Actions workflow in `.github/workflows/build.yml` if you want to build multi-platform `.geode` files in CI.
