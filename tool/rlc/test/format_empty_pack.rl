# RUN: rlc %s --format > %t.rl
# RUN: FileCheck %s --input-file %t.rl --match-full-lines
# RUN: rlc %t.rl --format | diff %t.rl -

# The file ends with its last line, without an empty one after it.
# RUN: tail -n 1 %t.rl | FileCheck %s --check-prefix=LAST --match-full-lines

cls<T...> Group:
    T items...

cls<T> Holder:
    T item

# CHECK: using Empty = Group<>
using Empty = Group<>

# CHECK: using Nested = Holder<Group<>>
using Nested = Holder<Group<>>

# LAST: # the end
# the end
