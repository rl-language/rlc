# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=show 2>/dev/null | FileCheck %s --check-prefix=FIRST
# RUN: printf 'click 4\nclick 4\nplayer 1\nquit\n' > %t.in
# RUN: not rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=play_ui < %t.in 2>/dev/null | FileCheck %s --check-prefix=PLAY
# RUN: rlc %S/harbor/harbor_ui.rl -i %stdlib -i %S/harbor --interpret=show 2>/dev/null | FileCheck %s --check-prefix=HARBOR
# RUN: rlc %S/harbor/harbor_ui.rl -i %stdlib -i %S/harbor --interpret=fuzz --fuzz-mode=ui 2>/dev/null | FileCheck %s --check-prefix=FUZZ
# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=fuzz --fuzz-mode=ui 2>/dev/null | sed '/^#/,$d' > %t.txt
# RUN: rlc %S/tic_tac_toe_ui.rl -i %stdlib -i %S/.. --interpret=play_ui 2>/dev/null < %t.txt | FileCheck %s --check-prefix=REPLAY
# RUN: python %S/show_check.py %stdlib
# UNSUPPORTED: interpret

# The interface of a game as text, see show.rl, play_ui.rl and fuzz_ui.rl in stdlib/entry.

# FIRST: board: Titled "board: " > Column (tic_tac_toe_ui.rl:18:19)
# FIRST: Computed<Board::current_player> > Label "player 1"
# FIRST: slots: Grid2D (tic_tac_toe_ui.rl:19:25)
# FIRST-NEXT: [0]: Grid<3>
# FIRST-NEXT: [0]: Switch > Square target 0: GameMark {x: 0, y: 0} (tic_tac_toe_ui.rl:20:35)
# FIRST-NEXT: [1]: Switch > Square target 1: GameMark {x: 1, y: 0}
# FIRST-NOT: not legal

# PLAY: Square "X" red target 4: GameMark {x: 1, y: 1} (not legal)
# PLAY: cannot do this now: click 4
# PLAY: Square "X" red target 4: GameMark {x: 1, y: 1} (not legal)

# HARBOR: Picture<"map.png", 520, 320>
# HARBOR: [0].captain: PictureOf "ship_0.png" 30x30 at 60,70
# HARBOR: When<is_sailing> no > Caption "rolling the die"
# HARBOR: chance plays one of these:
# HARBOR-NEXT: move 0: GameRoll {face: 1}

# FUZZ-NOT: # nothing
# FUZZ: # 100 steps, 0 problems

# what fuzz_ui prints before the end of the first game plays that game
# REPLAY-NOT: cannot do this now
# REPLAY: the game is over
