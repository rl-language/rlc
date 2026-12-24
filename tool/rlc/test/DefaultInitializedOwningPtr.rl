# RUN: rlc %s -o - --ir -O2 | FileCheck %s

# CHECK-LABEL: define {{(dllexport )?}}void @rl_m_init__Asd(
# CHECK: store ptr null, ptr %0, align 8
cls Asd:
  OwningPtr<Int> a

fun main() -> Int:
  return 0

