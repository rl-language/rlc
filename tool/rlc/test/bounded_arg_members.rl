# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret

import bounded_arg
import enumeration

fun main() -> Int:
    let small : BInt<1, 4>
    let choices : Vector<BInt<1, 4>>
    small.enumerate(choices)
    if choices.size() != 3 or choices.back().value != 3:
        return 1
    let bytes : Vector<Byte>
    choices.back().append_to_vector(bytes)
    if bytes.size() != 1 or small.max_byte_size() != 1:
        return 2
    let index = 0
    if !small.parse_from_vector(bytes, index) or small.value != 3:
        return 3
    let text : String
    small.append_to_string(text)

    let wide : LinearlyDistributedInt<0, 256>
    index = 0
    if !wide.parse_string(text, index) or wide.value != 3:
        return 4
    if wide.max_byte_size() != 8 or enumerate(wide).size() != 256:
        return 5
    let encoded = as_byte_vector(wide)
    let decoded : LinearlyDistributedInt<0, 256>
    from_byte_vector(decoded, encoded)
    if encoded.size() != 8 or to_string(decoded) != "3"s:
        return 6
    return 0
