# End-to-end tests

Drive the real built ROM (`pokeemerald.gba`) headlessly, with real key presses, memory checks and screenshot comparisons.
Use these only for what `make check` (`mgba-rom-test`) cannot cover: UI as drawn, real input handling, multi-screen flows.
It runs on libmgba 0.11 through [node-mgba](https://github.com/ARISE-Foundation/node-mgba) (pinned in `package.json`), about 1000x real time.

## Running

Node is installed on the Windows side only, so run from PowerShell:

    cd test\e2e
    npm install --ignore-scripts      # once
    node run.mjs                      # all tests
    node run.mjs --filter Maniac      # name substring
    node run.mjs --update-golden      # (re)write golden images from the current screen; review them first
    node run.mjs --rebuild-snapshots  # ignore cached snapshots

Build the ROM first (`make -j` in WSL): the runner needs `pokeemerald.gba` and the `pokeemerald.map` from the same link, and fails if they are stale.
`make e2e` (in WSL) does this, using `powershell.exe` when `node` is not on its PATH. It is not part of `make check` or CI.

## Layout

- `tests/*.json`: test files, each one test or an array of tests.
- `recipes/*.mjs`: snapshot recipes (`export async function build(game)`); a snapshot is built from boot the first time a test needs it.
- `lib/game.mjs`: the `Game` wrapper (symbols by name, memory, keys, waits); `lib/recipes.mjs`: `bootToOverworld`, `teleport`, `setMainStoryIndex`.
- `goldens/`: committed golden images. `cache/` (snapshots) and `out/` (failure diagnostics) are gitignored.

## Test format

    {
      "name": "unique, human-readable",
      "snapshot": "recipe name",
      "inputDelayFrames": 12,                       // optional; default 12 (~0.2 s) before each press
      "settleFrames": 120,                          // optional; frames run after the last step, before any check
      "steps": [
        { "press": "UP" },                          // optional "hold" (default 6) and "delay"
        { "wait": 30 },
        { "waitStable": true }                      // until the screen stops changing; avoid on maps with water/flower animation
        { "battle": true }                          // waits for a battle to start, then presses A until the overworld returns (the player's mon must win)
      ],
      "expect": [
        { "symbol": "gStringVar4", "text": "decoded game text, \n and \\p for control codes" },
        { "symbol": "gSpecialVar_Result", "u16": 1 },       // also u8, u32, "offset", or raw "address"
        { "symbol": "gMain", "offset": 4, "bytes": "ab cd" },
        { "var": 16489, "u16": 1 }                          // a save-block var by id (0x4000 and up), e.g. a chapter stage var
      ],
      "screenshot": { "region": {"x":0,"y":104,"width":240,"height":56}, "golden": "goldens/name.png" }
    }

Symbols come from `pokeemerald.map`; static symbols are not listed there.

## Recipe tips

- Write a var at `sb1 + 0x139C + 2 * (varId - 0x4000)` (`sb1` read fresh from `gSaveBlock1Ptr`; `VAR_SAVE_BIRCH_BEAT` is `0x4022`). Write it after `teleport` so a map-load or on-frame scene starts as the snapshot is taken.
- Stored chapter stages (design_story.md, "Story state storage") live in the county's four vars from `0x4020 + 4 * slice`. A parallel chapter's stage is a bit field in vars 1-3. An ordered chapter's is in var 0 as `chapter << 12 | stage << 8`, and its write is dropped unless the recipe first calls `setMainStoryIndex(game, 4 * county story index + main-story slot)`.
- Run `node run.mjs` from PowerShell with the UNC path as the working directory.
- To probe live state, import `lib/game.mjs` (with `pathToFileURL`) from a throwaway script run in that directory, load a `cache/*.ss` snapshot and read vars or `gObjectEvents` between presses.
- A failing test's `out/<name>/actual_full.png` shows where it stopped (assert screens and message boxes included).
- A short tap only turns the player; hold the key (24 frames) to walk a tile. An NPC that wanders must be frozen (`ObjectEvent.frozen`, bit 0 of byte 1) before the snapshot, and only once it stands still: frozen mid-movement it never finishes, so the talk script's `lock` hangs and the talk seems to do nothing (`dewford_town_below_fisherman.mjs`). Overwriting its `movementType` does nothing, since the step callback is bound at spawn. A recipe that imports another recipe's helper is not re-cached when the helper changes: edit its own text too.
- A Mart clerk's "Welcome!" page needs an A before the BUY/SELL/QUIT menu takes input; B does not close that menu in these tests, so pick QUIT.
- Scene-driven maps can need a specific start tile (Route 101's rescue asserts from tiles that are too close, and a coord trigger at y=18 pushes the player north).

## Snapshots

Savestates embed ROM addresses, so they are never committed: they are cached under `cache/` keyed by the ROM hash and the recipe code, and rebuilt when either changes.
A recipe plays through New Game with key presses, then `teleport()` writes the save block's location and restarts the map load.
Snapshot and screenshot generation were checked to be deterministic across fresh rebuilds.

## Investigating a failure

A failing test writes `out/<test name>/`: `report.txt`, `actual_full.png`, `actual_region.png`, `diff.png` (pixels that differ, in magenta), `ewram.bin`, `iwram.bin` and `final.ss` (a savestate of the failing moment).
Read RAM dumps with addresses from `pokeemerald.map` (EWRAM starts at `0x02000000`, IWRAM at `0x03000000`).
