# Show a game on screen

RLC can draw your game and let people play it with the mouse. You write a few
rules that say what each part of the game looks like, and RLC does the rest. The
same rules work in a window and in a browser.

This page builds an interface one rule at a time. After that come
[short recipes](#recipes) for common needs.

## Start

Install pygame, then give your game to `rlc-pygame`:

```bash
python -m pip install pygame
rlc-pygame tic_tac_toe.rl
```

A window opens and plays random moves by itself. You have written no rules yet, so
it shows every value of the game as it is:

![Every value of the game, as text](imgs/ui/tic_start.png)

You will find this game in `tool/rlc/test/tic_tac_toe.rl`. These are the parts
that we are going to draw:

```rl
cls Board:
    BInt<0, 3>[3][3] slots    # 0 is empty, 1 is X, 2 is O
    Bool playerTurn

@classes
act play() -> Game:
    frm board : Board
    frm score = 10
    ...
        act mark(BInt<0, 3> x, BInt<0, 3> y)
```

Write `@classes` above the function of the game. The interface needs it.

## Your first interface

The rules go in a file of their own, next to the game. Call it
`tic_tac_toe_ui.rl` and start with two imports:

```rl
import tic_tac_toe
import ui.scene
```

From now on, run this file instead of the game:

```bash
rlc-pygame tic_tac_toe_ui.rl
```

### 1. Draw the grid

<!-- draw tic_grid -->
```rl
map to_scene:
    Game.board.slots -> Grid2D
```

![The numbers are now in three rows](imgs/ui/tic_grid.png)

`map to_scene` holds the rules about looks. On the left is a part of the game. On
the right is the **widget** that shows it. This rule says: show the slots of the
board as a grid.

### 2. Draw X and O

Each number in the board is 0, 1 or 2. A `Switch` holds one widget
for each number: the first is drawn when the number is 0, the second when it is 1, and
the third when it is 2. Here all three are a `Square`:

<!-- draw tic_marks -->
```rl
using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O", color: orange}>
>

map to_scene:
    Game.board.slots -> Grid2D
    Game.board.slots[Int][Int] -> Mark
```

![Red squares with X, orange ones with O](imgs/ui/tic_marks.png)

`slots[Int][Int]` means "each slot, whatever its position". `using` only gives a
short name to a long type.

### 3. Choose what to show

The window still says `playerTurn: true`. Let's say whose turn it is, and leave
out the score:

<!-- draw tic_turn -->
```rl
using Mark = Switch<
    Square<Style{}>,
    Square<Style{text: "X", color: red}>,
    Square<Style{text: "O", color: orange}>
>
using Turn = Computed<Board::current_player, Label<Text{prefix: "Player "}>>

map to_scene:
    Game -> Field<Game.board>
    Game.board -> Column<Turn, Field<Board.slots>>
    Game.board.slots -> Grid2D
    Game.board.slots[Int][Int] -> Mark
```

![Only the turn and the board are left](imgs/ui/tic_turn.png)

* `Field<Game.board>` shows one field and nothing else. To show all of them without
  their names, write `Unnamed`.
* `Column` puts widgets one under the other.
* `Field<Board.slots>` selects the field on this board and keeps the events attached to its squares.
* `Computed` calls `Board::current_player` on the board. `Label` displays the result.

### 4. Make it clickable

A second map, `simulation_events`, says what a click does:

<!-- draw tic_clicks with tic_turn -->
```rl
map simulation_events:
    for<X, Y> Game.board.slots[Y][X] -> OnClick<GameMark, X, Y>
```

![The squares that can be clicked have a green border](imgs/ui/tic_clicks.png)

Read it as: a click on the slot in row `Y` and column `X` makes the action `mark`
with `X` and `Y`. The action is called `GameMark` here, which is the name of the
game followed by that of the action.

You don't check whether the move is legal: the interface asks the game. Legal
clicks get a green border, and the others do nothing.

That is a complete interface, in about ten lines.

## How rules are chosen

* A part of the game without a rule gets a widget that fits its type. A number
  becomes a text, an array a grid, a class the list of its fields. A class with a
  single field shows just that field. A variable of several types, such as
  `Unit | Door`, shows what it holds now.
* The left side can be a **place**, as `Game.board.slots`, or a **type**, as
  `Board`. A rule for a type works wherever that type appears.
* If more than one rule fits, the most precise one wins. A place beats a type.

## Recipes

The recipes use a small battle: two players, each with two soldiers on a map.
You can download it as {download}`battle.rl <examples/interfaces/battle.rl>`.
In short, it is:

```rl
cls Soldier:
    BInt<0, 6> x
    BInt<0, 4> y
    BInt<0, 2> player
    Int health

@classes
act play() -> Game:
    frm map : Ground[6][4]                            # grass or water
    frm soldiers : Soldier[4]
    frm secrets : HiddenInformation<BInt<1, 7>>[2]    # one for each player
    frm player : BInt<0, 2>                           # who has the turn
    frm round = 1
    ...
            act move(BInt<0, 4> soldier, Direction direction)
            act shoot(BInt<0, 4> soldier, BInt<0, 4> target)
            act end_turn()
```

* [Put pieces on a board](#put-pieces-on-a-board)
* [Arrange things](#arrange-things)
* [Add buttons](#add-buttons)
* [Select a piece, then act with it](#select-a-piece-then-act-with-it)
* [Show something you compute](#show-something-you-compute)
* [Show something only at times](#show-something-only-at-times)
* [Hide what others must not see](#hide-what-others-must-not-see)
* [Use pictures](#use-pictures)
* [Show details under the mouse](#show-details-under-the-mouse)
* [Change colors and sizes](#change-colors-and-sizes)
* [Make panels and buttons look good](#make-panels-and-buttons-look-good)
* [Give each player a color](#give-each-player-a-color)
* [Move pieces smoothly](#move-pieces-smoothly)
* [Animate a move](#animate-a-move)

### Put pieces on a board

`Layers` draws things over each other. Here the map is at the bottom and the
soldiers are on top. `Scatter` puts each soldier on the square that its fields
`x` and `y` say:

<!-- code battle_board -->
```rl
using Tile = Switch<
    Square<Style{color: Rgb{r: 190, g: 215, b: 160}}>,
    Square<Style{color: Rgb{r: 130, g: 180, b: 220}}>
>
using Piece = Switch<Square<Style{text: "A", color: red}>, Square<Style{text: "B", color: yellow}>>
using Battlefield = Layers<Field<Game.map>, Field<Game.soldiers>>

map to_scene:
    Ground[6][4] -> Grid2D
    Ground -> Tile
    Game.soldiers -> Scatter<Soldier.x, Soldier.y>
    Soldier -> Field<Soldier.player, Piece>
```

<!-- draw battle_pieces with battle_board -->
```rl
map to_scene:
    Game -> Battlefield
```

![Four soldiers on a map with some water](imgs/ui/battle_pieces.png)

`Field<Soldier.player, Piece>` shows the field `player` with the widget `Piece`. The
recipes that follow use the same `Battlefield`.

### Arrange things

`Column` puts things one under the other, `Row` side by side. `Titled` writes a
text before something:

<!-- draw battle_arrange with battle_board -->
```rl
map to_scene:
    Game -> Row<
        Battlefield,
        Column<
            Titled<"Round ", Field<Game.round>>,
            Titled<"Player ", Field<Game.player>>
        >
    >
```

![The map, with the round and the player on its right](imgs/ui/battle_arrange.png)

### Add buttons

`ActionButtons` makes buttons from actions. It takes the text from the name of
the action:

<!-- draw battle_buttons with battle_board -->
```rl
map to_scene:
    Game -> Column<
        Battlefield,
        ActionButtons<GameMove>,
        ActionButtons<GameEndTurn>
    >

map argument:
    GameMove.soldier -> Constant<0>
```

![Buttons to move in four directions, and one to end the turn](imgs/ui/battle_buttons.png)

`move` has an argument with four values, `direction`, so it gets four buttons.
`map argument` says where the other argument comes from. Here it is always soldier 0:
the next recipe lets the player choose.

A button that is not legal now is pale. To leave it out instead, write
`LegalButtons`. To choose the text yourself, write
`Button<"I am done", OnClick<GameEndTurn>>`.

### Select a piece, then act with it

Some actions need two things, such as who shoots and at whom. Let the first click
select a soldier, and use the selection in what follows:

<!-- draw battle_select with battle_board -->
```rl
map to_scene:
    Game -> Column<Battlefield, ActionButtons<GameMove>, ActionButtons<GameEndTurn>>

map argument:
    GameMove.soldier -> Selected<"mine">

map simulation_events:
    for<I> Game.soldiers[I] -> Events<
        OnClick<Select<"mine">, I>,
        OnRightClick<GameShoot, Selected<"mine">, I>
    >
```

![The selected soldier has an orange border, its targets a purple one](imgs/ui/battle_select.png)

* `OnClick<Select<"mine">, I>` remembers the soldier that was clicked, under a
  name you choose. It gets an orange border.
* `Selected<"mine">` gives that soldier to an action, here to `move` and `shoot`.
* `OnRightClick` is for the right button. Its legal targets have a purple border.
* `Events` is for more than one click on the same thing.

### Show something you compute

Write a function that takes the game, and show its result with `Computed`:

<!-- draw battle_computed with battle_board -->
```rl
fun strength(Game game) -> Int:
    let total = 0
    let i = 0
    while i < 4:
        if game.soldiers[i].player.value == game.player.value:
            total = total + game.soldiers[i].health
        i = i + 1
    return total

map to_scene:
    Game -> Column<
        Battlefield,
        Titled<"Your strength is ", Computed<strength, Label<Text{}>>>
    >
```

![The map with "Your strength is 6" under it](imgs/ui/battle_computed.png)

The function must not change the game.

### Show something only at times

`When` asks a function that returns true or false. It shows the first widget for
true, and the second for false. Without a second one it shows nothing:

<!-- draw battle_when with battle_board -->
```rl
fun is_hurt(Soldier soldier) -> Bool:
    return soldier.health < 3

map to_scene:
    Game -> Battlefield
    Game.soldiers[Int] -> Layers<
        Field<Soldier.player, Piece>,
        When<is_hurt, Ring<Circle{radius: 8, color: black}>>
    >
```

![The soldier that was hit has a black dot in the corner](imgs/ui/battle_when.png)

### Hide what others must not see

A `HiddenInformation` has an owner, and only the owner sees it. This needs no
rule. `OwnerOnly` also shows something to everyone else:

<!-- draw battle_secret -->
```rl
map to_scene:
    Game -> Field<Game.secrets, List<
        OwnerOnly<Titled<"Your number is ", Field<HiddenInformation<BInt<1, 7>>.value>>, Caption<"This one is secret">>
    >>
```

| Player 0 sees | Player 1 sees |
| --- | --- |
| ![The first number, and a secret one](imgs/ui/battle_secret_0.png) | ![A secret number, and the second one](imgs/ui/battle_secret_1.png) |

Run `rlc-pygame battle_ui.rl --viewer 0` to see the game as player 0.

### Use pictures

`Picture` shows a file at the size you give, in pixels. To put pieces on it, write
a function that says where each one goes:

<!-- code battle_sea -->
```rl
cls Pixel:
    Int x
    Int y

fun soldier_at(Game game, Int soldier) -> Pixel:
    let pixel : Pixel
    pixel.x = 60 + game.soldiers[soldier].x.value * 80
    pixel.y = 40 + game.soldiers[soldier].y.value * 80
    return pixel

using Sea = Layers<
    Picture<"map.png", 520, 320>,
    Field<Game.soldiers, PlacedAt<soldier_at>>
>
```

<!-- draw battle_pictures with battle_sea -->
```rl
map to_scene:
    Game -> Sea
    Soldier -> Field<Soldier.player, PictureOf<"ship_{}.png", 40, 40>>
```

![Ships on a painted sea](imgs/ui/battle_pictures.png)

* `PictureOf` puts the value in place of `{}`. Player 0 gets `ship_0.png`.
* The files are next to the interface, or in the folder given with `--assets`.

### Show details under the mouse

`OnHover` selects what is under the mouse. `Tooltip` shows something beside it, here a
card with two fields:

<!-- draw battle_tooltip with battle_board -->
```rl
using Card = Boxed<
    Area{padding: 8, color: white, border: black},
    NamedFields<Soldier.player, Soldier.health>
>

fun soldier_card(Game game, Int soldier) -> Soldier:
    return game.soldiers[soldier]

map to_scene:
    Game -> Row<
        Battlefield,
        Tooltip<"looked", ComputedFor<soldier_card, Card, Selected<"looked">>>
    >

map simulation_events:
    for<I> Game.soldiers[I] -> OnHover<Select<"looked">, I>
```

![A box beside the mouse shows the player and the health](imgs/ui/battle_tooltip.png)

`ComputedFor` is a `Computed` whose function also takes arguments, here the
soldier under the mouse. Without `Tooltip` around it, the card stays in the
window.

Such a function can read secrets. When a card is one, take the viewer after the other
arguments, and show nothing to anyone else:

```rl
fun card_seen(Game game, Int card, Int viewer) -> Card { game.cards[card].owner == viewer or viewer == -2 }:
    return game.cards[card]
```

`WithTooltip` is shorter when the tooltip only needs the value under the mouse. It
takes what to show, and what to show beside the mouse. Here that is the ship again, four
times as large, and its health:

<!-- draw battle_beside with battle_sea -->
```rl
using Ship = Field<Soldier.player, PictureOf<"ship_{}.png", 40, 40>>

map to_scene:
    Game -> Sea
    Soldier -> WithTooltip<Ship, Boxed<Area{padding: 8, radius: 8, color: white},
        Column<Scaled<400, Ship>, Titled<"Health ", Field<Soldier.health>>>
    >>
```

![The ship under the mouse, larger, with its health](imgs/ui/battle_beside.png)

* `Scaled` makes any widget larger or smaller. It also works outside a tooltip.
* Nothing in the tooltip can be clicked.
* For a secret, put what is beside the mouse in an `OwnerOnly`. Then only its owner sees it.

### Zoom in on a map

`Viewport` is a window onto something that is too large or too detailed to see at once.
The player zooms smoothly with the wheel of the mouse or two fingers, and drags to move around:

<!-- draw battle_viewport with battle_sea -->
```rl
map to_scene:
    Game -> Row<Viewport<View{width: 520, height: 320, max_zoom: 500}, Sea>, Titled<"Round ", Field<Game.round>>>
    Soldier -> Field<Soldier.player, PictureOf<"ship_{}.png", 40, 40>>
```

![A part of the map, two and a half times as large](imgs/ui/battle_viewport.png)

* At first, all of it shows. Write `start_zoom: 100` to start at its usual size.
* Two clicks on something that cannot be clicked show again what was there at first.
* Clicks take what the player sees. Your events stay as they are.
* What the player looks at is no part of the game: it is no action, and others do not see it.
* Texts and shapes stay sharp. A picture does too, as long as its file has enough pixels.

### Open a panel over the board

A click goes to the topmost widget with a legal action, even if something is drawn
over it, so that a unit does not hide the square it stands on. Put a panel in an
`InputBlocking` to keep the mouse from what is behind it:

```rl
using Menu = Boxed<Area{width: 300, height: 200, color: white}, Field<Game.offers>>

map to_scene:
    Game -> Layers<Field<Game.board>, When<is_trading, InputBlocking<Menu>>>
```

* What is behind gets no clicks and no tooltips, and a `Viewport` there does not move.
* The buttons in the panel work as usual.
* It blocks only the rectangle of the panel, and only while the panel shows.

### Change colors and sizes

`map to_theme` sets the colors of the whole window. `WithSizes` changes the sizes of
one part:

<!-- draw battle_theme with battle_board -->
```rl
map to_theme:
    Game -> Theme<Colors{
        background: Rgb{r: 30, g: 34, b: 44},
        text: white,
        button: Rgb{r: 60, g: 70, b: 92}
    }>

map to_scene:
    Game -> Column<
        WithSizes<Sizes{square: 40, gap: 2}, Battlefield>,
        Titled<"Round ", Field<Game.round>>,
        Button<"End turn", OnClick<GameEndTurn>>
    >
```

![The same map, smaller and on a dark background](imgs/ui/battle_theme.png)

### Make panels and buttons look good

A `Boxed` can go from one color to another, let you see what is behind it, and
have a shadow. `WithButtons` does it for the buttons inside. `Centered` puts what
is in a row at the middle of its height:

<!-- draw battle_looks with battle_board -->
```rl
using Panel = Boxed<
    Area{
        width: 300, padding: 12, radius: 14, shadow: 10,
        color: Rgb{r: 40, g: 58, b: 92, transparency: 15},
        fade: Rgb{r: 14, g: 20, b: 36, transparency: 15}
    },
    WithSizes<Sizes{color: white}, Centered<Row<
        Titled<"Round ", Field<Game.round>>,
        WithButtons<
            Buttons{color: Rgb{r: 224, g: 150, b: 50}, fade: Rgb{r: 176, g: 84, b: 30}, radius: 12, shadow: 6, padding: 12},
            Button<"End turn", OnClick<GameEndTurn>>
        >
    >>>
>

map to_scene:
    Game -> Layers<Battlefield, Panel>
```

![A see-through panel over the map, with a round orange button](imgs/ui/battle_looks.png)

### Give each player a color

A color in a rule never changes. `Tinted` takes one from a function, and the
widgets inside have it where you write `tint`:

<!-- draw battle_tinted with battle_board -->
```rl
fun side_color(Soldier soldier) -> Rgb:
    if soldier.player.value == 0:
        return rgb(52, 112, 205)
    return rgb(190, 62, 70)

using Token = Tinted<side_color, Layers<
    Ring<Circle{radius: 30, color: tint}>,
    Ring<Circle{radius: 30, width: 4, color: white}>
>>

map to_scene:
    Game -> Layers<Field<Game.map>, Field<Game.soldiers, Scatter<Soldier.x, Soldier.y, Token>>>
```

![Two blue and two red soldiers](imgs/ui/battle_tinted.png)

The function can also return a name, as `Palette::red`. Then it returns a
`Palette`.

### Move pieces smoothly

With a `Glides` around them, pieces go to their new place instead of jumping
there. This takes 300 milliseconds:

<!-- draw battle_glides with battle_board -->
```rl
map to_scene:
    Game -> Layers<Field<Game.map>, Field<Game.soldiers, Glides<300, Scatter<Soldier.x, Soldier.y, Field<Soldier.player, Piece>>>>>
```

![A soldier between two squares](imgs/ui/battle_glides.png)

`Glides` also takes a `Placed`, a `PlacedAt`, a `Stacked` or an `EveryIndex`.
It knows a piece by its number in the list. If you remove a piece from the middle
of a `Vector`, the ones after it take its number and move to the wrong place, so
keep the pieces in an array.

### Animate a move

An `Animation` plays when an action is made. A function gets the game and the
action, and returns what to show:

<!-- draw battle_animation with battle_board -->
```rl
cls Pixel:
    Int x
    Int y

cls Shot:
    Pixel start
    Pixel end

fun center(Soldier soldier) -> Pixel:
    let pixel : Pixel
    pixel.x = soldier.x.value * 70 + 32
    pixel.y = soldier.y.value * 70 + 32
    return pixel

fun shot(Game game, GameShoot action) -> Shot:
    let shot : Shot
    shot.start = center(game.soldiers[action.soldier.value])
    shot.end = center(game.soldiers[action.target.value])
    return shot

map to_scene:
    Game -> Layers<Battlefield, Animation<GameShoot, shot>>
    Shot -> Lasts<400, Travels<Shot.start, Shot.end, Ring<Circle{radius: 10, color: black}>>>
```

![A black ball flies from one soldier to another](imgs/ui/battle_animation.png)

This moves a ball from `start` to `end` in 400 milliseconds. A square and the gap
after it take 70 pixels. The game doesn't wait for the animation.

## Play

These options of `rlc-pygame` are the most useful. `rlc-pygame --help` lists them
all.

| Option | What it does |
| --- | --- |
| `--player 1=random` | player 1 makes random moves |
| `--player 1=network.pt` | player 1 is a network trained with `rlc-learn` |
| `--viewer 0` | shows what player 0 sees |
| `--actions` | lists every legal action beside the game. The A key does the same |
| `--no-animations` | plays no animations |

## Check it without a window

`--interpret=show` prints the interface as text. It is quick, since nothing is
compiled and no window opens.

```bash
rlc tic_tac_toe_ui.rl --interpret=show
```

This is the interface of the first section, after a click in the middle:

```text
Game.board: Column    (tic_tac_toe_ui.rl:18:19)
  Computed<Board::current_player> > Label "player 2"
  slots: Grid2D    (tic_tac_toe_ui.rl:19:25)
    [0]: Grid<3>
      [0]: Switch > Square    target 0: GameMark {x: 0, y: 0}  (tic_tac_toe_ui.rl:20:35)
      ...
    [1]: Grid<3>
      [0]: Switch > Square    target 3: GameMark {x: 0, y: 1}  (tic_tac_toe_ui.rl:20:35)
      [1]: Switch > Square "X" red    target 4: GameMark {x: 1, y: 1} (not legal)  (tic_tac_toe_ui.rl:20:35)
```

* Each line is a widget, and what is inside of it is below. `>` puts both on one line.
* `slots` and `[1]` are the part of the game that it shows.
* `(tic_tac_toe_ui.rl:19:25)` is the rule that chose it.
* `8,34 64x64` is a square of 64 pixels, 8 pixels from the left of the window and 34 from
  the top. Letters have the same width in all fonts here, so a window can differ a
  little.
* `target 4` is something to click, with what the click does.
* `[0..2]` are widgets that look the same, on a single line.

### Play it from the keyboard

```bash
rlc tic_tac_toe_ui.rl --interpret=play_ui
```

It prints the screen after each command:

| Command | What it does |
| --- | --- |
| `click 4` | clicks target 4 |
| `move 2` | plays an action that is listed below the screen |
| `player 1` | shows what player 1 sees. `player -1` shows what everyone sees |
| `quit` | stops |

Below the screen are the legal actions that nothing on the screen plays:

```text
legal, but nothing to click:
  move 9: GamePass {}
```

This means that a button is missing. The rolls of the dice are listed too, since
chance makes them and not a player.

It says `there may be others` when an argument has too many values to list, such as an `Int`,
and its validator has [`from_random`](language_tour.md#actions-with-many-values). It then
lists some of the legal ones.

A click rule that can never work is an error, here and in the window: nothing can take a
click on a value that is shown only as text, or as a `Caption<"">`, which has no width.
Show it with a `Square`, a `Filled`, a `Picture` or a `Button`.

### Look for mistakes

```bash
rlc tic_tac_toe_ui.rl --fuzzer --fuzz-mode=ui --fuzz-print=clicks --emit-precondition-checks -o fuzz_game
./fuzz_game
```

This plays random games until it finds a mistake, and saves the game that led to it in a
file `crash-...`. It stops when:

* a player has a legal action, but there is nothing to click for it
* a player has nothing to click at all
* a function of the interface changes the game
* a function of the interface stops the program, as when it reads a vector out of bounds

There is nothing to click also when a button is outside of the window, or when another
one is on top of it.

When an action has no click on purpose, say so in the interface:

```rl
fun needs_no_click(AnyGameAction action) -> Bool:
    return action is GameSkipToEnd
```

The line that starts with `#` says what is wrong. Play that game again to see its
clicks:

```bash
./fuzz_game crash-FILENAME
```

The lines before the mistake are commands for `play_ui`. Give it those to see that
screen. `--fuzz-print` chooses what is printed:

| Value | What it prints |
| --- | --- |
| `nothing` | only the mistake. This is the default, and the fastest |
| `actions` | the actions of the game |
| `clicks` | the clicks, as above |
| `tree` | each screen as text, and the clicks |

[Automatic testing](language_tour.md#automatic-testing) explains the other ways to
fuzz a game.

## If something goes wrong

* **A rule seems to be ignored.** A more precise rule may win. This prints the
  widget that is chosen, while the file is compiled:

  ```rl
  fun show() -> Int:
      static_print(type to_scene(Game.board.slots))
      return 0
  ```

* **A click does nothing.** The move may not be legal. Open the list of legal
  actions with the A key and look for it.
* **`GameMark` is not found.** Write `@classes` above the function of the game.
* **Two rules with the same left side** are an error. Keep only one.

## Next

* [](interface-widgets.md): every widget, with a picture of each.
* [](interface-details.md): the browser, videos, players written by you, faster
  starts, and what the recipes leave out.
* [](interface_generation.md): how RLC turns the rules into a program.
