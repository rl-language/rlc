# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/table_test.py %pyscript %s %stdlib
# RUN: python %S/../classes_drive.py %pyscript %s %stdlib %S --random 8 --coverage 20 | FileCheck %s
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 40 --fps 1000 --seed 4 --delay 1 --player 0=random --player 1=rl:choose
# RUN: not env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 1 --player 1=rl:counted 2>&1 | FileCheck %s --check-prefix=ERROR
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# Two players at a round table, each seen from their own side, with cards
# that continue on more lines, a font of the game, and a player written in
# Rulebook. table_canvas.rl runs it in a browser.

# CODE-DAG: return pixel(state, "seat_at", i, state.viewer)
# CODE-DAG: return pixel(state, "token_at", self.choices[0], state.viewer)
# CODE-DAG: style = dict(font_size=30, font_face="font.ttf", bold=True)
# CODE-DAG: asks_viewer = True
# CODE-DAG: class GameWrap(Wrap):

# CHECK-NOT: FAIL
# CHECK: coverage

# ERROR: rlc-pygame: rl:counted needs a function counted(Game game, Int player, Int random) -> AnyGameAction in the game

import action
import collections.vector
import machine_learning
import ui.scene

using Take = BInt<1, 4>

@classes
act play() -> Game:
    frm tokens = 12
    frm current = 0
    frm seats : BInt<0, 2>[2]
    frm taken : Vector<Take>
    seats[1] = 1
    while tokens > 0:
        actions:
            act take(Take count) { count.value <= tokens }
                tokens = tokens - count.value
                taken.append(count)
            act skip()
                tokens = tokens - 1
        current = 1 - current

fun get_current_player(Game game) -> Int:
    if game.is_done():
        return -4
    return game.current

fun get_num_players() -> Int:
    return 2

fun score(Game game, Int player) -> Float:
    return 0.0

# ---- a player

# Leaves a multiple of four, or takes a random count.
fun choose(Game game, Int player, Int random) -> AnyGameAction:
    let take : GameTake
    let left = game.tokens % 4
    if left == 0:
        left = 1 + random % 3
    take.count = left
    let chosen : AnyGameAction
    chosen = take
    # the game is a copy, so trying a move in it does not play it
    apply(chosen, game)
    return chosen

fun counted(Game game) -> Int:
    return game.tokens

# ---- what is shown

cls Pixel:
    Int x
    BInt<0, 1000> y

# the player who looks sits at the bottom
fun seat_at(Game game, Int seat, Int viewer) -> Pixel:
    let pixel : Pixel
    pixel.x = 100
    pixel.y = 30
    if seat == viewer or (viewer < 0 and seat == 0):
        pixel.y = 170
    return pixel

fun token_at(Game game, Int count, Int viewer) -> Pixel:
    let pixel : Pixel
    pixel.x = 10 + 45 * count
    pixel.y = 100
    if viewer == 1:
        pixel.x = 190 - 45 * count
    return pixel

fun is_you(BInt<0, 2> seat, Int viewer) -> Bool:
    return seat.value == viewer

fun turn(Game game, Int viewer) -> String:
    if viewer == -2:
        return "everyone looks"s
    if game.current == viewer:
        return "your turn"s
    return "wait"s

using Table = Layers<
    Ring<Circle{radius: 100, width: 3, color: gray}>,
    Field<"seats", PlacedAt<seat_at, When<is_you, Caption<"you">, Caption<"other">>>>,
    ActionSpotsAt<GameTake, token_at, Ring<Circle{radius: 14, width: 3}>>
>

map to_scene:
    Game -> Row<Table, Column<
        Style<Sizes{font: 30, face: "font.ttf", weight: bold}, Computed<turn, Label<Text{}>>>,
        Wrap<100, Caption<"taken">, Field<"taken", List<Label<Text{}>>>>,
        Wrap<150, LegalButtons<GameTake, GameSkip>>
    >>
