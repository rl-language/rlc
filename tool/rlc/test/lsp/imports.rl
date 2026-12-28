# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/main.rl -i %stdlib | FileCheck %t/main.rl
# RUN: rlc-lsp --annotated %t/uses_broken.rl -i %stdlib | FileCheck %t/uses_broken.rl
# RUN: rlc-lsp --annotated %t/absent.rl -i %stdlib | FileCheck %t/absent.rl
# RUN: not rlc %t/absent.rl -i %stdlib -o %t/out 2>&1 | FileCheck %t/absent.rl --check-prefix=RLC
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

#--- absent.rl
import shapes
import does_not_exist

# CHECK: 2:8 `import does_not_exist` error: cannot find file does_not_exist.rl
# RLC: absent.rl:2:8: error: cannot find file does_not_exist.rl
fun main() -> Int:
    return 0

#--- broken.rl




cls Broken:
    Nope x

#--- middle.rl
import broken

#--- uses_broken.rl
import shapes
import middle

# An error in another file is shown at the import that leads to it, and not at
# the same line of this file.
# CHECK: diagnostics
# CHECK-NEXT: 2:8 `import middle` error: {{.*}}broken.rl:5:1: No known type named Nope
fun main() -> Int:
    return 0
