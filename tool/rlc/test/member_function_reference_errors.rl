# RUN: split-file %s %t
# RUN: not rlc %t/missing.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=MISSING
# RUN: not rlc %t/overload.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=OVERLOAD
# RUN: not rlc %t/template.rl -i %stdlib --type-checked -o %t/out 2>&1 | FileCheck %s --check-prefix=TEMPLATE
# RUN: not rlc %t/receiver.rl -i %stdlib -o %t/out 2>&1 | FileCheck %s --check-prefix=RECEIVER

#--- missing.rl
cls<Function F> Ask:
    Bool unused
cls Board:
    Int value
fun read(Board b) -> Int:
    return b.value
using Get = Ask<Board::read>
# MISSING: unknown member function Board::read

#--- overload.rl
cls<Function F> Ask:
    Bool unused
cls Board:
    Int value
    fun read() -> Int:
        return self.value
    fun read(Int i) -> Int:
        return i
using Get = Ask<Board::read>
# OVERLOAD: overloaded function Board::read cannot be a template argument

#--- template.rl
cls<Function F> Ask:
    Bool unused
cls Board:
    Int value
    fun<T> read(T item) -> Int:
        return self.value
using Get = Ask<Board::read>
# TEMPLATE: template function Board::read cannot be a template argument

#--- receiver.rl
cls<Function F> Ask:
    Bool unused
cls Board:
    Int value
    fun read() -> Int:
        return self.value
fun<Function F> run(Ask<F> ask):
    F(3)
fun main() -> Int:
    let a : Ask<Board::read>
    run(a)
    return 0
# RECEIVER: The template argument Board::read has type (Board) -> Int, it cannot be called with (Int)
