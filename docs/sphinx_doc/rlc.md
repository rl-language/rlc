# Compiler and tools

The [LLVM](https://llvm.org)-based `rlc` compiler reads Rulebook source files and their imports. Choose an executable to run a standalone program, a shared library and bindings to embed it, or the interpreter to run a generator. See the [language reference](language-reference.md#rlc) for command examples.

The diagram shows how the compiler and companion tools use the same sources.

```{graphviz}

digraph RLC_Compiler {
    /*––Layout––*/
    rankdir = LR;
    nodesep = 0.6;
    ranksep = 1;

    /*––Global node / edge styling––*/
    node [shape=box, style=filled, color="#dddddd",
          fontname="Helvetica", fontsize=10];
    edge [arrowsize=0.7];

    /*––Input & compiler––*/
    rl_file [label="file.rl",
             shape=note, style="filled,rounded",
             color="#8ecae6", fontcolor="#0a3045"];
    rlc     [label="rlc",
             shape=box3d, color="#219ebc", fontcolor="white"];

    /*––Outputs, all kept on the same vertical line––*/
    subgraph cluster_outputs { rank=same;
        executable [label="Executable"];
        shared     [label="Shared Library"];
        static     [label="Static Library"];
        header     [label="header.h"];
        godot      [label="Godot-CPP Module"];
        csharp     [label="C# Wrapper"];
        python     [label="Python Wrapper"];
    }

    /*––Edges––*/
    rl_file -> rlc;

    rlc -> executable;
    rlc -> shared  ;
    rlc -> static ;
    rlc -> header;
    rlc -> godot;
    rlc -> csharp  ;
    rlc -> python;
}
```

RLC produces:
* **native executable**, pretty much the same as the output of a c/cpp file compiled with clang.
* native libraries to reuse in other languages.
* a wrapper to use the library in that language.

## Command line options

The `rlc` executable supports a large number of command line flags.  Most of
them mirror the options of typical C/C++ compilers.  The options can be grouped
in a few categories: **introspection**, **output generation**, **compilation** and
**miscellaneous** features.  Run `rlc --help` for the options supported by your installed version.

### Introspection options

* `--token` – lex the input file and print the token stream.
* `--dot` – dump the action graph in GraphViz format.
* `--graph` – dump a machine parsable description of the action graph.
* `--graph-filter <regex>` – print only actions whose name matches the regular
  expression.
* `--graph-only-actions` – omit non action functions from the dumped graphs.
* `--graph-inline` – inline calls inside the graph visualization.
* `--unchecked` – print the AST before type checking and exit.
* `--type-checked` – print the AST after type checking but before template
  expansion and exit.
* `--before-template` – dump the IR just before templates are instantiated.
* `--after-implicit` – dump the IR after implicit instantiation has completed.
* `--flattened` – dump the IR after control flow has been flattened.
* `--rlc` – print the final RLC IR and exit.
* `--ir` – dump the generated LLVM IR.
* `--mlir` – dump the MLIR representation.
* `--print-ir-on-failure` – if compilation fails, print the IR that caused the
  failure.
* `--timing` – print the time taken by each compiler pass.
* `--hide-position` – do not print file and line information in IR dumps.
* `--hide-dl` – do not print the module data layout in IR dumps.
* `--print-included-files` – instead of compiling, print the contents of all
  files included during parsing.  Use `--hide-standard-lib-files` to omit files
  coming from the standard library.

### Output generation

* `--header` – emit a C header describing the compiled module and exit.
* `--c-sharp` – emit a C# wrapper and exit.
* `--python` – emit a Python wrapper and exit.
* `--godot` – emit a wrapper for Godot and exit.
* `--javascript` – emit a JavaScript wrapper for the program compiled to
  WebAssembly and exit. `--typescript` emits its TypeScript declarations.
  Both default to `--target wasm32-unknown-emscripten`. See
  [Interop with JavaScript and TypeScript](interoperating.md#interop-with-javascript-and-typescript).
* `--compile` – generate an object file without linking.
* `--shared` – produce a shared library instead of an executable.
* `-o <file>` – path of the output file to generate.
* `--clang <path>` – path to the `clang` binary used for linking.
* `--rpath <path>` – add an rpath entry to the produced binary (may be repeated).
* `--interpret` – run the `main` function of the program with the interpreter
  instead of compiling it. `--interpret=name` runs the function `name`
  instead. See [Interpreting programs](#interpreting-programs).
* `--interact=name` – start a parameterless action and choose its next
  call from standard input. See [Driving an action](#driving-an-action).
* `--action=NAME` – the action that the options below start, `play` by default. It
  must have no arguments and `@classes`.
* `--interpret=show`, `play_ui`, `pygame` or `canvas` – print the interface of the
  game as text, play it from the keyboard, or write it for pygame or for a web page.
  See [Game interfaces](game-interfaces.md). A program that has a function with that
  name runs its own.
* `--entry=NAME,...` – add these functions of the standard library, which are in the
  folder `entry`, for the action. `--entry=learn` adds what `rlc-learn` and
  `rlc-pygame` need from a compiled game.
* `--safe` – with `--interpret` or `--interact`, do not let the program use files. See
  [Programs that are not trusted](#programs-that-are-not-trusted).

* `--interpret-output <file>` – with `--interpret=name`, write the output of
  the function to `file`, then compile the program. See
  [Generating and compiling at once](#generating-and-compiling-at-once).

### Compilation flags

* `-O2` – enable optimizations and disable runtime checks.
* `--export-only <names>` – make only these functions callable from outside of
  the compiled program. See
  [Choosing what is exported](#choosing-what-is-exported).
* `-g` – generate debug information.
* `--emit-precondition-checks` – insert checks for function preconditions
  (enabled by default, disabled by `-O2`).
* `--emit-bound-checks` – insert array bounds checks (enabled by default,
  disabled by `-O2`).
* `--sanitize` – enable runtime sanitizer instrumentation.
* `--fuzzer` – build the program as a fuzzer; implies `--sanitize`.
* `--fuzz-mode=MODE` – what `--fuzzer` does: `legal` plays legal
  actions, `bytes` reads the actions from bytes and `ui` clicks on the interface.
  Without it, it calls the function `fuzz` of the program, or does `legal` if there
  is none. Any other name uses `entry/fuzz_MODE.rl` from the folders given with `-i`.
* `--fuzz-print=actions|clicks|tree|nothing` – what `--fuzzer` prints of each step. The
  default is `nothing`. `clicks` and `tree` need `--fuzz-mode=ui`: `clicks` prints what
  it clicks, and `tree` also each screen as text.
* `--fuzzer-lib <path>` – path to the library implementing the fuzzer runtime.
* `--pylib` – link against the Python interpreter.  When enabled assertions use
  the symbol `rl_py_abort`.
* `--pyrlc-lib <path>` – path to the Python wrapper support library; enables
  `--pylib` automatically.
* `--runtime-lib <path>` – path to the Rulebook runtime library.  If omitted the
  compiler uses the runtime distributed with `rlc`.
* `--target <triple>` – override the default target triple.
* `--abort-symbol <name>` – specify the symbol to call when an assertion fails.
* `--MD` – generate a makefile style dependency file alongside the output.
* `--expect-fail` – return exit code 0 if compilation fails and 1 on success
  (useful in tests).
* `--verbose`/`-v` – print verbose information while invoking external tools.

### Miscellaneous

* `-i <dir>` – additional include directories searched when resolving imports.
* `--pylib` and `--pyrlc-lib` – support linking against Python as described
  above.
* Extra object files or additional `.rl` sources can be passed on the command
  line after the main input file.  Directories specified with `-i` are searched
  for imported files.

## Choosing what is exported

Every function whose name does not start with an underscore can be called from
outside, such as from Python or JavaScript. That includes each instance of the
templates of the standard library, so the compiler has to optimize and keep many
functions that nobody calls. When you know which ones you need, name them:

```bash
rlc file.rl -O2 --shared --export-only=play,score,bot_* -o library.so
```

`*` stands for any text. All the functions with a matching name stay, including
their preconditions and what creates, copies and destroys the values they take
and return. The others can only be called by the program itself, and those that
it does not call are gone. A name that no function has is an error.

A wrapper that is generated for the program still has all functions. Calling
one that is not exported is an error.

A generator that runs with `--interpret-output` can export the functions that
the code it writes calls, with `export_always` of
[`export`](stdlib/export.md). The one that writes interfaces does.

## Interpreting programs

`rlc --interpret file.rl` runs `main` without compiling the program. What the
program prints goes to standard output and the exit code is the value `main`
returns. The interpreter is the one that evaluates compile time functions,
and it runs the program right after type checking. It initializes, copies
and destroys values with the same rules the compiler uses to generate the
implicit `init`, `assign` and `drop` functions, destroys values at the same
points as the compiled program, and runs template functions with the types
of each call. Preconditions are always checked and print the same message as
the compiled program, while `--emit-bound-checks` and
`--emit-precondition-checks` have no effect.

`rlc --interpret=name file.rl -o out.txt` runs the function `name`, which
takes no arguments, instead of `main`. When it returns a `String` the string
is written to the output after what the function printed, which is how a
generator writes a file (see `docs/format_strings_design.md`).

### Driving an action

Use `rlc --interact=play game.rl` to run a parameterless action. For example,
save the following as `game.rl`:

```rl
import serialization.print

act play() -> Game:
  act click(Int id) { id >= 0, id < 9 }
  print(id)
  act finish()
```

At each suspension the interpreter lists the choices and flushes the
`> ` prompt. Enter `click 4` or `0 4`, then `finish` or `0`. Numbers refer
to the current menu and start at zero. A test can replay the same session:

```sh
printf 'click 4\nfinish\n' | rlc --interact=play game.rl
```

For up to 256 combinations of booleans, enum members and bounded integers
per action, the menu lists each call that passes its precondition. A menu
number supplies all the arguments of such a call. For larger sets, or for
`Int` and `Float`, the menu shows the signature. Supply the arguments in
order, separated by spaces. Use `true` or `false` for booleans and the
member name for an enum. Other argument types are unsupported.

Invalid input and failed preconditions leave the action waiting for another
line. The session ends on completion, `:quit` or end of input. An empty
menu reports a dead end and exits with status 1. The host reads input only
in this mode. The action needs no input functions or `@classes` annotation.

### Generating and compiling at once

`rlc --interpret=name --interpret-output out.txt file.rl -o program` writes the
output of `name` to `out.txt` and then compiles the program, without the function
`name`. A generator can use what only the interpreter runs, so it is not part of
the compiled program. If the function fails, or returns an integer other than 0,
nothing is compiled.

### Programs that are not trusted

`rlc --interpret --safe file.rl` lets the program use only memory and its
output. Calling a function of the runtime library that does more, such as
`load_file`, stops the program with an error. `error_at` shows the lines of the
files of the program, but not those of others.

The compiler still reads the files that the program imports, from the
directory of the program and those given with `-i`. The memory and the time
that the program takes are not limited.

### Errors found by the interpreter

The interpreter reports errors that a compiled program would not detect:

* indexing an array outside of its bounds,
* reading a value that was never initialized, such as memory returned by
  `__builtin_malloc_do_not_use` before it is constructed,
* accessing memory outside of an allocation, or after it was freed,
* integer division by zero,
* calls nested deeper than 20000 levels.

Each error is followed by the calls that led to it, the innermost first:

```
division.rl:2:14: error: division by zero
    return x / y
             ^
division.rl:5:12: note: called from main
    return divide(4, 0)
           ^
```

Calls made by the functions the compiler generates, such as implicit `init`
and `assign` functions, are not shown. Deep recursions show only the ten
innermost and ten outermost calls. A failed assertion prints its message on
standard output, as the compiled program does, and reports it with the calls
on standard error.

Integers wrap around as in the compiled program, a `Byte` holds the values from
-128 to 127. The functions of the standard library that are implemented in C,
such as `print_string` and `append_to_string`, are implemented by the
interpreter as well. Other functions without a body cannot be called.

Action functions run as in compiled programs. Calling one returns the
frame of the action, suspended at its first action statement, and calling
the actions of the frame resumes it. Frames are values: a copy taken in the
middle of a game resumes on its own. `can`, `is_done`, `subaction`,
`subaction*`, `actions:` blocks, context arguments and frames that are
alternatives behave as in compiled programs, and calling an action whose
precondition does not hold prints the message a compiled program prints.
Globals initialized by a call, including those initialized by an action,
are initialized before `main`, each after the globals it reads.

Programs whose `main` is written in another language cannot be interpreted.

## rlc-lsp and autocomplete

rlc-lsp is a [language server](https://en.wikipedia.org/wiki/Language_Server_Protocol) for the Rulebook language. It allows users to get autocomplete in their ide.

Notice that rlc-lsp must be in PATH, so if you are using the PIP package of rulebook, you must start your editor from the shell that has already enabled the virtual environment that installed rl\_language or rl\_language\_core.

### VSCODE
`vscode` has a plugin available in the plugin store called `rl-lsp` and `rl-language` that enables autocomplete and syntax highlighting.

### VIM with YouCompleteMe
On `vim`, if you use `YouCompleteMe` you can get access to automplete by adding the following to your .vimrc file.

```
au BufRead,BufNewFile *.rl set filetype=rl

let g:ycm_language_server = [ {
            \    'name': 'rulebook',
            \     'cmdline': [ 'rlc-lsp', '--stdio' ],
            \     'filetypes': [ 'rl' ]
            \   }]

```

## rlc-test

rlc-test runs all functions with no arguments found in the input file that return a bool called test_\* .

```rlc
fun test_return_success() -> Bool:
    return true
```

```bash
rlc-test file.rl
```

`--filter <regex>`, or `-k`, runs only the tests with that in their name. `--interpret` runs them with the interpreter of `rlc` instead of compiling the program. A few tests of a large program start much sooner that way, but each of them runs slower, so compile it to run all of them:

```bash
rlc-test file.rl --interpret -k "attack|damage"
```

With `--interpret` a test that stops the program, as a failed assert does, fails, and the ones after it still run.

This program is only available in a pip installation.

## rlc-random

rlc-random runs random actions on a program with a finite amount of actions, and does until it reaches the end of the program. It prints the selected actions.

This tool is useful as a command line utility to quickly test a interactive program, or to produce a trace useful to some other program.

To be usable with rlc-random, a program just requires that to have a entry point with the following signature `act play() -> Game`, and that all `action statements` that appear in `play` are enumerable, or have a validator with a function [`from_random`](./language_tour.md#actions-with-many-values) for the arguments that are not. An action with such a function counts once when one is picked, however many values its arguments have.

This program is only available in a pip installation.

## rlc-learn

rlc-learn uses an off-the-shelf implementation of PPO to maximize some metric in a given Rulebook program. This tool is intended to be used to perform sanity checks by those that wish to roll out their own machine learning algorithm, or by those that do not have knowledge of reinforcement learning and wish to use an acceptable off-the-shelf implementation. A basic tutorial is shown [here](./tutorial.md).

The command accepts a number of options controlling how the program is
compiled and how the training loop behaves.  All options from
`make_rlc_argparse` are available together with a set of flags specific to
reinforcement learning.

### How training works

Every seat of a game is trained as its own trajectory.  A transition starts
when a player has to decide and ends at the next decision of the same player,
or when the game ends.  Its reward is the change of that player's `score`
in between, so the moves of opponents and of the random player (`-1`) are
part of the environment as that player sees it.  Observations are written
with `to_observation_tensor(game, player, ...)` from the point of view of the
player who acts, and a one-hot of that player is appended, so one network can
play every seat.  The trained network plays all seats against itself.

Actions are indexes into the policy table of the active resumption group.
The network receives the group as an input and, by default, has a separate
output head for each group, so the same index in two groups never shares a
logit.

Every `--eval-interval` updates the network plays `--eval-games` games against
a random player, and against the oldest kept snapshot when league play is
enabled, and optionally against a short lookahead player.  For single player
games the score of a random policy is reported for comparison.  Metrics are printed, appended to `metrics.jsonl` in the log
directory and written as tensorboard logs.  The most useful ones are
`eval/vs_random_win_rate`, `eval/vs_random_learner_score` and
`episode/score_p<N>`.

### Options

* `--include`/`-i <dir>` – add `<dir>` to the search path for additional
  `.rl` files when compiling the environment.
* `--stdlib <dir>` – path to an alternative Rulebook standard library.
* `--pyrlc <path>` – location of the Python wrapper runtime library.
* `--rlc`/`-c <path>` – path to the `rlc` compiler executable.
* `--runtime`/`-rt <path>` – path to a custom Rulebook runtime library.
* `--extra-rlc-args <args>` – additional arguments forwarded to `rlc`.
* `--output`/`-o <file>` – file where the trained network is written
  (default `network`).  The file stores the network together with the layout
  of the game it was trained on and can be passed to `rlc-play` and
  `rlc-probs`.
* `--load <file>` – initialize a fresh run with saved network weights.
  The game must have the same observation size and policy tables.
* `--resume <file>` – restore a full training checkpoint, including Adam,
  league opponents, pending decisions and random generators. Repeat the
  original training options and use the same compiled game. The step target
  includes previous steps. Increasing it changes the learning rate schedule.
  Active games are replayed from their initial seeds and moves, so exact
  recovery requires deterministic game logic and device operations.
  Older weights-only files work with `--load`. Only open trusted checkpoints.
* `--total-steps <n>` – number of decisions taken by the trained network
  before training stops.
* `--envs <n>` – games played in parallel (default `32`).
* `--steps-per-env <n>` – decisions collected from each game between updates
  (default `128`).  The batch of an update is about `envs * steps-per-env`
  transitions.
* `--epochs <n>`, `--minibatches <n>` – passes over each batch and the
  number of minibatches each pass is split into (defaults `10` and `8`).
* `--lr <value>` – Adam learning rate (default `2.5e-4`).  It decays
  linearly to zero over `--total-steps` unless `--no-anneal-lr` is given.
* `--gamma <value>`, `--gae-lambda <value>` – discount and GAE parameter
  (defaults `0.99` and `0.95`).
* `--clip-param <value>` – PPO clipping threshold (default `0.2`).
* `--entropy-coeff <value>` – weight of the entropy bonus (default `0.02`).
* `--final-entropy-coeff <value>` – decay the entropy weight linearly from
  `--entropy-coeff` to this value over the run.  A negative value, the
  default, keeps it constant.
* `--vf-coeff <value>` – weight of the value loss (default `0.5`).
* `--value-norm` – train the value head on returns normalized by their
  running mean and standard deviation, so the value loss does not depend on
  the range of the game's scores.  The statistics are stored in the
  checkpoint.  It is off by default: on connect four, whose scores are
  already between -1 and 1, it did not help.
* `--max-grad-norm <value>` – gradient norm clipping (default `0.5`).
* `--target-kl <value>` – stop the epochs of an update early when the
  approximate KL divergence grows past this value.  `0` disables it.
* `--hidden-size <n>`, `--layers <n>` – width and depth of the policy and
  value networks.  By default the width is the largest of the observation
  size, the largest policy table and `256`, so the network grows with the
  game, and each network has `3` hidden layers.  The policy and the value have
  separate networks, so large games need about twice the memory of a single
  network of that width.
* `--action-head group|shared` – `group` (default) uses one output head per
  resumption group.  `shared` uses one set of output slots for all groups,
  which needs less memory when the game has very many actions.
* `--league-play` – play part of the games against frozen earlier networks.
  `--league-ratio` sets that fraction (default `0.5`), `--snapshot-interval`
  the number of updates between snapshots (default `10`) and `--pool-size`
  the number of snapshots kept (default `10`).
* `--league-sampling pfsp|uniform` – how earlier networks are picked.
  `pfsp` (default), prioritized fictitious self-play as in AlphaStar, picks
  a network the learner beats with probability `x` with weight `(1 - x)^2`,
  so training focuses on opponents it still loses to.  `uniform` picks them
  uniformly.
* `--random-opponent-ratio <value>` – fraction of games in which every seat
  but one plays uniformly at random (default `0.1`, ignored for single
  player games).  Pure self-play tends to settle on a few lines of play and
  can lose to moves it never saw.  A small fraction keeps unusual positions
  in the training data.
* `--lookahead-opponent-ratio <value>` – fraction of games in which every
  seat but one is played by the lookahead player described under
  `--eval-lookahead` (default `0`).  It copies the game state for every
  candidate move, so it is only practical for games with few actions.
* `--eval-interval <n>`, `--eval-games <n>` – updates between evaluations
  (`0` disables them) and games per evaluation.
* `--eval-lookahead` – also evaluate against a player that takes any move
  that wins on the spot, avoids moves that let an opponent win with one
  reply and otherwise plays at random.  It copies the game state for every
  candidate move, so it is only practical for games with few actions.
* `--eval-temperature <value>` – sampling temperature of the network during
  evaluation (default `1`).  Lower values play the likely moves more often
  and `0` always plays the most likely one.
* `--model-save-frequency <n>` – updates between checkpoints (default `20`).
  A checkpoint is also written when training ends.
* `--max-episode-length <n>` – cut training and evaluation games after
  this many decisions across all seats, excluding chance draws. Evaluation
  uses the scores at the cutoff. The default `0` disables the limit.
* `--seed <n>`, `--device <name>` – random seed and torch device.  The
  default `auto` uses CUDA when torch can find a GPU and the CPU otherwise.
* `--log-dir <dir>` – where metrics are written.  A new temporary directory
  is used by default.
* `--no-tensorboard` – do not start a TensorBoard server or write
  tensorboard logs.

This program is only available in a pip installation.

## rlc-search

rlc-search looks for good training options of rlc-learn on a given Rulebook program. It trains every configuration of a search space, each in its own process, and scores it by the mean of its evaluations over the last part of training. For games with several players the default score is the win rate against the lookahead player; for one player games it is the score of the network.

```
rlc-search game.rl -p lr=1e-4,2.5e-4,1e-3 -p epochs=4,10 --seeds 2 --workers 4 --total-steps 1000000
rlc-search game.rl -p lr=log:1e-4:1e-3 -p layers=int:2:4 -p random_opponent_ratio=0:0.3 --trials 20 --workers 4
```

Parameter names are the fields of `ml.ppo.train.Config`, such as `lr`, `envs`, `steps_per_env`, `epochs`, `minibatches`, `ent_coef`, `gamma`, `gae_lambda`, `clip`, `hidden`, `layers`, `random_opponent_ratio` or `lookahead_opponent_ratio`. A list of choices is searched exhaustively; when a range is given, or `--trials` is set, configurations are sampled at random instead. At the end the configurations are listed from best to worst, and the best one is printed as rlc-learn options. Results are appended to `results.jsonl` in the output directory, and running the same command again with the same `--output-dir` skips the runs that already finished. The `search.json` manifest records the compiled game, training settings, configurations and scoring options. Choose a new output directory if these change or if an older search has no manifest.

A network can learn to exploit the fixed evaluation opponent without getting stronger in general. Training against the lookahead player, for instance, raises the score against it while making the network weaker against other networks. `--round-robin <games>` plays every final network against every other one and reports the mean win rate next to the score.

Options:

* `-p, --param NAME=VALUES` – parameter to search: choices `a,b,c`, a uniform range `low:high`, a log-uniform range `log:low:high` or an integer range `int:low:high`.  Can be repeated.
* `--set NAME=VALUE` – fixed value of a Config field for every run.  Can be repeated.
* `--trials <n>` – number of random configurations (default `0`: every combination of choices).
* `--seeds <n>` – runs per configuration, starting from `--seed` (default `1`).
* `--total-steps <n>` – training steps of every run (default `1000000`).
* `--workers <n>` – runs trained at the same time (default `1`), each with `--threads` torch threads (default `1`).
* `--metric <name>` – `lookahead`, `random` or any key of `metrics.jsonl`.
* `--score-tail <fraction>` – fraction of training at the end whose evaluations are averaged (default `0.2`).
* `--eval-games <n>`, `--evals-per-run <n>` – games per evaluation (default `200`) and evaluations spread over each run (default `20`).
* `--round-robin <games>` – games per pair of final networks; `0` disables it.
* `--device <name>` – device of every run (default `cpu`).
* `--no-tensorboard` – do not start TensorBoard or write its logs.  Otherwise a TensorBoard server is started on the output directory: every run appears with its training curves, and the HParams tab lists the parameters of each run with its score, speed and round robin result.
* `--output-dir <dir>` – where runs, `results.jsonl` and `summary.json` are written.

## rlc-play

Given a Rulebook program file.rl, and the network obtained from `rlc-learn file.rl`, rlc-play generates a playout of that environment from start to finish according to the probabilities assigned by the network. A basic tutorial is shown [here](./tutorial.md).

This program is only available in a pip installation.


## rlc-probs

rlc-probs uses the network generated by rlc-learn to display on screen the actions available to the network in a given state of the input interactive program, and their respective probabilities. This tool is intended to be use to inspect the decision making skills of a trained network, beside gaining more insight than observing a single decision at the time.

A basic tutorial is shown [here](./tutorial.md).

This program is only available in a pip installation.



## rlc-action

Applies a execution trace to a rulebook program, and then prints the final result. This tool is useful to check if a trace is valid, if the traced program is correct.

The command accepts the standard compilation flags exposed by
`make_rlc_argparse` together with a few options controlling how the trace is
executed.  Below is a description of every available flag:

* `source_file` – path to the `.rl` source file (or a Python wrapper produced
  with `rlc --python`) to run.
* `action_file` – text file containing one action per line.  Use `-` to read
  from standard input.
* `--load`/`-l <file>` – load a previously saved binary state before applying
  the actions.
* `--output`/`-o <file>` – write the final state to `<file>` in binary format
  instead of printing it on screen.
* `--ignore-invalid`/`-ii` – skip actions that fail to parse or cannot be
  applied rather than stopping with an error.
* `--print-all`/`-all` – echo each line from the trace before executing it.
* `--pretty-print`/`-pp` – pause after each action and pretty print the current
  state, waiting for user input to continue.
* `--show-actions`/`-a` – list all available actions defined in the program and
  exit.
* `--include`/`-i <dir>` – additional include directories used when compiling
  the Rulebook program.
* `--stdlib <dir>` – path to a custom standard library.
* `--pyrlc <path>` – location of the Python wrapper runtime library.
* `--rlc`/`-c <path>` – explicit path to the `rlc` compiler.
* `--runtime`/`-rt <path>` – alternative runtime library to link against.
* `--extra-rlc-args <args>` – extra command line arguments forwarded verbatim
  to `rlc` during compilation.

This program is only available in a pip installation.


## Tools for compiler people

This section of the document talks about the internal components of RLC, and is meant for compiler developers, not users of the language. If you are confused about what this means and you are wondering if this section is for your, it is not, although you can still read it if you are interested in knowing what goes on under rlc hood.

## RLC internals

RLC is a [LLVM](https://llvm.org) and [MLIR](https://mlir.llvm.org) based compiler. It has a custom recursive descent parser, and a custom AST built on top of MLIR, called the RLC Dialect.

```{graphviz}

digraph RLC_Pipeline_V {
    rankdir = TB;           /* vertical (top-to-bottom) layout          */
    nodesep = 0.6;
    ranksep = 1;
    dpi     = 100;          /* higher resolution                        */

    node [shape=box, style=filled, color="#dddddd",
          fontname="Helvetica", fontsize=11];
    edge [arrowsize=0.7];

    /* main pipeline */
    lexer                 [label="Lexer"];
    parser                [label="Parser"];
    unchecked_ast         [label="Unchecked AST"];
    typechecked_ast       [label="Typechecked AST"];
    implicit_instantiation[label="Implicit Instantiation"];
    flattened             [label="Flattened"];
    action_rewriting      [label="Action Rewriting"];
    llvm_ir               [label="LLVM IR"];
    file_a                [label="file.a"];
    linker                [label="Linker"];
    lib_so                [label="lib.so"];

    /* auxiliary */
    libruntime [label="libruntime", shape=note,
                style="filled,rounded", color="#8ecae6",
                fontcolor="#0a3045"];
    wrappers   [label="Wrappers"];

    /* sequential flow */
    lexer  -> parser
    parser -> unchecked_ast
    unchecked_ast -> typechecked_ast
    typechecked_ast -> implicit_instantiation
    implicit_instantiation -> flattened
    flattened -> action_rewriting
    action_rewriting -> llvm_ir
    llvm_ir -> file_a
    file_a  -> linker
    linker  -> lib_so

    /* extra edges */
    libruntime -> linker ;
    implicit_instantiation -> wrappers;
}
```

### Lexer
The lexer of RLC takes the input file and turns them into token to be consumed by the parser. There is nothing fancy here except that since the language has semantical whitespaces, the lexer must keep track of the indentation.

You can see the token stream with `rlc --token file.rl`

### Parser
The parser is a recursive descent handwritten parser, the parser takes the tokens, and creates on the fly the unchecked AST.


### Unchecked AST
Before typechecking the AST of the language is unchecked, it means that almost every non trivial operation is marked as having unknown type.

You can see the token stream with `rlc --unchecked file.rl`

### Typechecked AST

The typechecked IR knows all types of all expressions, except for templates, which have been typechecked, but are not expanded yet.

Ideally, all static errors in the input program should be discovered during typechecking. In practice this is true for every error except errors relating to `drop`, `init` and `assign` when they are used inside templates.

You can see the token stream with `rlc --type-checked file.rl`


### Implicit instantiation

During the implicit instantiation step templates end up being generated, and implicit init, drop and assign functions emitted.

After the implicit step, no object of the module can be a template, and all non external declared entities must have been discovered.

You can see the token stream with `rlc --after-implicit file.rl`

Wrappers for other languages are emitted after this step, when all concrete functions are accounted for.

### Flattened

During the flattening step all control flow constructs are removed and replaced with jumps.

You can see the token stream with `rlc --flattened file.rl`

### Action rewriting

During action rewriting all Action Functions `act $name() -> $Type:` end up being replaced with the functions they declare. This includes:
* `fun $name() -> $Type:`
* `fun can_$name() -> Bool:` if the action function `$name` has a precondition.
* `fun $act($Type, args...)` for each action statement called `$act` in `$name`
* `fun can_$act($Type, args...) -> Bool` for each action statement called `$act` in `$name`
* `fun is_done($Type) -> Bool`

After action rewrting the module contains only types and functions.

### Lowering to LLVM IR

The module is translated to LLVM IR to be optimized and compiled.

You can see the token stream with `rlc --ir file.rl` to see the LLVM ir. You can use `rlc --ir file.rl -O2` if you want to see the optimized IR.

### Making IR more readable

When printing the RLC IR you can pass `--hide-positions` and `--hide-dl` to omit the module data layout and the module debug positions. That makes the IR slightly more readable.

### MLIR

I know you are looking for a explanation of how MLIR works since MLIR documentation is arcane. Good luck!

Once you figure it out: RLC uses MLIR as a mere intermediate rappresentation generator, and as a way to convert to LLVM IR. We use nothing about Dialect interoperability or tensorial stuff. Every MLIR operation we use(except when converting to LLVM IR) is custom made for RLC.

In practice what we get out MLIR is:
* the pipeline infrastructure
* the declarative way of creating new operation types
* the textual serializers for MLIR
* mlir-opt which runs single passes of mlir
* some basic type interfaces
* MLIR dataflow analysis

### Running single RLC passes

If you want to run a RLC pass in isolation after a particular step of the rlc pipeline, say the typechecking step, you can run

```
rlc --type-checked file.rl -o - | rlc-opt --PASS_NAME
```
