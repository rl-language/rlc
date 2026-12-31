# Copyright 2024 Massimo Fioravanti
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

# How values are written as bytes and read back. States are saved, and actions
# sent, this way.

import collections.vector
import enum_utils
import string

# A type that chooses how it is written as bytes. The others are written
# through their fields.
trait<T> ByteVectorSerializable:
    fun append_to_vector(T to_add, Vector<Byte> output)

# Appends the eight bytes of the number.
fun append_to_vector(Int to_add, Vector<Byte> output):
    let array = __builtin_to_array(to_add)  
    let counter = 0
    while counter < 8:
        output.append(array[counter])
        counter = counter + 1 

# Appends the eight bytes of the number.
fun append_to_vector(Float to_add, Vector<Byte> output):
    let array = __builtin_to_array(to_add)  
    let counter = 0
    while counter < 8:
        output.append(array[counter])
        counter = counter + 1 

# Appends one byte.
fun append_to_vector(Bool to_add, Vector<Byte> output):
    let array = __builtin_to_array(to_add)  
    output.append(array[0])

# Appends one byte.
fun append_to_vector(Byte to_add, Vector<Byte> output):
    output.append(to_add)

# Appends the position of one of `count` choices, in one byte if they are at
# most 256 and in eight otherwise.
fun _append_choice(Int position, Int count, Vector<Byte> output):
    if count <= 256:
        output.append(byte(position))
    else:
        append_to_vector(position, output)

# Appends the position of the member, in one byte if there are at most 256
# members and in eight otherwise.
fun<Enum T> append_to_vector(T to_add, Vector<Byte> output):
    _append_choice(to_add.as_int(), to_add.max() + 1, output)

# Appends the number of elements, as an Int, and then the elements.
fun<T> append_to_vector(Vector<T> to_add, Vector<Byte> output):
    append_to_vector(to_add.size(), output)
    let counter = 0
    while counter < to_add.size():
        _to_vector_impl(to_add.get(counter), output)
        counter = counter + 1 

# Appends the elements.
fun<T, Int X> append_to_vector(T[X] to_add, Vector<Byte> output):
    let counter = 0
    while counter < X:
        _to_vector_impl(to_add[counter], output)
        counter = counter + 1

fun<T> _to_vector_impl(T to_add, Vector<Byte> output):
    if to_add is ByteVectorSerializable:
        to_add.append_to_vector(output)
    else if to_add is Alternative:
        let count = 0
        for field of to_add:
            count = count + 1
        let counter = 0
        for field of to_add:
            using Type = type(field)
            if to_add is Type:
                _append_choice(counter, count, output)
                _to_vector_impl(to_add, output)
            counter = counter + 1
    else:
        for field of to_add:
            _to_vector_impl(field, output)

# Appends to `out` what `as_byte_vector` returns.
fun<T> append_to_byte_vector(T to_convert, Vector<Byte> out):
    _to_vector_impl(to_convert, out)

# Returns a value of any type as bytes, which `from_byte_vector` can read. An
# alternative is the position of its type, as for an enum, and then the value.
fun<T> as_byte_vector(T to_convert) -> Vector<Byte>:
    let vec : Vector<Byte>
    _to_vector_impl(to_convert, vec)
    return vec

# A type that chooses how it is read from bytes. One that implements
# `ByteVectorSerializable` must implement it too, to be read back.
#
# `parse_from_vector` reads from the byte at `index` on and moves `index`
# after what it read. It returns false if that is not possible.
trait<T> ByteVectorParsable:
    fun parse_from_vector(T result, Vector<Byte> input, Int index) -> Bool

# The remainder of `value` divided by `size`, which is never negative.
fun wrapped(Int value, Int size) -> Int:
    return ((value % size) + size) % size

# Reads eight bytes.
fun parse_from_vector(Int result, Vector<Byte> input, Int index) -> Bool:
    if index + 8 > input.size():
        return false
    let to_parse : Byte[8]
    let counter = 0
    while counter < 8:
        to_parse[counter] = input.get(index)
        index = index + 1   
        counter = counter + 1 
    result = __builtin_from_array<Int>(to_parse)    
    return true

# Reads eight bytes.
fun parse_from_vector(Float result, Vector<Byte> input, Int index) -> Bool:
    if input.size() < index + 8:
        return false
    let to_parse : Byte[8]
    let counter = 0
    while counter < 8:
        to_parse[counter] = input.get(index)
        index = index + 1   
        counter = counter + 1 
    result = __builtin_from_array<Float>(to_parse)  
    return true

# Reads one byte, which is false if it is zero and true otherwise.
fun parse_from_vector(Bool result, Vector<Byte> input, Int index) -> Bool:
    if input.size() <= index:
        return false
    result = input.get(index) != byte(0)
    index = index + 1
    return true

# Reads one byte.
fun parse_from_vector(Byte result, Vector<Byte> input, Int index) -> Bool:
    if input.size() <= index:
        return false
    result = input.get(index)
    index = index + 1
    return true

# Reads the elements, in place of those that the vector has.
fun<T> parse_from_vector(Vector<T> output, Vector<Byte> input, Int index) -> Bool:
    let size : Int
    if !parse_from_vector(size, input, index):
        return false
    # a game that was started already has elements
    output.clear()
    let counter = 0
    while counter < size:
        let raw : T
        if !_from_vector_impl(raw, input, index):
            return false
        output.append(raw)
        counter = counter + 1 
    return true

# Reads the elements. Fails if there are more than `max_size`.
fun<T, Int max_size> parse_from_vector(BoundedVector<T, max_size> output, Vector<Byte> input, Int index) -> Bool:
    let elements : Vector<T>
    if !parse_from_vector(elements, input, index):
        return false
    if elements.size() > max_size:
        return false
    output.clear()
    for element in elements:
        output.append(element)
    return true

# Reads a string. Fails if the null terminator is missing.
fun parse_from_vector(String output, Vector<Byte> input, Int index) -> Bool:
    let characters : Vector<Byte>
    if !parse_from_vector(characters, input, index):
        return false
    if characters.empty():
        return false
    if characters.back() != '\0':
        return false
    characters.pop()
    output = ""s
    for character in characters:
        output.append(character)
    return true

# Reads what _append_choice writes. Any number gives one of the choices.
fun _parse_choice(Int position, Int count, Vector<Byte> input, Int index) -> Bool:
    if count <= 256:
        let read : Byte
        if !parse_from_vector(read, input, index):
            return false
        position = (int(read) & 255) % count
        return true
    let read : Int
    if !parse_from_vector(read, input, index):
        return false
    position = wrapped(read, count)
    return true

# Reads a member of an enum. Any number gives one.
fun<Enum X> parse_from_vector(X to_add, Vector<Byte> input, Int index) -> Bool:
    let position : Int
    if !_parse_choice(position, to_add.max() + 1, input, index):
        return false
    to_add.from_int(position)
    return true

# Reads as many elements as the array has.
fun<T, Int X> parse_from_vector(T[X] to_add, Vector<Byte> input, Int index) -> Bool:
    let counter = 0
    while counter < X:
        if !_from_vector_impl(to_add[counter], input, index):
            return false
        counter = counter + 1
    return true

fun<T> _from_vector_impl(T to_add, Vector<Byte> input, Int index) -> Bool:
    if to_add is ByteVectorParsable:
        return to_add.parse_from_vector(input, index)
    else if to_add is Alternative:
        let count = 0
        for field of to_add:
            count = count + 1
        let counter : Int
        if !_parse_choice(counter, count, input, index):
            return false
        for field of to_add:
            if counter == 0:
                using Type = type(field)
                let to_parse : Type
                if !_from_vector_impl(to_parse, input, index):
                    return false
                to_add = to_parse
                return true
            counter = counter - 1
        return false
    else:
        for field of to_add:
            if !_from_vector_impl(field, input, index):
                return false
        return true

# Reads `result` from the bytes that `as_byte_vector` returns. Returns false
# if that is not possible.
fun<T> from_byte_vector(T result, Vector<Byte> input) -> Bool:
    return _from_vector_impl(result, input, 0)

# The same, from the byte at `read_bytes` on. `read_bytes` is moved after what
# is read.
fun<T> from_byte_vector(T result, Vector<Byte> input, Int read_bytes) -> Bool:
    return _from_vector_impl(result, input, read_bytes)

# A type that says how many bytes `as_byte_vector` can return for it. One that implements
# `ByteVectorSerializable` must implement it too, or it counts as one without a maximum.
trait<T> BoundedInBytes:
    fun max_byte_size(T obj) -> Int

fun max_byte_size(Int obj) -> Int:
    return 8

fun max_byte_size(Float obj) -> Int:
    return 8

fun max_byte_size(Bool obj) -> Int:
    return 1

fun max_byte_size(Byte obj) -> Int:
    return 1

fun<Enum T> max_byte_size(T obj) -> Int:
    return _choice_byte_size(obj.max() + 1)

# The same as an Int for the number of elements, and as many elements as it can have.
fun<T, Int max_size> max_byte_size(BoundedVector<T, max_size> obj) -> Int:
    let element : T
    let size = max_byte_size_of(element)
    if size == -1:
        return -1
    return 8 + size * max_size

fun<T, Int X> max_byte_size(T[X] obj) -> Int:
    let element : T
    let size = max_byte_size_of(element)
    if size == -1:
        return -1
    return size * X

fun _choice_byte_size(Int count) -> Int:
    if count <= 256:
        return 1
    return 8

# Returns the most bytes that `as_byte_vector` returns for a value of this type, or -1 if
# there is no maximum, as with a `Vector` or a `String`. Only the type of `obj` matters.
fun<T> max_byte_size_of(T obj) -> Int:
    if obj is BoundedInBytes:
        return obj.max_byte_size()
    else if obj is ByteVectorSerializable:
        return -1
    else if obj is Alternative:
        let count = 0
        let largest = 0
        for field of obj:
            using Type = type(field)
            let other : Type
            let size = max_byte_size_of(other)
            if size == -1:
                return -1
            if size > largest:
                largest = size
            count = count + 1
        return _choice_byte_size(count) + largest
    else:
        let total = 0
        for field of obj:
            let size = max_byte_size_of(field)
            if size == -1:
                return -1
            total = total + size
        return total
