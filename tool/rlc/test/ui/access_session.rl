# RUN: split-file %s %t.dir
# RUN: rlc %S/tic_tac_toe_ui.rl %stdlib/ui/access_entry.rl -i %stdlib -i %S/.. --interact=interact_ui < %t.dir/marks | FileCheck %s
# RUN: rlc %S/computed_collection.rl %stdlib/ui/access_entry.rl -i %stdlib --interact=interact_ui < %t.dir/take | FileCheck %s --check-prefix=TAKE
# RUN: rlc %S/private_turns.rl %stdlib/ui/access_entry.rl -i %stdlib --interact=interact_ui < %t.dir/take | FileCheck %s --check-prefix=CARDS
# RUN: rlc %S/../examples/space_hulk/ui.rl %stdlib/ui/access_entry.rl -i %stdlib -i %S/../examples/space_hulk --interact=interact_ui < %t.dir/orders -o %t.out
# RUN: FileCheck %s --check-prefix=MAP --input-file %t.out
# UNSUPPORTED: interpret

# CHECK: Grid 3x3
# CHECK: (1,0) [1] click GameMark {x: 1, y: 0}
# CHECK: Invalid or unavailable action
# CHECK: board: player 2
# CHECK: 0 | .X.
# CHECK-NOT: (1,0)
# CHECK: (2,0) [1] click GameMark {x: 2, y: 0}
# CHECK: board: player 1
# CHECK: 0 | .XO
# TAKE: item 0 2 [0] click GameTakeOne
# TAKE: item 0 1 [0] click GameTakeOne
# TAKE: item 0 0]
# TAKE-NOT: click
# CARDS: (0,0) Face down (1,0) Face down
# CARDS-NEXT: [0] button GamePassTurn
# CARDS-NOT: Your card
# MAP: Grid 29x28
# MAP: (27,8) [0] click GamePlaceBlip {index: 1}
# MAP: (27,15) [1] click GamePlaceBlip {index: 0}
# MAP: Unit 5 G (27,15)
# MAP: Unit 6 G (27,8)
# MAP-NOT: GameBeginMove
# MAP: Unit 0 M (3,13) [0] click select unit 0 (selected)
# MAP: [7] button GameBeginMove {unit_id: 0}
# MAP-NOT: GameBeginMove
# MAP: [7] button GameEndMove

#--- marks
click 9
click 1
click 1
#--- take
click 0
click 0
#--- orders
click 1
click 0
click 0
click 7
