# What the fuzz modes of `rlc` share, which are the files `entry/fuzz_*.rl`.
#
# A mode plays a game as the bytes of libFuzzer say, until something goes wrong. A
# program can declare `check` to say what must be true during the whole game:
#
#     fun check(Game game):
#         assert(game.hits <= game.shots, "more hits than shots")

# What a mode prints of its steps, as `--fuzz-print` says.
const PRINT_NOTHING = 0
const PRINT_ACTIONS = 1
const PRINT_CLICKS = 2
const PRINT_TREE = 3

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
