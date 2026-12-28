# Boards that are not grids in ui.scene

Status: proposal, nothing here is implemented.

`ui.scene` places things in rows, columns and the squares of a grid. A game
played on a map, with places at irregular positions joined by lines, cannot
be shown with it. The example this design has in mind has 155 dots joined by
lines, pieces standing on the dots, a picture under them, and clicks on the
dots to move.

## Where the positions come from

The positions and the lines do not change during a game, so they should not
be fields of it: they would be copied with every state and would enter the
observations. The UI file declares a class that stands for the map, with a
function that lists its places and one that lists its lines:

```rl
# a position in pixels from the top left corner of the board
cls Point:
    Int x
    Int y

# a line between two places, by their positions in the list of places
cls Link:
    Int from
    Int to

trait<T> Places:
    fun places(T self, Vector<Point> out)

trait<T> Linked:
    fun links(T self, Vector<Link> out)
```

The generator runs in the interpreter, so it calls these functions once and
writes the numbers in the Python or JavaScript class. The program does not
need to export them, and nothing is computed while drawing. They can read
the tables the rules of the game use, so that the two agree.

Two shorter forms were tried and do not work in the language today. A
constant made by a function cannot be a template argument, as in
`Spots<155, DOTS>`, and a function given as a template argument cannot be
called. An array written as `[Point{...}, ...]` can be one, but 155 points
do not belong in a type. The class with overloads was tried in the
interpreter and works.

## The kinds

| Kind | Shows |
| --- | --- |
| `Board<width, height, kinds...>` | children over each other, the first at the bottom, in a board of that size; the only new layout |
| `Image<"map.png">` | a picture at its own size, from the top left corner |
| `Links<M, Stroke{color, width}>` | a line for each link of the map `M` |
| `Spots<M, kind>` | the element `i` of an array centred at the place `i` of `M` |
| `Pieces<Piece.field, M, kind>` | each element of a vector or an array, or the value itself, centred at the place of `M` its field holds |
| `Disc<radius, faces>` | a `Cell` that is round |

`Pieces` is to `Spots` what `Scatter` is to `Grid`: the place of an element
comes from a field of the game instead of its position in the array.
`Spots`, `Links` and `Pieces` take no space, as `Scatter` does, and `Board`
gives them their origin. As in `Grid`, the last kind can be left out, for
that of the type of the elements.

## The example

```rl
cls Streets:
    Bool unused

fun places(Streets self, Vector<Point> out):
    ...

fun links(Streets self, Vector<Link> out):
    ...

using Map = Board<1200, 800,
    Image<"map.png">,
    Links<Streets, Stroke{color: gray, width: 3}>,
    Field<Game.dots, Spots<Streets, Disc<10, [Face{}, Face{color: red}]>>>,
    Field<Game.pieces, Pieces<Piece.dot, Streets, Disc<14, [Face{color: blue}]>>>
>

map to_scene:
    Game -> Row<Map, LegalButtons<GameChoosePace>>

map simulation_events:
    for<I> Game.dots[I] -> OnClick<GameMove, I>
```

Clicks need nothing new. A dot is an element of an array of the game, so a
path captures its position, and the click is legal, outlined and dispatched
as that of any other element. The topmost legal widget still wins, so a piece
does not hide the move to its dot.

### When the game has no array of places

A game that only stores where the pieces are has nothing for `Spots` to walk.
`Spots` can then show the whole value once for each place, with the name of
an index that its handlers read:

```rl
Spots<Streets, WithEvents<Disc<10, [Face{}]>, OnClick<GameMove, Index<"dot">>>, "dot">
```

`Index<"dot">` exists in `ui.scene`, but the backends refuse it today in
favour of path captures, so this case needs work in `ui.bindings`. I would
leave it to a second step.

## What changes

* `scene.rl`: the classes above.
* `widget_classes.rl`, `inspect.rl`, `bindings.rl`: an overload of
  `widget_of`, `inspect_children` and `bind_indices` for each kind. `Spots`
  and `Pieces` share the code of `Scatter`.
* `python_classes.rl`, `javascript_classes.rl`: a template for each kind,
  which writes the lists of numbers.
* `pygame_ui/base.py`, `canvas/base.mjs`: `Board`, `Image`, `Links`, `Spots`,
  `Pieces` and `Disc`. The hit test compares rectangles, so a disc is clicked
  through a new method `contains(position)`, which a disc overrides with the
  distance from its centre. The outlines of legal clicks follow the disc too.
* Errors at generation time, at the rule that names the kind: an array shorter
  or longer than the places, a link to a place that does not exist, a point
  out of the board.

## Pictures

The generated class holds the path as written. pygame loads it relative to
the source file of the UI, and the browser relative to the page, both once.
In the browser a picture arrives after the first frame, so the page draws
again when it has loaded. A missing file is an error in pygame, and in the
browser an empty rectangle and a message in the console.

## Left out

* Zooming, panning and scaling to the window. `Board` has a fixed size.
* Curves, arrows and labels on lines.
* Positions computed from the state while playing, as for pieces that move
  freely. `Pieces` could later take two fields in pixels.

## Order of work

1. `Board`, `Spots`, `Links`, `Pieces` and `Disc`, which make the example
   playable, in both backends.
2. `Image`.
3. `Spots` without an array.
