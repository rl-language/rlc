import battleship
import ui.scene

using Tile = Switch<
    Square<Style{text: "?"}>,
    Square<Style{text: ".", color: blue}>,
    Square<Style{text: "X", color: red}>
>
using Shots = Label<Text{prefix: "Shots used (of 5): "}>
using Hits = Label<Text{prefix: "Hits (need 2): "}>

map to_scene:
    Game -> Column<Field<Game.shots, Shots>, Field<Game.hits, Hits>, Field<Game.board>>
    Game.board -> Grid2D
    Game.board[Int][Int] -> Tile

map simulation_events:
    for<X, Y> Game.board[Y][X] -> OnClick<GameFire, X, Y>
