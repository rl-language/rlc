# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 1 --hotseat
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

import ui.scene
import action
import hidden

@classes
act play() -> Game:
    frm cards : HiddenInformation<Int>[2]
    cards[0].owner = 0
    cards[0].value = 7
    cards[1].owner = 1
    cards[1].value = 3
    frm player = 0
    while player < 2:
        act pass_turn()
        player = player + 1

fun get_current_player(Game g) -> Int:
    if g.is_done():
        return -4
    return g.player

using Card = OwnerOnly<Field<HiddenInformation<Int>.value, Label<Text{prefix: "Your card: "}>>, Caption<"Face down">>
map to_scene:
    Game -> Column<Field<Game.cards, Grid<2, Card>>, ActionButtons<GamePassTurn>>
