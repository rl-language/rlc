# RUN: rlc %s -o %t%exeext -i %stdlib
# RUN: %t%exeext

# A variable or an argument does not hide the method of the same
# name in a call through a value.

cls Game:
    Int x

    fun roll(Int die) -> Int:
        return self.x + die

    fun wins() -> Bool:
        return self.x == 3

fun throw(Game g, Int roll) -> Int:
    return g.roll(roll)

cls<T> Box:
    T content

    fun size() -> Int:
        return 4

fun<T> generic(Box<T> box) -> Int:
    let size = 1
    return box.size() * size

fun main() -> Int:
    let g : Game
    g.x = 3
    let wins = g.wins()
    if !g.wins() or !wins:
        return 1
    if throw(g, 4) != 7:
        return 2
    let box : Box<Int>
    if generic(box) != 4:
        return 3
    return 0
