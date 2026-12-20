# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %s --stdlib %stdlib --rlc rlc --frames 12 --move-every 1 --fps 1000 --seed 1
# REQUIRES: has_pygame
# UNSUPPORTED: interpret

# shows a game in a window without a display, playing and restarting it
import ui.pygame
import action

cls Board:
    BInt<0, 3>[4] slots

@classes
act play() -> Game:
    frm board : Board
    frm score = 0
    frm name = "game"s
    act mark(Int x) {x >= 0, x < 4}
    board.slots[x] = 1
    score = score + 1
    act mark_again(Int x) {x >= 0, x < 4}
    board.slots[x] = 2
