# RUN: rlc --expect-fail --print-ir-on-failure=false %s -o %t -i %stdlib 2>&1 | FileCheck %s

# CHECK: error: Could not find matching function hit(State,Int,Int)
# CHECK-NEXT: self.hit(0, hit)
# CHECK: remark: The name 'hit' resolves to a variable of type Int declared here.
# CHECK-NEXT: let hit = 1
# CHECK: remark: Member function 'hit' is declared here. Rename the variable to avoid hiding it.
# CHECK-NEXT: fun hit(Int index, Int amount):

cls State:
    fun hit(Int index, Int amount):
        return

    fun test():
        let hit = 1
        self.hit(0, hit)
