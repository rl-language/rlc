# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: FileCheck %s --input-file %t.rl --match-full-lines --strict-whitespace
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

import bounded_arg

using Seat = BInt<0, 4>
using Coord = BInt<0, 3>

# The rules.
@classes
act play(ctx Seat player, frm Seat other, Coord start) -> Game:
    act first(Coord x, Coord y) { x.value != 0,
            y.value != 1,
            x.value != y.value
        } # why first
        player = 1

    actions: # some
        act one(frm Seat s) # why one
        player = 2
        # end of one

        # before two
        act two(Coord z)
        player = 3
    # after actions
    player = 1

# Aliases stay as they are written, also under ctx and frm.
#      CHECK:# The rules.
# CHECK-NEXT:@classes
# CHECK-NEXT:act play(ctx Seat player, frm Seat other, Coord start) -> Game:

# A comment at the end of the line of an action stays there, and requirements
# written on many lines do not add an empty line after them.
# CHECK-NEXT:  act first(Coord x, Coord y) { x.value != 0, y.value != 1, x.value != y.value } # why first
# CHECK-NEXT:    player = 1
# CHECK-EMPTY:

# Comments between the actions stay with them.
# CHECK-NEXT:  actions: # some
# CHECK-NEXT:    act one(frm Seat s) # why one
# CHECK-NEXT:    player = 2
# CHECK-NEXT:    # end of one
# CHECK-EMPTY:
# CHECK-NEXT:    # before two
# CHECK-NEXT:    act two(Coord z)
# CHECK-NEXT:    player = 3
# CHECK-NEXT:  # after actions
# CHECK-NEXT:  player = 1
