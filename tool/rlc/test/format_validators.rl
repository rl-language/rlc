# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: FileCheck %s --input-file %t.rl --match-full-lines --strict-whitespace
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

cls Reach:
    Int max

fun is_valid(Reach r, Game frame, Int y) -> Bool:
    return y < r.max

fun reach(Int max) -> Reach:
    let r : Reach
    r.max = max
    return r

act play() -> Game:
    act go(Int y) {y  > 1,reach( 3 )}
#CHECK:  act go(Int y) { y > 1, reach(3) }
