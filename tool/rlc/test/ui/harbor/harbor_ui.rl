# RUN: rlc %s %stdlib/ui/pygame_entry.rl -i %stdlib -i %S --interpret=emit_ui -o %t.py
# RUN: FileCheck %s --check-prefix=CODE --input-file %t.py
# RUN: python %S/harbor_test.py %pyscript %s %stdlib %S
# RUN: python %S/../classes_drive.py %pyscript %s %stdlib %S --chance --random 60 --coverage 60 | FileCheck %s
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s -i %S --stdlib %stdlib --rlc rlc --frames 40 --fps 1000 --seed 4 --delay 1 --player 0=random --player 1=%S/harbor_test.py:last --assets %S
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# The interface of harbor.rl: a picture as the board, places, ships and
# guards at the pixels that functions give, and targets for the legal
# actions only. harbor_canvas.rl runs it in a browser.

# CODE: class SailSpot(Spot):
# CODE-NEXT: content = (GameSailRing, "")
# CODE: return call(state, "place_x", self.choices[0]), call(state, "place_y", self.choices[0])
# CODE: class SailActionSpots(Spots):
# CODE-NEXT: makes = "GameSail"
# CODE-NEXT: values = [range(0, 10)]
# CODE: class BoardShipsGoalOwnerOnly(OwnerOnly):

# CHECK-NOT: FAIL
# CHECK: coverage

import harbor
import ui.scene

# ---- where things are on the map

fun place_x(Game game, Int place) -> Int:
    return PLACE_X[place]

fun place_y(Game game, Int place) -> Int:
    return PLACE_Y[place]

fun ship_x(Game game, Int ship) -> Int:
    return PLACE_X[game.board.ships[ship].place.value]

fun ship_y(Game game, Int ship) -> Int:
    return PLACE_Y[game.board.ships[ship].place.value]

fun guard_x(Game game, Int guard) -> Int { game.board.guards[guard].posted }:
    return PLACE_X[game.board.guards[guard].place.value]

fun guard_y(Game game, Int guard) -> Int { game.board.guards[guard].posted }:
    return PLACE_Y[game.board.guards[guard].place.value]

# the guards are posted under the place
fun post_x(Game game, Int guard, Int place) -> Int:
    return PLACE_X[place]

fun post_y(Game game, Int guard, Int place) -> Int:
    return PLACE_Y[place] + 28

# ---- what is shown

fun is_sailing(Harbor board) -> Bool:
    return board.phase == Phase::sailing

fun is_over(Game game) -> Bool:
    return game.is_done()

fun guards_left(Harbor board) -> Int:
    return int(!board.guards[0].posted) + int(!board.guards[1].posted)

using Map = Layers<
    Picture<"map.png", 520, 320>,
    Field<Harbor.guards, Placed<guard_x, guard_y>>,
    Field<Harbor.ships, Placed<ship_x, ship_y>>,
    ActionSpots<GameSail, place_x, place_y, Ring<Circle{radius: 16, width: 4, color: orange}>>,
    ActionSpots<GamePost, post_x, post_y, Field<GamePost.guard, PictureOf<"guard_{}.png", 18, 18>>>
>

map button_content:
    GameWait -> Caption<"Stay in the harbor">

map to_scene:
    Game -> Field<Game.board>
    Harbor -> Row<Map, Column<
        Titled<"captain ", Field<Harbor.current>>,
        When<is_sailing, Titled<"the die shows ", Field<Harbor.die>>, Caption<"rolling the die">>,
        Titled<"guards left ", Computed<guards_left, Label<Text{}>>>,
        Field<Harbor.ships, List<NamedFields<Ship.goal>>>,
        Field<Harbor.wind>,
        When<is_over, Titled<"won by captain ", Field<Harbor.winner>>>,
        LegalButtons<GameWait>
    >>
    Harbor.ships[Int] -> Field<Ship.captain, PictureOf<"ship_{}.png", 30, 30>>
    Guard -> Ring<Circle{radius: 12, color: red}>
