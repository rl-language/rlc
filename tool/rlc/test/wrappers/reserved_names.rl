# RUN: split-file %s %t
# RUN: rlc %t/source.rl -o %t/lib%sharedext -i %stdlib --shared --pyrlc-lib=%pyrlc_lib
# RUN: rlc %t/source.rl -o %t/lib%libext -i %stdlib --compile
# RUN: rlc %t/source.rl -o %t/wrapper.py -i %stdlib --python
# RUN: python %t/to_run.py
# RUN: rlc %t/source.rl -o %t/header.h -i %stdlib --header
# RUN: clang++ -std=c++17 %t/to_run.cpp %t/lib%libext -o %t/cpp%exeext
# RUN: %t/cpp%exeext
# RUN: rlc %t/source.rl -o %t/new_header.h -i %stdlib --new-header
# RUN: clang %t/to_run.c %t/lib%libext -o %t/c%exeext
# RUN: %t/c%exeext

# A name of the program that is a keyword in the language of the wrapper gets
# an underscore at the end. Two parameters do not become the same.

#--- source.rl
cls lambda:
    Int from
    Int delete

    fun with(Int class, Int class_) -> Int:
        return self.from + class - class_

enum Kind:
    None
    int

# builtins and lib are names that the Python wrapper uses
fun global(Int new, Int new_, Int lib, Int builtins) -> Int {new > 0}:
    return new - new_ + lib + builtins

fun double() -> lambda | Kind:
    let made : lambda
    made.from = 3
    let out : lambda | Kind
    out = made
    return out

@classes
act play() -> Game:
    frm short = 0
    act nonlocal(Int try) {try != 0}
    short = try
    act operator(Int def)
    short = short + def

fun main() -> Int:
    return 0

#--- to_run.py
import wrapper

value = wrapper.lambda_()
value.from_ = 5
value.delete = 1
assert value.with_(3, 1) == 7
assert wrapper.Kind.None_().value == 0
assert wrapper.Kind.int().value == 1
assert wrapper.global_(4, 1, 10, 100) == 113
assert wrapper.can_global(4, 1, 10, 100) and not wrapper.can_global(0, 1, 10, 100)
assert wrapper.double()[wrapper.lambda_].from_ == 3
# the tables keep the names of the program
assert "global" in wrapper.wrappers and "nonlocal" in wrapper.actions
game = wrapper.play()
assert not game.can_nonlocal(0)
game.nonlocal_(4)
game.operator(2)
assert game.short == 6 and game.is_done()
action = wrapper.GameNonlocal()
action.try_ = 7
other = wrapper.play()
wrapper.apply(action, other)
assert other.short == 7

#--- to_run.cpp
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#define RLC_GET_TYPE_DEFS
#include "header.h"

int main() {
    lambda value;
    value.content.from = 5;
    value.content.delete_ = 1;
    int64_t a = 3, b = 1, c = 10, d = 100;
    if (value.with(a, b) != 7)
        return 1;
    if (global(a, b, c, d) != 112 || !can_global(a, b, c, d))
        return 2;
    Game game = play();
    game.nonlocal(a);
    game.operator_(b);
    return game.content.short_ == 4 ? 0 : 3;
}

#--- to_run.c
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define RLC_GET_FUNCTION_DECLS
#define RLC_GET_TYPE_DECLS
#include "new_header.h"

int main() {
    lambda value;
    rl_m_init__lambda(&value);
    value.content.from = 5;
    value.content.delete_ = 1;
    int64_t a = 3, b = 1, result;
    rl_m_with__lambda_int64_t_int64_t_r_int64_t(&result, &value, &a, &b);
    return result == 7 ? 0 : 1;
}
