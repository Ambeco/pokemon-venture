# pokemon-venture

Procedurally generated Pokémon region mod on top of pokeemerald-expansion. Read `documents/` first (`design.md`, `remaining_work.md`, `notes.md`). `design.md` is an index: read only the `design_*.md` (and `Emerald*.md`) files the task touches.

## Branches

- `Folders` is the real main branch (src/ and include/ reorganized into folders). Do development here.
- `master` is a "remote-copy" staging branch that mirrors upstream (`rh-hideout/pokeemerald-expansion`): pull upstream into `master`, then merge `master` into `Folders`. Don't develop on `master`.

## Pushing

- Push only when the tests pass (`make check -j`; filter with `make check TESTS="..."`). Don't push with failing tests.
- Do not open PRs unless asked.

## Environment

- Repo lives in WSL. From Windows, git needs `git -c safe.directory=*`; builds and tests are best run inside WSL (`wsl -d Ubuntu -- bash -lc "cd ~/decomps/pokemon-venture && make check -j"`).
- `make check TESTS=` takes one name-prefix pattern (`TESTS='A B'` finds nothing); include the colon for names like `RegionDump: Foo`.
- Test builds have little IWRAM: put large static test buffers in EWRAM (`static EWRAM_DATA char buf[...]`), or the link fails with "IWRAM overflowed". EWRAM has only a few hundred bytes spare: share file-scope buffers between tests ("region `EWRAM' overflowed"). In a failed build log, `grep -aE 'error:|overflowed'` finds the cause among the `cc1` lines.
- Test files can't use initialized `.data` (the test linker script discards it): use `EWRAM_DATA` for shared test globals. `Test_MgbaPrintf` has no width flags (`%08x` prints `8x`).
- Full `make check -j4` takes over 10 minutes: when running it in the background, set its timeout to an hour.
- `make check TESTS='Region'` runs just the region tests (about 110, a few minutes); `TESTS='Scene'` the scene runner's (about 66).
- To prove a refactor left a const table unchanged, compare `arm-none-eabi-objdump -s` over the symbol's `nm -S` range in `pokeemerald.elf` before and after `make` (dump the old one first).
- To test an `assertf`, call `Test_ExpectedResult(TEST_RESULT_INVALID)` just before the failing call: the test ends there and counts as KNOWN_FAILING, so use one `TEST` per case (later `PARAMETRIZE` runs never execute).
- Builds warn `"VAR_..." redefined` from `include/constants/vars.h` (it redefines `vars_frlg.h` names; tech_debt.md): pre-existing, not your change.
- Touching `include/constants/vars.h` rebuilds nearly everything (20+ minutes): run the full `make check` once instead of several targeted runs after it.
- `data/maps/*/events.inc` is generated and gitignored: edit `map.json` only.
- After moving declarations between headers, `git grep -lE` every moved symbol over `src` and `test` and check each hit's includes before the first `make check`: each missed include otherwise costs another build cycle. Also cut the includes the old file no longer needs.
- New `.c` files under `src/` and `test/` need no Makefile or linker script entry (only the path-keyed exceptions in tech_debt.md).
- A `tech_debt.md` line's file list is often partial: `git grep` all of `src` and `include` for the pattern before paying it off.
- A county's var slice is `GetCountyVarSlice(county)`, not the county id: Littleroot and Oldale swap with slices 0 and 1 until the legacy var block shrinks (design_story.md, "Story state storage").
- Don't edit repo files with Windows Python `open()`: it rewrites LF files as CRLF. Use Edit/Write, or run Python inside WSL.
- The Bash tool fails here (no Git Bash): use PowerShell with `wsl -d Ubuntu --cd /home/mooin/decomps/pokemon-venture --exec <program> <args>` (`--exec` keeps `%` formats intact; `-- bash -lc '...'` splits them; it runs no shell, so globs don't expand). For anything with pipes or any double quotes (PowerShell strips them, even inside `bash -c '...'`), write the script with the Write tool to `\\wsl.localhost\Ubuntu\tmp\x.sh` (or `.py`), `--exec bash /tmp/x.sh`, then delete it. Recursive `grep -r` over the `\\wsl.localhost` share is very slow: use `git grep` inside WSL.
- Windows Python needs `encoding='utf-8'` to read repo files: edit e2e expected-text JSON with the Edit tool.
- Scheduled review runs: review from the `reviewed through <hash>` of the last bullet under `documents/notes.md` "Scheduled review runs", passing the range to the code-review skill (a clean tree has no "current diff"). Announce only to sessions in this folder that `list_sessions` shows `isRunning`: a message starts a turn in an idle one. Add the run's bullet with Edit, never through a PowerShell string: its backtick escapes turn `` `t `` into a tab. `list_sessions` can miss work in progress: before editing, recheck `git status` and `ps -ef` in WSL for a running `make`.
- `tools/misc/extract_npc_talk.py --report` prints about 65 KB: grep it rather than reading it whole.
- A headless `make check` that ends with no result lines (or "Killed") means a new test hangs in the ROM (suspect `waitfanfare` or a menu wait): remove or isolate it, and cover that flow with an e2e test.
- Each `make check -j4` leaves empty `/tmp/.tmp??????` dirs in WSL (one per runner). `touch` a marker file before the run, then `find /tmp -maxdepth 1 -name '.tmp??????' -type d -empty -newer <marker> -delete`.
- `make e2e` runs `test/e2e` (needs a built ROM; falls back to `powershell.exe` for Node). Not part of `make check`: run it after changing chapter hosting, stage storage or a tested map, since nothing else catches the drift (var layout: `test/e2e/README.md` "Recipe tips"). The Lilycove hinter `Man3` screenshot already fails (tech_debt.md): not your change. A `loadROM` timeout that aborts the run means Windows is busy (other sessions' tests): rerun once `(Get-CimInstance Win32_Processor).LoadPercentage` drops.
- Files shown as modified with an empty `git diff --ignore-space-at-eol --stat` were only rewritten as CRLF by a Windows tool: give their extension an `eol=lf` line in `.gitattributes` (unattended runs may be denied `git checkout --`).
- `documents/vanilla_state/` is generated (hundreds of KB per file): search it, don't Read it whole, and don't hand-trim or split it as an oversized doc; change `tools/misc/vanilla_state_scan.py` and regenerate (notes.md, "Vanilla state scan").
- The Grep tool silently matches nothing for brace globs like `{A,B}/scripts.inc` on this path: use `**/scripts.inc` or one path per call.
- `git push` from WSL hangs (no HTTPS credentials there): push from Windows with `$env:GIT_TERMINAL_PROMPT='0'; git -C '\\wsl.localhost\Ubuntu\home\mooin\decomps\pokemon-venture' -c safe.directory=* push -u origin Folders`.
- Run `git status`/`log`/`commit` through WSL (`wsl -d Ubuntu --cd ... --exec git ...`), not Windows git on the share: it takes over 2 minutes, goes to the background and leaves `.git/index.lock` that blocks the commit until it exits.
- The region tile grid (`REGION_W` x `REGION_H`) is not the region-map screen layout (`sRegionMap_MapSectionLayout`): never map a MAPSEC to a tile through the layout. Plain routes resolve through `sEmeraldPlainRoutes` (`FindPlainRouteByMapSec`).
- Checking many labels for references: one `git grep -w -e A -e B ...` call, not one per label (183 separate greps took over 10 minutes beside a build).
- After the ROM (`pokeemerald.gba`, from `make`) is rebuilt and the tests pass, copy it over `C:/Users/mooin/Dropbox/roms/GBA/pokemon-venture.gba` (the user plays from there; it is outside the repo, so mention the copy in the closing message).
