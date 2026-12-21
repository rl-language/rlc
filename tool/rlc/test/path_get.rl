# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext

cls Stats:
    Int health
cls Bag:
    Stats item
    fun get(Int i) -> ref Stats:
        return self.item
cls World:
    Bag bag

map present:
    for<I> World.bag[I].health -> I

fun main() -> Int:
    let x : present(Path<World, "bag", Int, "health">)
    if x is Int:
        return 0
    return 1
