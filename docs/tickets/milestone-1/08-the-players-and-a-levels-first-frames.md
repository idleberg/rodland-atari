# 08: The players and a level's first frames

Status: done

**What to build:** The players appear and walk, and pick flowers. The routines are the rows with this ticket's number in `routines.md`.

- **New, and most of the work:** `SpriteDraw16`, `HudPanelDraw` and `TextGlyph`. `SpriteDraw16` is `SpriteDraw32` for a narrower sprite, and it leaves its last `A4` too.
- The players' code is the Amiga's. `PlayerStep`, `PlayerTerrain` and `FlowerPick` are near.
- **`PlayerTerrain` (`$B748`) gets what the last task left in `D7`** when `$B5B0` calls it, and only its time depends on that (ADR 0005).
- `DemoStreamStart` plays a demo's inputs.
- `$CAAE` is in C already, as a part of `TileDraw` (ticket 07).

**N:** frame 2034 of `every-level`, 2262 of `two-player` and 2270 of `one-player`. `attract-loop` stays at 2235.

**Blocked by:** 07 (Setting up a level).

- [x] What every slice has to do (`spec.md`).

## Comments

**2026-12-31:** All eight runs match with the reference's clock, and the C frontier is where `spec.md`'s table has it: frame 2034 in `every-level`, 2235 in `attract` and `attract-loop`, 2270 in `one-player`, 2262 in `two-player`, 1394 in `extra` and 2354 in `whole-game-p1`. In `two-players` it's 1749. After it, Musashi runs `ObjectStepUntil` (`$5F04`, ticket 10) in the two attract runs, `PlayerLadderBuild` (`$B6B8`, 10) in `extra`, `LadderNear` (`$9692`, 09) in `two-players`, and `EnemyThink` (`$8E04`, 09) in the others. The ticks that a model miss changes are as before: 2 in `whole-game-p1`, 1 in `every-level`, and none in the others.

With `--no-sync`, every run parts where it did before (ticket 03).

With `--original`, each routine of this ticket that has a trap still matches on `attract` and `one-player`.

**What no run reaches has a test** (`tests/test_game.c`): a demo that's recorded (`$BE98`) in `test_the_player`, a text that goes on after the last row (`$D82A`) in `test_the_text`, and an enemy that looks for a player when player 1 isn't there (`$BEF2`) in `test_an_enemy`.

**`test_the_player_object` and `test_an_enemy` run the whole tasks**, with any input, in a level that changes all the time. What they call of later tickets is the original's there, too, so the next slices can use them as they are.

**`PlayerTerrain` also looks at what's left in `D3`**, for one round of an object that's over: `PlayerDie` has taken the player out of the level by then (ADR 0005). C has 0 there. The test ends such a life before it gets that far, and only the runs have it.

**`test_the_player` and `test_the_games` had a program in place of `TaskPlayerObject`.** They run the real one now, and change `PlayerEpoch` to end a life.

**Still the original's:** `EnemyThink`, `LadderNear` and `ObjectAnimStop` (ticket 09), `PlayerRod`, `PlayerLadderBuild`, `CellPairHere` and `PlaySfx` (10), `ScorePopup`, `PlayerDie` and `PlayerLevelOver` (11), and the four boss tasks, which `TaskEnemy` goes on to (13 to 16).
