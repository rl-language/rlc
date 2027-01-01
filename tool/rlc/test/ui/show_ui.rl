# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=show 2>/dev/null | FileCheck %s --check-prefix=FIRST
# RUN: printf 'click 4\nclick 4\nplayer 1\nquit\n' > %t.in
# RUN: not rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=play_ui < %t.in 2>/dev/null | FileCheck %s --check-prefix=PLAY
# RUN: rlc %S/harbor/harbor_ui.rl -i %stdlib -i %S/harbor --interpret=show 2>/dev/null | FileCheck %s --check-prefix=HARBOR
# RUN: rlc %S/harbor/harbor_ui.rl -i %stdlib -i %S/harbor --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui -o %t.harbor%exeext
# RUN: %t.harbor%exeext -runs=20 -seed=1 -artifact_prefix=%t. 2>/dev/null | count 0
# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --fuzzer --fuzzer-lib=%fuzzer_lib --fuzz-mode=ui --fuzz-print=clicks -o %t.fuzz%exeext
# RUN: printf abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyz > %t.bytes
# RUN: %t.fuzz%exeext %t.bytes 2>/dev/null > %t.txt
# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=play_ui 2>/dev/null < %t.txt | FileCheck %s --check-prefix=REPLAY
# RUN: python %S/show_check.py %stdlib
# RUN: rlc %S/../examples/space_hulk/ui.rl -i %stdlib -i %S/../examples/space_hulk --interpret=show 2>/dev/null | FileCheck %s --check-prefix=LINES
# UNSUPPORTED: interpret

# The interface of a game as text, see show.rl, play_ui.rl and fuzz_ui.rl in stdlib/entry.

# FIRST: Game: Fields 8,8 288x254
# FIRST-NEXT: board: Titled "board: " 8,8 288x229 > Column 92,8 204x229 (tic_tac_toe_ui.rl:[[#RULE:]]:19)
# FIRST-NEXT: Computed<Board::current_player> > Label "player 1" 92,8
# FIRST-NEXT: slots: Grid2D 92,33 204x204 (tic_tac_toe_ui.rl:[[#RULE+1]]:25)
# FIRST-NEXT: [0]: Grid<3> 92,33 204x64
# FIRST-NEXT: [0]: Switch > Square 92,33 64x64 target 0: GameMark {x: 0, y: 0} {{.*}}(tic_tac_toe_ui.rl:[[#RULE+2]]:35)
# FIRST-NEXT: [1]: Switch > Square 162,33 64x64 target 1: GameMark {x: 1, y: 0}
# FIRST-NOT: not legal

# PLAY: Square "X" red 162,103 64x64 target 4: GameMark {x: 1, y: 1} (not legal)
# PLAY: cannot do this now: click 4
# PLAY: Square "X" red 162,103 64x64 target 4: GameMark {x: 1, y: 1} (not legal)

# HARBOR: Picture<"map.png", 520, 320>
# HARBOR: [0].captain: {{.*}}PictureOf "ship_0.png"
# HARBOR: When<is_sailing> no > Caption "rolling the die"
# HARBOR: chance plays one of these:
# HARBOR-NEXT: move 0: GameRoll {face: 1}

# the elements of a list inside of a Wrap are side by side
# LINES: Wrap<500> > List [[LEFT:[0-9]+]],[[TOP:[0-9]+]] 114x22
# LINES-NEXT: [0].kind: {{.*}} [[LEFT]],[[TOP]] 22x22
# LINES-NEXT: [1].kind: {{.*}} {{[0-9]+}},[[TOP]] 22x22

# what fuzz_ui prints plays the same game
# REPLAY-NOT: cannot do this now
# REPLAY: the game is over
