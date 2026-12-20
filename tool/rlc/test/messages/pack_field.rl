# RUN: rlc %s -o %t -i %stdlib --expect-fail --print-ir-on-failure=false 2>&1 | FileCheck %s

cls<T...> Container:
    # CHECK: a type pack field must end with ...
    T fields
