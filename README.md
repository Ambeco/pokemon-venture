# Pokémon Venture

This is a fork of [pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion/blob/master/README.md) that procedurally generates a Pokémon region, its story and its Pokémon, so each playthrough is a new adventure with the feel of a mainline game.

## 1. Project idea and reason

Randomizers shuffle a fixed game; Venture generates the game. A seed produces a region of cities, routes and special locations, a main story whose chapters are placed and ordered so it is always completable, and NPCs who hint at where to go next, so the player never needs a walkthrough. Types, encounters, moves and trainers are meant to be generated too.

The mod is being built hardcode-first: the region is Emerald's Hoenn divided into a 6x4 county grid, and each piece (NPC talk, chapters, story arcs, McGuffins, city placement, terrain) is abstracted and then randomized in stages, with the game playable and the tests green at every step.

## 2. How to use this project

- It is a work in progress and plays like Pokémon Emerald with a growing set of generated parts (shuffled NPC talk, chapter-driven hints, story-state hints from Pokémon Center news NPCs).
- Build the ROM by following [`INSTALL.md`](INSTALL.md) (the repo is developed under WSL), then run `make`; the result is `pokeemerald.gba`.
- Randomizations sit behind `RANDOMIZE_*` bits (`include/constants/randomization.h`, defaults in `include/config/randomization.h`); with a bit off, that part uses vanilla Emerald data.
- Everything else pokeemerald-expansion offers (features, config, documentation) still applies: see its [`FEATURES.md`](FEATURES.md) and [documentation](https://rh-hideout.github.io/pokeemerald-expansion/).

## 3. Design overview

- `documents/design.md` is the index: layered generation, the development order, and links to the topic files (region, data, Pokémon, story, chapters, scenes, city NPCs, dev).
- Contributing:
  - `make check -j` runs the test suite (filter with `make check TESTS="Region"`); `make e2e` runs the emulator end-to-end tests in `test/e2e` and needs a built ROM.
  - `Folders` is the main branch; `master` mirrors upstream. Push only when the tests pass.
  - See `CLAUDE.md` for environment gotchas.

## 4. Remaining work

- Finish the hardcoded foundation: county chapter storage in packed vars, trainer memory, route and special-location rules.
- Port the remaining special-location chapters and gyms to the chapter descriptor, then shuffle chapters across cities.
- Generate arc cutscenes, rival teams, types, encounters, moves and trainers.
- Generate buildings, route terrain, city placement, county story order and terrain.

Details are in `documents/remaining_work.md`.

## 5. Credits

Designed and overseen by [Ambeco](https://github.com/Ambeco), and coded mostly by Claude.

Built on RHH's [pokeemerald-expansion](https://github.com/rh-hideout/pokeemerald-expansion/), which is built on [pret's pokeemerald](https://github.com/pret/pokeemerald); see [`CREDITS.md`](CREDITS.md).
