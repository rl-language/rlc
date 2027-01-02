# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret

import observation
import bounded_arg

# The type alone cannot tell whether a custom hook will write a message.
cls Choice:
    Bool disabled

    fun enumeration_error(String out, Vector<String> context):
        if self.disabled:
            write_tensor_warning_context(out, context)
            out.append(" is disabled")

    fun tensorable_warning(String out, Vector<String> context):
        if self.disabled:
            write_tensor_warning_context(out, context)
            out.append(" is hidden")

cls State:
    BInt<0, 3> other
    Choice choice

fun main() -> Int:
    let state : State
    if !can_enumerate(state) or to_observation_tensor_warnings(state).size() != 0:
        return 1
    state.choice.disabled = true
    if can_enumerate(state) or get_enumeration_errors(state) != "choice is disabled"s:
        return 2
    if to_observation_tensor_warnings(state) != "obj.choice is hidden"s:
        return 3
    return 0
