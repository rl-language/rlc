# RUN: split-file %s %t
# RUN: not rlc %t/field.rl -i %stdlib --type-checked -o %t.out 2>&1 | FileCheck %s --check-prefix=FIELD
# RUN: not rlc %t/method.rl -i %stdlib --type-checked -o %t.out 2>&1 | FileCheck %s --check-prefix=METHOD
# RUN: not rlc %t/function.rl -i %stdlib --type-checked -o %t.out 2>&1 | FileCheck %s --check-prefix=FUNCTION

#--- field.rl
import ui.scene
using Wrong = Field<"health">
# FIELD: error: the parameter Q of Field expects a type

#--- method.rl
import ui.scene
using Wrong = Label<Text{method: "health"}>
# METHOD: error: {{.*}}method

#--- function.rl
import ui.scene
using Wrong = Computed<"health", Label<Text{}>>
# FUNCTION: error: expected a function name
