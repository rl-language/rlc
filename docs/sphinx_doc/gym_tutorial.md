# Build a Gym-style environment in Python

Use `SingleRLCEnvironment` to expose a Rulebook simulation to a training loop. This guide covers action masks, observations, rewards, multiplayer turns, hidden information and chance. You supply the adapter for your chosen [Gymnasium](https://gymnasium.farama.org) interface.

For an introduction to Rulebook, see the [environment tutorial](tutorial.md). For background on the design, see the [paper](https://arxiv.org/abs/2504.19625).

## Installing `rl_language_core`

Use the core package if you manage your own training dependencies. Install it in your active virtual environment.

```bash
python -m pip install rl_language_core numpy
```

## Example Program

Let’s begin with a simple RLC program and build on top of it. Below is an implementation of the classic game *rock-paper-scissors*. Note that this example does not define the number of players or specify how the game state maps to the current player—these details are left implicit.

```rlc
# rockpaperscissor.rl
enum Gesture:
    paper
    rock
    scissor

@classes
act play() -> Game:
    act player1_move(frm Gesture g1)
    act player2_move(frm Gesture g2)

fun score(Game game, Int player_id) -> Float:
    if !game.is_done():
        return 0.0
    let winner = -1
    if game.g1.value == (game.g2.value + 2) % 3:
        winner = 0
    if game.g2.value == (game.g1.value + 2) % 3:
        winner = 1

    if winner == -1:
        return 0.0
    if winner == player_id:
        return 1.0
    return -1.0
```



## Loading the Program

Now that we have a Rulebook file, let's write a Python module to load it:

```python
# main.py

from rlc import compile

with compile(["./rockpaperscissor.rl"]) as program:
    program.dump()
```

`compile` builds the Python wrapper and native library in a temporary directory. `program.dump()` lists the available action names.

### Reuse a compiled game

To build once on Linux, include `learn.rl` just as the Python helper does. Run these commands in the directory containing the game.

```bash
learn=$(python -c 'from rlc import stdlib_file; print(stdlib_file("learn.rl"))')
rlc rockpaperscissor.rl "$learn" --python -o wrapper.py
rlc rockpaperscissor.rl "$learn" --shared --pylib -o lib.so
```

Keep both outputs together and load the wrapper from Python on a compatible system.

```python
from rlc import Program

with Program("./wrapper.py") as program:
    program.dump()
```

The remaining examples use `compile` so that edits to the game take effect on each run.

```python
from rlc import compile
from ml.env import SingleRLCEnvironment, exit_on_invalid_env

with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
```


## Understanding `SingleRLCEnvironment`

`SingleRLCEnvironment` is a Python class that takes a compiled `Program` and exposes the helper functions typically expected from a reinforcement learning environment. It serves as a bridge between your Rulebook program and GYM-style interfaces.

For this wrapper to work correctly, certain information must be present and properly defined in the Rulebook program. To validate this, the function `exit_on_invalid_env` is provided. It will check the structure of your `Program` and exit with descriptive error messages if the expected types or functions are missing or incorrect.

Specifically, it checks that:

- A main action `play()` exists, and its coroutine return type is `Game`.
- The game provides `fun score(Game game, Int player_id) -> Float` or a `score` field on `Game`.
- Every action's arguments implement the `Enumerable` trait. This trait is required to enumerate all possible actions and construct action tables.

Additionally, `exit_on_invalid_env` will emit warnings if the program contains objects meant to be used in training (e.g., tensors) but that lack a valid serialization strategy.

For example, consider this modification to the `play` action:

```rlc
@classes
act play() -> Game:
    act player1_move(frm Gesture g1)
    frm local_var : Int
    act player2_move(frm Gesture g2)
```

This will trigger a warning like the following:

```
WARNING: obj.local_var is of type Int, which is not tensorable. Replace it instead with a BInt with appropriate bounds, specify how to serialize it, or wrap it in a Hidden object. It will be ignored by machine learning.
```

A field omitted from the observation still exists in the simulation. Check that the agent can see the information it needs. Remove `local_var` before continuing.

A `SingleRLCEnvironment` includes:
* A game state, created by executing the user-defined `play` action.
* References to user-defined functions such as `score` and `get_current_player`.
* An action table for the current group of choices. The same index can refer to different actions on different turns.
* A copy of the current player’s score and the score received in the previous step.

## Dumping the State

You can print the current game state as follows:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    env.print()
```

```
{resume_index: 1, g1: paper, g2: paper}
```

To obtain a tensor serialization of the state, use `get_state()`:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    print(env.get_state())
```

In this example, the serialized state is a one-hot representation:
- The first three floats encode the first move in declaration order (paper, rock, scissors).
- The next three floats do the same for player 2.
- The Python wrapper’s `get_state()` uses observer 0 and sets the final float to zero. Use `env.get_current_player()` to find out who acts next.

```
[[[1.]]
 [[0.]]
 [[0.]]
 [[1.]]
 [[0.]]
 [[0.]]
 [[0.]]]
```
## Action tables

The policy has one output per slot in the largest action table. Each distinct group of choices has its own table. The table is selected by `resumption_group`, which maps the current game state's `resume_index` to its group, so resumption points that offer the same choices share a table. In rock-paper-scissors, both players use slots 0 through 2, so the policy needs three outputs. Slot 1 selects rock for whichever player is moving.

Call `env.actions()` before stepping to look up the move for a slot. The next step can give the same slot a different meaning. Use `env.get_action_count()` for the fixed policy width.

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    print("Here are the game actions:")
    print([action for action in env.actions()])
```

Running this program will print:

```
Here are the game actions:
[player1_move {g1: paper}, player1_move {g1: rock}, player1_move {g1: scissor}]
```

## Valid Actions

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    print("Here is a NumPy array indicating which actions are currently valid:")
    print(env.get_action_mask())
```

```
Here is a NumPy array indicating which actions are currently valid:
[1 1 1]
```

The mask has the fixed policy width. It contains zeros for moves whose preconditions fail and for unused slots when the current table is shorter.

## Applying actions

Pass a legal slot index to `step`. It returns the change in the acting player’s score since that player’s previous update.

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    env.print()
    env.step(2) # 2 is the index in the list of actions you can access with env.actions()
    env.print()
```
```
{resume_index: 1, g1: paper, g2: paper}
{resume_index: 2, g1: scissor, g2: paper}
```

## Score

You can view the total score using:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    env.step(1)
    env.step(2)
    env.print()
    print(env.current_score)
```

This prints an array where the *i*-th element represents the total score of player *i*. In the example, player 0 plays rock, player 1 plays scissors, and player 0 receives a score of 1.0:

```
{resume_index: -1, g1: rock, g2: scissor}
[1.0]
```

You can also query the score obtained in the most recent step, instead of the cumulative score:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    env.step(1)
    env.step(2)
    print(env.step_score(0))
```

```
1.0
```

## End of the Game

There are two ways to check whether the game has ended. The first is by using `is_done_underling()`:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    env.step(1)
    env.step(2)
    print(env.is_done_underling())
```

This checks whether the game has reached a terminal state. The output in this example is:

```
True
```

The second mechanism is discussed in the multiplayer section.

## Multiplayer

In your Rulebook code, you can enable multiplayer support by defining two additional functions: `get_num_players` and `get_current_player`. For example, add the following to your Rulebook file:

```rlc
fun get_num_players() -> Int:
    return 2

fun get_current_player(Game game) -> Int:
    if can game.player1_move(Gesture::rock):
        return 0
    return 1
```

Recompile after adding these functions. Run the following snippets inside the `with compile(...) as program` block. Each starts a new game.

```python
env = SingleRLCEnvironment(program, solve_randomness=True)
print(env.get_current_player())
env.step(1)
print(env.get_current_player())
```

This prints:

```
0
1
```

## Multiplayer End of Game

Each step updates the acting player's score. When player 1 plays scissors against rock, the game ends and player 1 receives a loss. Player 0 still needs to receive the win. Call `step` once for each remaining player until `is_done_for_everyone()` returns `True`. During these final steps, the wrapper ignores the action index.

```python
env = SingleRLCEnvironment(program, solve_randomness=True)
print(env.current_score)
env.step(1)
print(env.current_score)
env.step(2)
print(env.current_score)
print(env.is_done_underling())
print(env.is_done_for_everyone())
env.step(1)  # fake final action; the argument can be anything
print(env.current_score)
print(env.is_done_for_everyone())
```

`is_done_underling` checks if the actual game logic has reached a terminal state.
`is_done_for_everyone` checks if all players have had the chance to observe the final state.
Only after `is_done_for_everyone` returns `True` will the scores reflect the full outcome of the game.

```
[0.0, 0.0]
[0.0, 0.0]
[0.0, -1.0]
True
False
[1.0, -1.0]
True
```

## Random Actions

You can specify that certain actions belong to a special player `-1`, which represents a random agent:

```rlc
fun get_num_players() -> Int:
    return 1

fun get_current_player(Game game) -> Int:
    if can game.player1_move(Gesture::rock):
        return 0
    return -1
```

When actions belong to player `-1`, they are automatically executed by sampling uniformly from the set of valid actions.

```python
exit_on_invalid_env(program)
env = SingleRLCEnvironment(program, solve_randomness=True)
print(env.current_score)
env.step(1)
print(env.is_done_for_everyone())
print(env.current_score)
```

```
[0.0]
True
[1.0]  # The final result is random.
```

You can disable automatic execution of random actions by setting `solve_randomness=False`:

```python
env = SingleRLCEnvironment(program, solve_randomness=False)
```

In this case, you must manually check when a random action needs to be taken and handle it yourself.

## Hidden Information

To handle hidden information—data that should not be visible in the tensor serialization—you can use the `Hidden` type from the standard library.

Here's an updated version of the program using hidden actions:

```rlc
import machine_learning

enum Gesture:
    paper
    rock
    scissor

@classes
act play() -> Game:
    act player1_move(frm Hidden<Gesture> g1)
    act player2_move(frm Hidden<Gesture> g2)

fun score(Game game, Int player_id) -> Float:
    if !game.is_done():
        return 0.0
    let winner = -1
    if game.g1.value.value == (game.g2.value.value + 2) % 3:
        winner = 0
    if game.g2.value.value == (game.g1.value.value + 2) % 3:
        winner = 1

    if winner == -1:
        return 0.0
    if winner == player_id:
        return 1.0
    return -1.0

fun get_num_players() -> Int:
    return 1

fun get_current_player(Game game) -> Int:
    let x : Hidden<Gesture>
    if can game.player1_move(x):
        return 0
    return -1
```

Running the following:

```python
with compile(["./rockpaperscissor.rl"]) as program:
    exit_on_invalid_env(program)
    env = SingleRLCEnvironment(program, solve_randomness=True)
    print(env.get_state())
```

produces an observation containing only the trailing zero. Both hidden moves are omitted.

`HiddenInformation` works similarly but allows you to specify which player is permitted to view the hidden data.

### Gotcha: values computed from a secret are visible

`Hidden` protects the value it wraps, not what you compute from it. Every other `frm` variable of a type that can be observed, such as a `Bool`, an enum or a `BInt`, is part of the observation of every player, including the flags that only control a loop:

```rlc
@classes
act play() -> Game:
    frm secret : Hidden<BInt<0, 10>>
    act draw(BInt<0, 10> card)
    secret.value = card
    frm is_high = card > 5   # every player sees this, and learns about the card
    act guess(Bool high)
```

**Nothing warns you about it.** The warning about types that are not tensorable is printed for an `Int` or a `Float`, which are left out of the observation, and not for a `Bool`, which is in it. Wrap the derived value too:

```rlc
    frm is_high : Hidden<Bool>
    is_high.value = card > 5
```

A test that compares `observation_tensor_size` with the number you expect notices when a new variable becomes visible.

## Custom Tensor Representation

Your machine learning algorithms might require custom tensor representations different from the default one provided. You can define these by implementing two simple functions:

```rlc
fun write_in_observation_tensor(T obj, Int observer_id, Vector<Float> output, Int counter)
fun size_as_observation_tensor(T obj) -> Int
```

For example, to serialize the `Gesture` enum as a single float instead of a one-hot vector:

```rlc
fun write_in_observation_tensor(Gesture obj, Int observer_id, Vector<Float> output, Int counter):
    output[counter] = 2.0 * ((float(obj.value) / float(max(obj))) - 0.5)
    counter = counter + 1

fun size_as_observation_tensor(Gesture obj) -> Int:
    return 1
```

The line:

```rlc
output[counter] = 2.0 * ((float(obj.value) / float(max(obj))) - 0.5)
```

works as follows:
- `float(obj.value)` converts the enum's integer value to a float.
- Dividing by `float(max(obj))` scales the value to the [0, 1] range.
- Subtracting `0.5` recenters it to [-0.5, 0.5].
- Multiplying by `2.0` scales it to the [-1.0, 1.0] range.

This maps the three enum values to `-1.0`, `0.0`, and `1.0`.

When writing to the output vector, it is guaranteed that there is enough space, but you must manually update the `counter` to track how many floats you've written:

```rlc
counter = counter + 1
```

Finally, `size_as_observation_tensor` must return the maximum number of floats your type will ever write:

```rlc
fun size_as_observation_tensor(Gesture obj) -> Int:
    return 1
```
