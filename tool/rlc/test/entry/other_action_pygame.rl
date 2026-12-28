# rlc-pygame with a game whose action is not called play, played by a function of the
# game and by a program.
#
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %S/other_action.rl --stdlib %stdlib --rlc rlc --action duel --frames 30 --actions --player 0=rl:choose --player 1=random --delay 1 --fps 1000 --seed 1
# REQUIRES: has_pygame
# UNSUPPORTED: interpret
