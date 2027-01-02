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

# Strings, and how values are written as text and read back.
#
#     let text = to_string(value)
#     from_string(other, text) # other is now the same as value

import collections.vector
import enum_utils
import serialization.to_byte_vector

# A sequence of characters terminated by a zero byte. A change to the string
# can reallocate its storage and invalidate references to its characters.
cls String:
    Vector<Byte> _data 

    # A string starts empty.
    fun init():
        self._data.init()
        self._data.append('\0')

    # Appends a character.
    fun append(Byte b):
        self._data.back() = b
        self._data.append('\0')

    # Returns a reference to the character at `index`.
    fun get(Int index) -> ref Byte:
        return self._data.get(index)

    # Whether the characters from `pos` on are those of `lit`.
    fun substring_matches(StringLiteral lit, Int pos) -> Bool:
        if pos >= self.size():
            return false

        let current = 0
        while lit[current] != '\0':
            if lit[current] != self.get(pos + current):
                return false
            current = current + 1
        return true

    # The number of characters, without the null terminator.
    fun size() -> Int:
        return self._data.size() - 1

    # How many times a character appears.
    fun count(Byte b) -> Int:
        let to_return = 0
        let index = 0
        while index != self.size():
            if self.get(index) == b:
                to_return = to_return + 1
            index = index + 1
        return to_return

    # Appends another string.
    fun append(StringLiteral str):
        let length = 0
        while str[length] != '\0':
            length = length + 1
        self._data.reserve_more(length)
        let start = self._data._size - 1
        let val = 0
        while val <= length:
            self._data._data[start + val] = str[val]
            val = val + 1
        self._data._size = start + length + 1

    # Appends another string.
    fun append(String str):
        let count = str._data._size
        self._data.reserve_more(count)
        let start = self._data._size - 1
        let val = 0
        while val < count - 1:
            self._data._data[start + val] = str._data._data[val]
            val = val + 1
        self._data._data[start + val] = '\0'
        self._data._size = start + count

    # Appends `str` between double quotes, with a backslash before the quotes
    # and the backslashes it contains.
    fun append_quoted(String str):
        self._data.pop()
        self._data.append('"') 
        let val = 0
        while val < str.size():
            if str[val] == '"' or str[val] == '\\':
                self._data.append('\\') 
            self._data.append(str.get(val)) 
            val = val + 1
        self._data.append('"') 
        self._data.append('\0')

    # `+`. Returns the two strings one after the other, without changing them.
    fun add(String other) -> String:
        let to_ret : String
        to_ret.append(self)
        to_ret.append(other)
        return to_ret

    fun add(StringLiteral other) -> String:
        let to_ret : String
        to_ret.append(self)
        to_ret.append(other)
        return to_ret

    # Whether the two strings have the same characters.
    fun equal(StringLiteral other) -> Bool:
        let counter = 0
        while counter < self.size():
            if self.get(counter) != other[counter]:
                return false
            if other[counter] == '\0':
                return false
            counter = counter + 1
        if other[counter] != '\0':
            return false
        return true

    # Whether the two strings have the same characters.
    fun equal(String other) -> Bool:
        if other.size() != self.size():
            return false
        let counter = 0
        while counter < self.size():
            if self.get(counter) != other.get(counter):
                return false
            counter = counter + 1
        return true

    # Whether the two strings differ.
    fun not_equal(String other) -> Bool:
        return !(self.equal(other))

    fun not_equal(StringLiteral other) -> Bool:
        return !(self.equal(other))

    # Removes the last `quantity` characters.
    fun drop_back(Int quantity):
        self._data.drop_back(quantity)
        self._data[self._data.size() - 1] = byte(0)

    # Returns a reference to the last character.
    fun back() -> ref Byte:
        return self._data.get(self._data.size() - 2)

    # Reverses the string in place.
    fun reverse():
        let x = 0
        let y = self.size() - 1
        while x < y:
            let tmp = self._data.get(x)
            self._data.get(x) = self._data.get(y)
            self._data.get(y) = tmp
            x = x + 1
            y = y - 1

    # Returns the string with a new line after each open parenthesis and
    # comma, and before each closed parenthesis, indented by how many
    # parentheses are open. What is between double quotes does not change.
    fun to_indented_lines() -> String:
        let to_return : String

        let counter = 0
        let scopes = 0
        let quoted = false
        while counter < self.size():
            if self.get(counter) == '"':
                quoted = !quoted
                to_return.append('"')
            else if quoted:
                # what follows a backslash does not close the quotes
                if self.get(counter) == '\\' and counter + 1 < self.size():
                    to_return.append('\\')
                    counter = counter + 1
                to_return.append(self.get(counter))
            else if is_open_paren(self.get(counter)):
                to_return.append(self.get(counter))
                to_return.append('\n')
                scopes = scopes + 1
                _indent_string(to_return, scopes)
            else if is_close_paren(self.get(counter)):
                to_return.append('\n')
                if scopes != 0:
                    scopes = scopes - 1
                _indent_string(to_return, scopes)
                to_return.append(self.get(counter))
            else if self.get(counter) == ',':
                to_return.append(self.get(counter))
                to_return.append('\n')
                _indent_string(to_return, scopes)
                if self.get(counter + 1) == ' ':
                    counter = counter + 1
            else:
                to_return.append(self.get(counter))
            counter = counter + 1

        return to_return

    # Appends the string between quotes, as `append_quoted` does.
    fun append_to_string(String output):
        output.append_quoted(self)

    # Strings are inserted in format strings as they are, without quotes.
    fun append_formatted(String output):
        output.append(self)

    # Reads a string between quotes, as `append_quoted` writes it.
    fun parse_string(String buffer, Int index) -> Bool:
        self = ""s
        _consume_space(buffer, index)
        if buffer.size() == index:
            return false

        if buffer.substring_matches("\"", index):
            index = index + 1
        else:
            return false

        while index != buffer.size():
            if buffer[index] == '"':
                index = index + 1
                return true
            if buffer[index] == '\\':
                index = index + 1
                if index == buffer.size():
                    return false
                if buffer[index] == '"' or buffer[index] == '\\':
                    self.append(buffer[index])
                    index = index + 1
                    continue
                # a backslash that escapes nothing stands for itself
                self.append('\\')

            self.append(buffer[index])
            index = index + 1

        return false

    # Considers every character.
    fun compute_hash() -> Int:
        let hash = 2166136261  # Smaller FNV offset basis to avoid issues with large constants
        let fnv_prime = 16777619  # Smaller FNV prime

        let i = 0
        while i < self.size():
            let char_value = int(self[i])
            hash = hash ^ char_value
            hash = (hash * fnv_prime) & 9223372036854775807
            i = i + 1

        return hash

    # Reads a string. Fails if the null terminator is missing.
    fun parse_from_vector(Vector<Byte> input, Int index) -> Bool:
        let characters : Vector<Byte>
        if !parse_from_vector(characters, input, index):
            return false
        if characters.empty():
            return false
        if characters.back() != '\0':
            return false
        characters.pop()
        self = ""s
        for character in characters:
            self.append(character)
        return true

fun _indent_string(String output, Int count):
    let counter2 = 0
    while counter2 != count:
        output.append("  ")
        counter2 = counter2 + 1

# Turns a literal into a String, as in `"hey"s + " bye"s`.
fun s(StringLiteral literal) -> String:
    let to_return : String
    to_return.append(literal)
    return to_return

# A type that chooses how it is written as text. The others are written
# through their fields, as `{x: 1, y: 2}`.
trait<T> StringSerializable:
    fun append_to_string(T to_add, String output)

# A type that chooses the name that is written before it in an alternative.
trait<T> CustomGetTypeName:
    fun get_type_name(T to_add) -> StringLiteral

# Appends the characters, without quotes.
fun append_to_string(StringLiteral x, String output):
    output.append(x)

# Reads the file at the path `file_name` into `out`, in place of what it had.
# Returns false, without changing `out`, if the file cannot be opened.
ext fun load_file(String file_name, String out) -> Bool

# Replaces `out` with the next line that the user writes, without its end.
# Returns false when there are no more, and leaves `out` empty.
ext fun read_line(String out) -> Bool

# Appends a number. A Float has as many digits as it takes to read the same
# number back.
ext fun append_to_string(Int x, String output)
ext fun append_to_string(Byte x, String output) 
ext fun append_to_string(Float x, String output)

# Appends `true` or `false`.
fun append_to_string(Bool x, String output):
    if x:
        output.append("true")
    else:
        output.append("false")

# Appends the elements, as `[1, 2, 3]`.
fun<T, Int X> append_to_string(T[X] to_add, String output):
    let counter = 0
    output.append('[')

    while counter < X:
        _to_string_impl(to_add[counter], output)
        counter = counter + 1
        if counter != X:
            output.append(", ")

    output.append(']')

# Appends the elements, as `[1, 2, 3]`.
fun<T> append_to_string(Vector<T> to_add, String output):
    let counter = 0
    output.append('[')
    while counter < to_add.size():
        _to_string_impl(to_add.get(counter), output)
        counter = counter + 1
        if counter != to_add.size():
            output.append(", ")

    output.append(']')

# Appends the elements, as `[1, 2, 3]`.
fun<T, Int dim> append_to_string(BoundedVector<T, dim> to_add, String output):
    let counter = 0
    output.append('[')
    while counter < to_add.size():
        _to_string_impl(to_add.get(counter), output)
        counter = counter + 1
        if counter != to_add.size():
            output.append(", ")

    output.append(']')

# Appends the name of the member of an enum.
fun<Enum T> append_to_string(T to_add, String output):
    output.append(as_string_literal(to_add))

fun<T> _print_type(T to_add, StringLiteral default_type_name, String output):
    if to_add is CustomGetTypeName:
        output.append(to_add.get_type_name())
    else:
        _to_string_impl(default_type_name, output)

fun<T> _to_string_impl(T to_add, String output):
    if to_add is StringSerializable:
        to_add.append_to_string(output)
    else if to_add is Alternative:
        let counter = 0
        for name, field of to_add:
            using Type = type(field)
            if to_add is Type:
                _print_type(to_add, name, output)
                output.append(' ')
                _to_string_impl(to_add, output)
            counter = counter + 1
    else:
        output.append('{')
        let added_one = false
        for name, field of to_add:
            _to_string_impl(name, output)
            output.append(": ")
            _to_string_impl(field, output)
            output.append(", ")
            added_one = true
        if added_one:
            output.drop_back(1)
            output.back() = '}'
        else:
            output.append('}')

# Appends to `output` what `to_string` returns.
fun<T> to_string(T to_stringyfi, String output):
    _to_string_impl(to_stringyfi, output)

# Returns any value as text, which `from_string` can read.
fun<T> to_string(T to_stringyfi) -> String:
    let to_return : String
    _to_string_impl(to_stringyfi, to_return)
    return to_return

# Trait that a type can implement to choose the text that format strings
# insert for it. Types that do not implement it are inserted with the text
# of append_to_string, as to_string would write them.
trait<T> Formattable:
    fun append_formatted(T value, String output)

fun append_formatted(StringLiteral value, String output):
    output.append(value)

fun<T> _format_impl(T value, String output):
    if value is Formattable:
        value.append_formatted(output)
    else:
        _to_string_impl(value, output)

# appends `text` to `output`, indenting the lines of `text` after the first
# so that they line up with the column where `text` starts. Empty lines and
# a final newline get no indentation.
fun _append_aligned(String text, String output):
    if text.count('\n') == 0:
        output.append(text)
        return

    let line_start = output.size()
    while line_start > 0 and output.get(line_start - 1) != '\n':
        line_start = line_start - 1

    # the text already on the line, with every character but tabs turned
    # into a space
    let indent : String
    let index = line_start
    while index < output.size():
        if output.get(index) == '\t':
            indent.append('\t')
        else:
            indent.append(' ')
        index = index + 1

    index = 0
    while index < text.size():
        let character = text.get(index)
        output.append(character)
        if character == '\n' and index + 1 < text.size():
            if text.get(index + 1) != '\n':
                output.append(indent)
        index = index + 1

# Inserts `value` in `output` the way a format string does.
fun<T> insert_formatted(T value, String output):
    let text : String
    _format_impl(value, text)
    _append_aligned(text, output)

# Removes the last character of `output` if it is a newline. Format strings
# call it once they are built.
fun drop_trailing_newline(String output):
    if output.size() == 0:
        return
    if output.back() != '\n':
        return
    output._data.drop_back(1)
    output._data.back() = '\0'

# Concatenates the elements of `values`, written as format strings insert
# them, with `separator` between them.
fun<T> join(Vector<T> values, StringLiteral separator) -> String:
    let result : String
    let index = 0
    while index < values.size():
        if index != 0:
            result.append(separator)
        _format_impl(values.get(index), result)
        index = index + 1
    return result

# Concatenates the elements of an array, as for a Vector.
fun<T, Int N> join(T[N] values, StringLiteral separator) -> String:
    let result : String
    let index = 0
    while index < N:
        if index != 0:
            result.append(separator)
        _format_impl(values[index], result)
        index = index + 1
    return result

# A type that chooses how it is read from text. One that implements
# `StringSerializable` must implement it too, to be read back.
#
# `parse_string` reads from the character at `index` on and moves `index`
# after what it read. It returns false if that is not a value of the type.
trait<T> StringParsable:
    fun parse_string(T result, String buffer, Int index) -> Bool

# Whether a character is a space, a new line or a tab.
fun is_space(Byte b) -> Bool:
    return b == ' ' or b == '\n' or b == '\t'

# Whether a character is a letter or a digit.
ext fun is_alphanumeric(Byte b) -> Bool

# Whether a character is one of `([{`.
fun is_open_paren(Byte b) -> Bool:
    return b == '(' or b == '[' or b == '{'

# Whether a character is one of `)]}`.
fun is_close_paren(Byte b) -> Bool:
    return b == ')' or b == '}' or b == ']'

# Reads a number. Fails if an Int or a Byte is out of its range. A Byte goes
# from -128 to 127.
ext fun parse_string(Int result, String buffer, Int index) -> Bool
ext fun parse_string(Byte result, String buffer, Int index) -> Bool
ext fun parse_string(Float result, String buffer, Int index) -> Bool

fun _consume_space(String buffer, Int index):
    while is_space(buffer.get(index)) and index < buffer.size():
        index = index + 1 

# The number of characters of a literal.
fun length(StringLiteral literal) -> Int:
    let size = 0
    while literal[size] != '\0':
        size = size + 1
    return size 

fun _consume_literal(String buffer, StringLiteral literal, Int index) -> Bool:
    _consume_space(buffer, index)
    if !buffer.substring_matches(literal, index):
        return false
    let size = length(literal)
    index = index + size
    return true

fun _consume_literal_token(String buffer, StringLiteral literal, Int index) -> Bool:
    _consume_space(buffer, index)
    if !buffer.substring_matches(literal, index):
        return false
    let counter = length(literal)

    # if there is a trailing alphanumeric character it means
    # we did not perfectly matched the name we were looking for
    let next_char = buffer.get(index + counter)
    if is_alphanumeric(next_char) or next_char == '_' or next_char == '-':
        return false

    index = index + counter

    return true

# Reads `true` or `false`.
fun parse_string(Bool result, String buffer, Int index) -> Bool:
    _consume_space(buffer, index)
    if buffer.size() == index: 
        return false

    if _consume_literal_token(buffer, "true", index):
        result = true
    else if _consume_literal_token(buffer, "false", index):
        result = false
    else:
        return false

    return true

# Reads as many elements as the array has, as `[1, 2, 3]`.
fun<T, Int X> parse_string(T[X] result, String buffer, Int index) -> Bool:
    _consume_space(buffer, index)
    let counter = 0
    if buffer.get(index) != '[':
        return false
    index = index + 1
    _consume_space(buffer, index)

    while counter < X:
        if !_parse_string_impl(result[counter], buffer, index):
            return false
        _consume_space(buffer, index)
        counter = counter + 1
        if counter != X:
            if buffer.get(index) != ',':
                return false
            index = index + 1
            _consume_space(buffer, index)

    if buffer.get(index) != ']':
        return false
    index = index + 1
    return true

# Reads the elements, as `[1, 2, 3]`, in place of those that the vector has.
fun<T> parse_string(Vector<T> result, String buffer, Int index) -> Bool:
    result.clear()
    _consume_space(buffer, index)
    let counter = 0
    if buffer.get(index) != '[':
        return false
    index = index + 1
    _consume_space(buffer, index)

    if buffer.get(index) == ']':
        index = index + 1
        return true

    let keep_parsing = true
    while keep_parsing: 
        let to_parse : T
        if !_parse_string_impl(to_parse, buffer, index):
            return false
        result.append(to_parse)
        _consume_space(buffer, index)
        keep_parsing = buffer.get(index) == ','
        if keep_parsing:
            index = index + 1
            _consume_space(buffer, index)

    if buffer.get(index) != ']':
        return false
    index = index + 1
    return true


# Reads the elements, as `[1, 2, 3]`, in place of those that the vector has.
# Fails if they are more than it can hold.
fun<T, Int x> parse_string(BoundedVector<T, x> result, String buffer, Int index) -> Bool:
    result.clear()
    _consume_space(buffer, index)
    let counter = 0
    if buffer.get(index) != '[':
        return false
    index = index + 1
    _consume_space(buffer, index)

    if buffer.get(index) == ']':
        index = index + 1
        return true

    let keep_parsing = true
    while keep_parsing: 
        let to_parse : T
        if !_parse_string_impl(to_parse, buffer, index):
            return false
        if !result.append(to_parse):
            return false
        _consume_space(buffer, index)
        keep_parsing = buffer.get(index) == ','
        if keep_parsing:
            index = index + 1
            _consume_space(buffer, index)

    if buffer.get(index) != ']':
        return false
    index = index + 1
    return true

# Reads the name of a member of an enum.
fun<Enum T> parse_string(T result, String buffer, Int index) -> Bool:
    # Check if there is any alphanumeric characters in the bufer
    if buffer.size() == index: 
        return false

    # Iterate over all fields in the Enum
    let i = 0
    let b : T
    while i != b.max() + 1:
        # Create an enum obj corresponding to each field
        b.from_int(i)

        # Check if buffer has same name as enum field
        if _consume_literal_token(buffer, as_string_literal(b), index):
            result.from_int(i)
            return true

        i = i + 1
    return false

fun<T> _parse_type(T to_parse, String buffer, StringLiteral type_name, Int index) -> Bool:
    if to_parse is CustomGetTypeName:
        return _consume_literal_token(buffer, to_parse.get_type_name(), index)
    else:
        return _consume_literal_token(buffer, type_name, index)

fun<T> _parse_string_impl(T result, String buffer, Int index) -> Bool:
    if result is StringParsable:
        return result.parse_string(buffer, index)
    else if result is Alternative:
        for name, field of result:
            using Type = type(field)
            if _parse_type(field, buffer, name, index):
                let to_parse : Type 
                if !_parse_string_impl(to_parse, buffer, index):
                    return false
                result = to_parse
                return true
        return false
    else:
        if !_consume_literal(buffer, "{", index):
            return false
        for name, field of result:
            if !_consume_literal_token(buffer, name, index):
                return false
            if !_consume_literal(buffer, ":", index):
                return false
            if !_parse_string_impl(field, buffer, index):
                return false
            _consume_literal(buffer, ",", index)
        if !_consume_literal(buffer, "}", index):
            return false

        return true

# Reads `result` from the text that `to_string` writes. Returns false if
# `buffer` does not start with a value of its type.
fun<T> from_string(T result, String buffer) -> Bool:
    let index = 0
    return _parse_string_impl(result, buffer, index)

# The same, from the character at `index` on. `index` is moved after what is
# read.
fun<T> from_string(T result, String buffer, Int index) -> Bool:
    return _parse_string_impl(result, buffer, index)

# rlc --interpret has its own version of the smallest functions of String, in
# lib/dialect/src/InterpretLibrary.cpp. A change to one must be made to both.
