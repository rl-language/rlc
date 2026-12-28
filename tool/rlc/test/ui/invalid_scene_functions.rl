# RUN: split-file %s %t
# RUN: not rlc %t/returns.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=RETURNS
# RUN: not rlc %t/takes.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TAKES
# RUN: not rlc %t/three.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=THREE
# RUN: not rlc %t/position.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=POSITION
# RUN: not rlc %t/placed.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=PLACED
# RUN: not rlc %t/values.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=VALUES
# RUN: not rlc %t/owner.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=OWNER
# RUN: not rlc %t/field.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/radius.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=RADIUS
# RUN: not rlc %t/two_radii.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=TWO-RADII
# RUN: not rlc %t/corners.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=CORNERS
# RUN: not rlc %t/played.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=PLAYED
# RUN: not rlc %t/travels.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=TRAVELS
# RUN: not rlc %t/follows.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=FOLLOWS
# RUN: not rlc %t/tinted.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=TINTED
# RUN: not rlc %t/glides.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=GLIDES
# RUN: not rlc %t/no_time.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=NO-TIME
# RUN: not rlc %t/clear.rl %stdlib/ui/canvas_entry.rl -i %stdlib --interpret=emit_ui -o %t.mjs 2>&1 | FileCheck %s --check-prefix=CLEAR
# RUN: not rlc %t/centered.rl %stdlib/ui/pygame_entry.rl -i %stdlib --interpret=emit_ui -o %t.py 2>&1 | FileCheck %s --check-prefix=CENTERED
# UNSUPPORTED: interpret

# Functions that the kinds of a scene cannot use.

# RETURNS: returns.rl:3:13: error: points must return Bool
# TAKES: takes.rl:3:13: error: is_even must take only Game
# FIELD: field.rl:3:13: error: is_even must take only Game or Int[3]
# THREE: three.rl:3:13: error: When takes one kind and the one to show otherwise, received 3 kinds
# POSITION: position.rl:3:13: error: across must return Int and take Game, Int, Int
# PLACED: placed.rl:3:13: error: points must return Int and take Game, Int
# VALUES: values.rl:3:13: error: say with a rule of argument where amount of GameBid comes from, since its type has no list of values
# RADIUS: radius.rl:3:13: error: is_over must return Int, the radius of a Disc
# TWO-RADII: two_radii.rl:3:13: error: the radius of a Disc is what points returns, leave it out of the Circle
# CORNERS: corners.rl:3:13: error: slots_of must return the corners of a Polygon, of a class with Int fields x and y
# PLAYED: played.rl:3:13: error: points must take Game and GamePut
# TRAVELS: travels.rl:4:16: error: GameBid has no field amount of a class with Int fields x and y
# FOLLOWS: follows.rl:4:16: error: is_even must return a class with Int fields x and y and take GameBid, Int
# TINTED: tinted.rl:3:13: error: points must return Rgb or Palette, the color of a Tinted
# GLIDES: glides.rl:3:5: error: List is not a Movable, so it cannot be an argument of Glides
# NO-TIME: no_time.rl:3:19: error: Glides takes more than 0 milliseconds
# CLEAR: clear.rl:3:13: error: the transparency of an Rgb goes from 0 to 100
# CENTERED: centered.rl:3:5: error: Grid<2> is not a Lined, so it cannot be an argument of Centered
# OWNER: owner.rl:3:13: error: Game has no field named owner

#--- game.rl
import ui.scene
import action
import bounded_arg

@classes
act play() -> Game:
    frm slots : Int[3]
    act put(BInt<0, 3> slot, BInt<0, 2> side)
    act bid(Int amount)

fun slots_of(Game game) -> Int[3]:
    return game.slots

fun points(Game game) -> Int:
    return 1

fun is_over(Game game) -> Bool:
    return game.is_done()

fun is_even(Int value) -> Bool:
    return value % 2 == 0

fun across(Game game, Int slot) -> Int:
    return slot * 10

#--- returns.rl
import game
map to_scene:
    Game -> When<points, Label<Text{}>>

#--- takes.rl
import game
map to_scene:
    Game -> When<is_even, Label<Text{}>>

#--- field.rl
import game
map to_scene:
    Game -> Field<Game.slots, When<is_even, List<>>>

#--- three.rl
import game
map to_scene:
    Game -> When<is_over, Caption<"a">, Caption<"b">, Caption<"c">>

#--- position.rl
import game
map to_scene:
    Game -> ActionSpots<GamePut, across, across, Ring<Circle{radius: 5}>>

#--- placed.rl
import game
map to_scene:
    Game -> Field<Game.slots, Placed<points, points>>

#--- values.rl
import game
map to_scene:
    Game -> ActionSpots<GameBid, across, across, Ring<Circle{radius: 5}>>

#--- owner.rl
import game
map to_scene:
    Game -> OwnerOnly<Label<Text{}>>

#--- radius.rl
import game
map to_scene:
    Game -> Disc<is_over, Circle{color: red}, Unseen>

#--- tinted.rl
import game
map to_scene:
    Game -> Tinted<points, Ring<Circle{radius: 4, color: tint}>>

#--- glides.rl
import game
map to_scene:
    Game.slots -> Glides<100, List<>>

#--- no_time.rl
import game
map to_scene:
    Game.slots -> Glides<0, PlacedAt<slot_at>>

fun slot_at(Game game, Int slot) -> Spot:
    let spot : Spot
    return spot

cls Spot:
    Int x
    Int y

#--- two_radii.rl
import game
map to_scene:
    Game -> Disc<points, Circle{radius: 4, color: red}, Unseen>

#--- corners.rl
import game
map to_scene:
    Game -> Polygon<slots_of, Stroke{color: red}>

#--- played.rl
import game
map to_scene:
    Game -> Animation<GamePut, points>

#--- travels.rl
import bids
map to_scene:
    Game -> Animation<GameBid, bid_made>
    GameBid -> Lasts<100, Travels<GameBid.amount, GameBid.amount, Caption<"a">>>

#--- follows.rl
import bids
map to_scene:
    Game -> Animation<GameBid, bid_made>
    GameBid -> Lasts<100, Follows<is_even, Caption<"a">>>

#--- bids.rl
import game
fun bid_made(Game game, GameBid action) -> GameBid:
    return action

#--- clear.rl
import game
map to_scene:
    Game -> Filled<Rectangle{width: 10, height: 10, color: Rgb{r: 0, g: 0, b: 0, transparency: 101}}>

#--- centered.rl
import game
map to_scene:
    Game -> Centered<Grid<2>>
