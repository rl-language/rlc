# RUN: rlc %s -i %stdlib --interpret=emit -o %t.txt
# RUN: FileCheck %s --input-file %t.txt
# RUN: not rlc %s -i %stdlib --interpret=count

# the returned string is the output, after what the function prints
import string
import serialization.print

gen emit():
    """
    first line
      second line
    """

# a function returning an Int sets the exit code
fun count() -> Int:
    return 3

# CHECK: {{^}}first line{{$}}
# CHECK-NEXT: {{^}}  second line{{$}}
# CHECK-NOT: {{.}}
