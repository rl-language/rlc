# RUN: rlc %stdlib/ui/bindings.rl -i %stdlib --format > %t.rl
# RUN: FileCheck %s --input-file %t.rl
# RUN: rlc %t.rl -i %stdlib --format | diff %t.rl -
# CHECK: function_result(F) is Void
