# Board games — build Battleship

You have five shots to sink a ship. Your first shot hits the middle square. Where should you aim next?

In this version of Battleship, the ship always lies horizontally and covers two squares. That leaves just two places to try, immediately left and right of the hit. By the end of this guide, you’ll have a game you can play with a friend and a computer player you can watch for that same tactic.

You’ll build a small version on a 3 × 3 board. One person hides the ship and the other fires. Two hits win. Five shots with fewer than two hits lose.

## 1. Write a game you can play in the terminal

Use a text editor for the game files and a terminal for the commands. The commands below use Bash on Linux. Start with Python 3 and the Rulebook [installation prerequisites](tutorial.md#requirements). Run each command in the same terminal so your tools can find the files you create.

```bash
mkdir battleship
cd battleship
python3 -m venv .venv
source .venv/bin/activate
python -m pip install rl_language pygame
rlc --help
```

If you see the compiler options, you’re ready. `rlc` translates a Rulebook file into a program you can run. The `rl_language` package also installs the training tools you’ll use later.

### Decide what the game remembers

Start with the ship in a known place. Here’s the answer key for the first round. Columns (`x`) count from the left and rows (`y`) count from the top. Both start at zero.

```text
           x
         0  1  2
    y 0  .  .  .
      1  S  S  .
      2  .  .  .
```

The player sees a blank board. Each square stores a number that records what the player has discovered. We’ll use `0` for unknown, `1` for a miss and `2` for a hit. The game also remembers how many shots you’ve taken and how many hit the ship.

Save this as `first.rl`. Keep the indentation, which tells Rulebook which lines belong together.

```{literalinclude} examples/battleship/first.rl
:language: rlc
```

Read it from `main` first. It starts a game, fires at the top right and asks whether that same shot is still legal. Then it fires at both ends of the ship. Run it now.

```bash
rlc first.rl -o first
./first
```

```text
false
2
true
```

The first answer means you can’t fire twice at the same square. The next two lines tell you the last two shots hit and the game ended.

### Follow one shot through the code

1. `play()` runs until it reaches `act fire`. It pauses there for a decision. Variables marked `frm` survive the pause.
2. `game.fire(2, 0)` supplies the column and row. The condition in braces checks that the shot is inside the board and the square is unused. `can` asks the same question without firing.
3. `board[y][x]` picks a row, then a column. The top right is `board[0][2]`. It’s water, so the game writes `1` there.
4. The `while` loop checks the two counters. If you have shots left and the ship is still afloat, play pauses for another shot.

**Try changing the ending.** Replace `game.fire(1, 1)` with `game.fire(1, 2)`, compile again and run. You should see `false`, `1`, `false`. The program ran out of scripted moves while the game was still waiting for input.

## 2. Give the tools a list of possible moves

You knew which numbers to pass to `fire`. How could a menu list every shot or a computer player choose one? `Int` can describe a huge range of numbers. Even though the condition rejects `fire(500, 0)`, searching through integers to find the nine useful pairs would be impractical.

A **bounded integer** gives the tools a small set to try. The first number is included and the second is excluded.

| Value | Type | Possible values |
| --- | --- | --- |
| Column or row | `BInt<0, 3>` | 0, 1, 2 |
| Left end of a two-square ship | `BInt<0, 2>` | 0, 1 |
| Shots used | `BInt<0, 6>` | 0 through 5 |
| Hits | `BInt<0, 3>` | 0, 1, 2 |

The ship can’t start in column 2 because its other end would hang off the board. That leaves two starting columns and three rows, or **six placements**. Once placed, there are **nine possible shots**. The rule in braces still decides which shots are legal *right now*.

Keep `first.rl` as a working prototype. Create `battleship.rl` beside it with the following code. This version lets someone hide the ship before the first shot.

```{literalinclude} examples/battleship/battleship.rl
:language: rlc
:end-before: fun fuzz
```

- `using Coord` gives the coordinate type a shorter name. `.value` reads or changes the number inside a bounded integer.
- `act place` takes the left end of the ship. Its right end is one column farther along the same row.
- `Hidden<Int>` keeps the ship coordinates out of the computer player’s observations. We’ll also choose exactly what to show on screen.
- `@classes` gives each decision a type. The interface will use `GameFire` to turn a click into a shot.

There’s no `main` this time. The next tool takes over the job of starting the game and supplying moves.

## 3. Turn the board into a clickable window

Create `board.rl` in the same folder. `import battleship` brings in your rules. `import ui.scene` supplies the pieces for drawing the game.

```{literalinclude} examples/battleship/board.rl
:language: rlc
```

`Field` selects a field from the game. For example, `Field<Game.shots, Shots>` passes the bounded integer to `Shots`, which displays its number after the prefix.

The first map, `to_scene`, stacks two counters and a grid in a column. Each square of the board is drawn with `Tile`, a `Switch`, which chooses one of its three widgets by the number in that square. A question mark means unexplored, a blue dot means water and a red X means a hit.

The second map, `simulation_events`, connects each square to `fire`. Notice the order. The board stores `[Y][X]`, but the action expects column first, so the click sends `X, Y`. All nine squares share this one rule.

```bash
rlc-pygame board.rl --actions --no-chance --move-every 0
```

`--actions` shows a clickable list of legal moves. `--no-chance` lets you place the ship yourself. `--move-every 0` turns off random moves. At first, the only legal moves are the six ways to hide the ship.

![A blank board with six placement choices beside it](imgs/battleship-start.png)

### Play a round with a friend

1. Have the shooter look away. The other player clicks a `place` entry on the right. The list switches to shots. Press **A** to hide the list and hand over the game.
2. The shooter clicks squares until they score two hits or spend five shots. A used square stops accepting clicks.
3. Close the window and run the same command to play again.

For a quick check on your own, choose `place {x: 0, y: 1}` and leave the list visible. Click the top right, then the middle left. Here’s what you should see.

![Two shots used, with a miss at the top right and a hit at the middle left](imgs/battleship-hit.png)

Click the red X again. The shot counter should stay at two. Click the center to sink the ship. If the hit appears in the wrong row, check the order of `X` and `Y` in your click rule.

## 4. Let the fuzzer look for bugs

You’ve checked one round. What if a change breaks a sequence of moves you never thought to try? A **fuzzer** generates inputs and changes them to explore different paths through the rules. Give it a statement that should always hold. Here, a single shot can score at most one hit.

Append this function to **battleship.rl**, below `play` and starting at the left margin.

```{literalinclude} examples/battleship/battleship.rl
:language: rlc
:start-at: fun fuzz
:end-before: fun get_num_players
```

`AnyGameAction` can hold either a placement or a shot. `parse_and_execute` reads moves from the input and applies legal ones. `assert` stops the test if the resulting game has more hits than shots.

```bash
rlc battleship.rl --fuzzer -o check-game
./check-game -runs=100000 -seed=42
```

Look for `Done 100000 runs`. Each run tries an input, which may contain only part of a game. A clean run means the fuzzer found no failure in those inputs.

### Catch a bug on purpose

In `play`, temporarily change `hits.value = hits.value + 1` to `hits.value = hits.value + 2`. Rebuild and rerun the two commands above. A first-shot hit now gives two hits for one shot. When the fuzzer finds that case, it stops and writes the input to a file named `crash-` followed by letters and numbers.

Restore `+ 1` and rebuild. Replay the exact input by replacing `crash-FILENAME` below with the name printed by the fuzzer.

```bash
rlc battleship.rl --fuzzer -o check-game
./check-game crash-FILENAME
```

The saved input should now finish without a crash. Keep it around to check future changes. If your run didn’t find the bug, restore `+ 1` before continuing and rerun the original test.

## 5. Train a computer player

You’ve been choosing shots yourself. Now let a program learn which shots to take by playing many rounds. This is **reinforcement learning**. The player sees the board and counters, picks a legal move and eventually receives a score for the round.

Append these functions to **battleship.rl**.

```{literalinclude} examples/battleship/battleship.rl
:language: rlc
:start-at: fun get_num_players
```

There’s one learning player. While `place` is legal, `get_current_player` returns `-1` so the training tool picks a random placement. The test uses `(0, 0)` because it’s always a valid placement during setup. It checks which phase we’re in without placing the ship. Player `0` takes the shots. The finished game returns `-4`.

The score is zero during play, +1 for sinking the ship and −1 for running out of shots. The player has to discover the value of firing beside a hit.

```bash
rlc-learn battleship.rl --total-steps 8192 --envs 8 --steps-per-env 64 -o captain
```

This runs eight games in parallel and collects 64 decisions per game between updates. The file `captain` stores the resulting player. In the training log, look for `episode/score_p0`. With only wins and losses, an average score of zero means half the completed games were wins. Individual batches can fluctuate.

Watch three games as a move list.

```bash
rlc-play battleship.rl captain --iterations 3 --print-scores
```

The log reveals the placement so you can check each shot. The learning player never gets those coordinates in its observation. Here’s one round from a training run.

```text
# game: 1
place {x: 1, y: 2}
fire {column: 1, line: 0}
fire {column: 1, line: 1}
fire {column: 1, line: 2}
fire {column: 0, line: 2}
fire {column: 2, line: 2}
# score: [1.0]
```

The first two shots missed. The third hit the bottom middle. The player tried the square to its left, missed, then sank the ship on the right with its last shot. Your player may choose differently. Try more rounds and look for a pattern. How often does it follow a hit with a shot on the same row?

### Your next design experiment

Change the shot limit from five to four in `play` and update the label in `board.rl`. Play a round yourself, rerun the fuzzer and train a second player with `-o captain-four`. Compare the two players under the new rule. Does the tighter limit change where they aim first?

## Finished files

Save the two game files in the same directory. The complete rules include the fuzzer and training functions.

- {download}`first.rl <examples/battleship/first.rl>` — the scripted prototype
- {download}`battleship.rl <examples/battleship/battleship.rl>` — the complete game
- {download}`board.rl <examples/battleship/board.rl>` — the playable interface

For more experiments, see the [interface guide](game-interfaces.md), [training options](rlc.md#rlc-learn) and [Python environment guide](gym_tutorial.md).
