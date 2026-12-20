# RUN: rlc %s -o %t -i %stdlib --sanitize
# RUN: %t%exeext
# UNSUPPORTED: interpret
# XFAIL: *

# assigning a member to an alternative destroys the member it replaces.
# Expected to fail until that is fixed: the replaced Label leaks.
import string

cls Label:
    String text

cls Button:
    String text

using Leaf = Label | Button

fun main() -> Int:
    # starts as a default Label, whose String allocates its buffer
    let leaf : Leaf
    let button : Button
    button.text = "ok"s
    # switches to Button: the Label held before must be destroyed
    leaf = button
    return 0
