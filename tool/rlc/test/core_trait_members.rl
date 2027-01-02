# RUN: rlc %s -i %stdlib -o %t
# RUN: %t%exeext
# RUN: rlc %s -i %stdlib --interpret

import collections.dictionary
import hidden
import rng
import observation

fun main() -> Int:
    let name = "key"s
    let quoted : String
    name.append_to_string(quoted)
    let parsed : String
    let index = 0
    if !parsed.parse_string(quoted, index) or parsed != name:
        return 1
    let text : String
    parsed.append_formatted(text)
    if text != name or name.compute_hash() != compute_hash_of(text):
        return 2
    let bytes = as_byte_vector(name)
    index = 0
    if !parsed.parse_from_vector(bytes, index) or parsed != name:
        return 3

    let scores : Dict<String, Int>
    scores.insert(name, 7)
    let copy : Dict<String, Int>
    index = 0
    if !copy.parse_string(to_string(scores), index) or !scores.custom_equal(copy):
        return 4
    if copy.compute_hash() != compute_hash_of(scores):
        return 5

    let secret : Hidden<Int>
    secret.value = 42
    bytes.clear()
    secret.append_to_vector(bytes)
    if bytes.size() != secret.max_byte_size():
        return 6
    let loaded : Hidden<Int>
    index = 0
    if !loaded.parse_from_vector(bytes, index) or to_string(loaded) != "42"s:
        return 7

    let generator : RNG
    let output : Vector<Float>
    index = 0
    generator.write_in_observation_tensor(0, output, index)
    if generator.size_as_observation_tensor() != 0 or index != 0 or !output.empty():
        return 8
    return 0
