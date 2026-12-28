# rlc-pygame shows a wrapper and an interface that were built before, without
# the compiler.
# RUN: rm -rf %t && mkdir %t
# RUN: rlc %s --entry=learn -i %stdlib --shared -o %t/lib%sharedext
# RUN: rlc %s --entry=learn -i %stdlib --python -o %t/wrapper.py
# RUN: rlc %s -i %stdlib --interpret=pygame -o %t/ui.py
# RUN: env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %t/wrapper.py --ui %t/ui.py --rlc no-such-compiler --frames 12 --move-every 1 --fps 1000 --seed 1
# RUN: not env SDL_VIDEODRIVER=dummy python %pyscript/play_ui.py %t/wrapper.py --frames 1 2>&1 | FileCheck %s
# CHECK: give the one of the same game with --ui
# REQUIRES: has_pygame
# UNSUPPORTED: interpret
import ui.scene
import action

@classes
act play() -> Game:
    frm score = 0
    act mark(Int x) {x >= 0, x < 4}
    score = score + x
