import battleship
import ui.scene

using Square = Cell<[Face{text: "?"}, Face{text: ".", color: blue}, Face{text: "X", color: red}]>
using Shots = Label<Text{prefix: "Shots used (of 5): "}>
using Hits = Label<Text{prefix: "Hits (need 2): "}>

map to_scene:
    Game -> Column<Field<"shots", Shots>, Field<"hits", Hits>, Field<"board">>
    Game.board -> Grid2D
    Game.board[Int][Int] -> Square

map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameFire, X, Y>
