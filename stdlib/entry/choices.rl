# What the fuzz modes of `rlc` share, which are the files `entry/fuzz_*.rl`.
#
# A mode plays a game until something goes wrong. It asks a `Choices` what to do
# each time, which follows either the input of libFuzzer or a seed. A program can
# declare `check` to say what must be true during the whole game:
#
#     fun check(Game game):
#         assert(game.hits <= game.shots, "more hits than shots")

import action
import collections.vector
import serialization.print
import string

# What a fuzzer prints of its steps, as `--fuzz-print` says.
const PRINT_NOTHING = 0
const PRINT_ACTIONS = 1
const PRINT_CLICKS = 2

# A game that says when it is over, as every action does.
trait<G> Playable:
    fun is_done(G game) -> Bool

# A game with a `check`, which stops the program when something is wrong. The fuzz
# modes call it at the start and after each action.
trait<G> Checked:
    fun check(G game)

# Calls the `check` of a game, if it has one.
fun<G> check_game(G game):
    if game is Checked:
        check(game)

# What a fuzzer does next. libFuzzer gives an input and learns which inputs reach
# new code. Without it, as in the interpreter, the choices are random.
cls Choices:
    Vector<Byte> _input
    Int _position
    Int _steps
    Bool _has_input
    Int _printed
    Int _random

    # Follows an input. The same input always makes the same choices.
    fun read(Vector<Byte> input):
        self._input = input
        self._position = 0
        self._has_input = true

    # Chooses at random for some steps. The same seed always makes the same
    # choices.
    fun randomize(Int seed, Int steps):
        self._random = seed
        self._steps = steps
        self._has_input = false

    # Says what to print of each step, with one of the constants above.
    fun print_steps(Int printed):
        self._printed = printed

    # Whether to print each action that is played.
    fun prints_actions() -> Bool:
        return self._printed == PRINT_ACTIONS

    # Whether to print what is clicked, as commands of `play_ui`.
    fun prints_clicks() -> Bool:
        return self._printed == PRINT_CLICKS

    # Prints a remark between the steps, unless nothing is printed.
    fun remark(String text):
        if self._printed != PRINT_NOTHING:
            print("# "s + text)

    # Whether the choices come from an input. A mode must then play one game only,
    # and stop the program when it finds a problem.
    fun has_input() -> Bool:
        return self._has_input

    # Whether there is something else to do. Call it once before each step.
    fun next() -> Bool:
        if self._has_input:
            return self._position < self._input.size()
        self._steps = self._steps - 1
        return self._steps >= 0

    # A random number that is not negative. This file does not import `rng`, since a
    # game can have a file with that name.
    fun _random_number() -> Int:
        self._random = self._random + 0x9e3779b97f4a7c15
        let z = self._random
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9
        z = (z ^ (z >> 27)) * 0x94d049bb133111eb
        return (z ^ (z >> 31)) & 0x0fffffffffffffff

    # Returns the next byte, or 0 when the input is over.
    fun next_byte() -> Byte:
        if !self._has_input:
            return byte(self._random_number() & 255)
        if self._position >= self._input.size():
            return byte(0)
        self._position = self._position + 1
        return self._input.get(self._position - 1)

    # Returns a number from 0 to `count - 1`. It takes only the bytes that it
    # needs, so that each byte of an input matters.
    fun choose(Int count) -> Int { count > 0 }:
        if !self._has_input:
            return self._random_number() % count
        let value = 0
        let limit = 1
        while limit < count:
            value = value * 256 + (int(self.next_byte()) & 255)
            limit = limit * 256
        return value % count

    # Replaces `action` with the one that the next bytes spell. Returns false when the
    # input is over.
    fun<A> read_action(A action) -> Bool:
        if self._has_input:
            return parse_action_optimized(action, self._input, self._position)
        let bytes : Vector<Byte>
        while bytes.size() < 64:
            bytes.append(self.next_byte())
        let position = 0
        # a longer action is not read, which only costs a step
        parse_action_optimized(action, bytes, position)
        return true
