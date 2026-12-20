# RUN: rlc %s -o %t -i %stdlib --sanitize
# RUN: %t%exeext | FileCheck %s
# RUN: rlc --interpret %s -i %stdlib | FileCheck %s

# assigning a member to an alternative destroys the member it replaces and
# initializes the new one in place, without temporaries that leak
import string
import serialization.print

cls Label:
    String text

cls Button:
    String text

# a member with its own init, which runs when it becomes active
cls Counted:
    Int value
    String note

    # fields start uninitialized in a custom init
    fun init():
        self.value = 7
        self.note.init()
        self.note.append("fresh")

using Leaf = Label | Button | Counted | Int

fun describe(Leaf leaf) -> String:
    if leaf is Label:
        return "label "s.add(leaf.text)
    if leaf is Button:
        return "button "s.add(leaf.text)
    if leaf is Counted:
        return "counted "s.add(to_string(leaf.value)).add(" "s).add(leaf.note)
    if leaf is Int:
        return "int "s.add(to_string(leaf))
    return ""s

fun main() -> Int:
    # starts as a default Label, whose String allocates its buffer
    let leaf : Leaf
    let button : Button
    button.text = "ok"s
    # switches to Button: the Label held before is destroyed
    leaf = button
    # CHECK: button ok
    print(describe(leaf))

    # assigning the member that is already active only copies it
    button.text = "again"s
    leaf = button
    # CHECK-NEXT: button again
    print(describe(leaf))

    # back and forth between members that own memory and one that does not
    let label : Label
    label.text = "hi"s
    let i = 0
    while i < 3:
        leaf = label
        leaf = 5
        leaf = button
        i = i + 1
    # CHECK-NEXT: button again
    print(describe(leaf))

    # the value assigned replaces what the init of the member wrote
    let counted : Counted
    counted.value = 3
    counted.note = "copied"s
    leaf = counted
    # CHECK-NEXT: counted 3 copied
    print(describe(leaf))
    return 0
