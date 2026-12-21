# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext | FileCheck %s

import string
import serialization.print

# The steps of a path, as path_steps gives them: PathField<"name"> for a
# field, and an index step as written.
cls<StringLiteral Name> PathField:
    Bool unused

cls<Steps...> PathSteps:
    Steps steps...

fun steps_type(type P) -> type:
    return PathSteps<path_steps(P)...>

fun<StringLiteral Name> field_name(PathField<Name> field) -> StringLiteral:
    return Name

trait<T> NamedStep:
    fun field_name(T step) -> StringLiteral

cls Stats:
    Int health

cls Player:
    Stats[3][2] slots

fun<P> describe(P path) -> String:
    let out = s(type_name(type path_root(P)))
    let steps : steps_type(P)
    for name, step of steps:
        if step is NamedStep:
            out.append("."s + s(field_name(step)))
        else:
            out.append("[]")
    return out

# field_paths expanded into a class, which compiled code instantiates
cls<Paths...> FieldsOf:
    Paths paths...

fun fields_type(type P) -> type:
    return FieldsOf<field_paths(P)...>

fun main() -> Int:
    let health : Path<Player, "slots", Int, Int, "health">
    let row : Player.slots[Int]
    let root : Path<Stats>
    # CHECK: Player.slots[][].health
    print(describe(health))
    # CHECK-NEXT: Player.slots[]
    print(describe(row))
    # CHECK-NEXT: Stats
    print(describe(root))
    let fields : fields_type(Path<Player, "slots", Int, Int>)
    # CHECK-NEXT: Player.slots[][].health
    for name, field of fields:
        print(describe(field))
    return 0
