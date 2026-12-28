# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/main.rl -i %stdlib | FileCheck %t/main.rl
# RUN: rlc-lsp --annotated %t/missing.rl -i %stdlib | FileCheck %t/missing.rl

#--- shapes.rl
cls Shared:
    Int value

map kinds:
    Int -> Int

#--- main.rl
import shapes

# at the same position of Shared in shapes.rl
cls Mine:
    Int x

map kinds:
    Shared.value -> Bool
    # ^ definition
    # CHECK: diagnostics
    # CHECK-NEXT: definition
    # CHECK-NEXT: shapes.rl:1:1
    #      ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: shapes.rl:2:5
    # ^ rename newName=Other
    # CHECK-NEXT: rename
    # CHECK-NEXT: `Shared` -> `Other`
    # CHECK-NEXT: `Shared` -> `Other`
    # CHECK-NEXT: shapes.rl:1:5 -> `Other`

fun main() -> Int:
    # rules can be added to a map by other files
    let x : kinds(Shared.value)
    #       ^ definition
    # CHECK-NEXT: definition
    # CHECK-NEXT: shapes.rl:4:5
    # CHECK-NEXT: `map kinds:`
    return 0


#--- missing.rl
import shapes
import does_not_exist

# the other imports are loaded
map kinds:
    Shared.va
    #        ^ completion
    # CHECK: completion
    # CHECK-NEXT: value Int
    # CHECK-NOT: {{.}}
