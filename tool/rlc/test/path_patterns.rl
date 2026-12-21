# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --format > %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -

cls Stats:
    Int health
    Int ammo
    Int count

cls Player:
    Stats stats
    Stats[3][2] slots

cls<X, Y> Pair:
    X first
    Y second

map present:
    Int -> Int
    Stats.health -> Bool
    Path<Stats, "ammo"> -> Float
    Player.stats.health -> Byte
    for<X, Y> Player.slots[Y][X] -> Pair<X, Y>

fun main() -> Int:
    let h : present(Player.stats.health)
    let a : present(Player.stats.ammo)
    let c : present(Player.stats.count)
    let s : present(Stats.health)
    let pair : present(Path<Player, "slots", Bool, Int>)
    if h is Byte:
        if a is Float:
            if c is Int:
                if s is Bool:
                    if pair is Pair<Int, Bool>:
                        return 0
    return 1
