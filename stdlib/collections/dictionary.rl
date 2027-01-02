## Copyright 2024 Samuele Pasini
##
## Licensed under the Apache License, Version 2.0 (the "License");
## you may not use this file except in compliance with the License.
## You may obtain a copy of the License at
##
##    http://www.apache.org/licenses/LICENSE-2.0
##
## Unless required by applicable law or agreed to in writing, software
## distributed under the License is distributed on an "AS IS" BASIS,
## WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
## See the License for the specific language governing permissions and
## limitations under the License.

# Values found by their key.

import serialization.to_byte_vector
import algorithms.hash
import serialization.print
import algorithms.equal
import collections.vector
import string

# An entry of the table of a `Dict`, which is only for the dictionary itself.
cls<KeyType, ValueType> Entry:
    Bool occupied
    Int hash
    KeyType key
    ValueType value

# A hash table, which finds the value of a key without looking at the others.
# Keys are compared with `equal` and hashed with `compute_hash_of`, which work
# on any type. A key that implements `CustomEqual` must implement `Hashable`
# too, so that equal keys have the same hash.
#
# A change to the dictionary can move the values, and invalidates the
# references to them.
cls<KeyType, ValueType> Dict:
    # Each entry is at the position that its hash asks for, or after it if that
    # is taken. When two want the same one, it goes to the
    # one that is farther from its own.
    # Every entry of _entries is constructed, including those that are not
    # occupied, so all of them can be assigned and destroyed.
    OwningPtr<Entry<KeyType, ValueType>> _entries
    Int _size
    # a power of two, so that & with it minus one is the remainder
    Int _capacity

    # A dictionary starts empty.
    fun init():
        self._allocate(4)

    # Replaces the table with an empty one. The caller releases the old one.
    fun _allocate(Int capacity):
        self._size = 0
        self._capacity = capacity
        self._entries = __builtin_malloc_do_not_use<Entry<KeyType, ValueType>>(capacity)
        let index = 0
        while index < capacity:
            __builtin_construct_do_not_use(self._entries[index])
            self._entries[index].occupied = false
            index = index + 1

    fun _release(OwningPtr<Entry<KeyType, ValueType>> entries, Int capacity):
        if capacity == 0:
            return
        let index = 0
        while index < capacity:
            __builtin_destroy_do_not_use(entries[index])
            index = index + 1
        __builtin_free_do_not_use(entries)

    # Destroys the entries and releases their memory.
    fun drop():
        self._release(self._entries, self._capacity)
        self._size = 0
        self._capacity = 0

    # Copies the entries of `other`.
    fun assign(Dict<KeyType, ValueType> other):
        # the copy is made before the old entries are released, since other
        # can be this dictionary
        let old_entries = self._entries
        let old_capacity = self._capacity
        let source = other._entries
        let size = other._size
        self._allocate(other._capacity)
        let index = 0
        while index < self._capacity:
            if source[index].occupied:
                self._entries[index] = source[index]
            index = index + 1
        self._size = size
        self._release(old_entries, old_capacity)

    # How far the entry at `index` is from the position that its hash asks for.
    fun _distance(Int index) -> Int:
        return (index - self._entries[index].hash) & (self._capacity - 1)

    # Returns the position of `key`, or -1 if it is not in the dictionary.
    fun _find(KeyType key, Int hash) -> Int:
        if self._size == 0:
            return -1
        let index = hash & (self._capacity - 1)
        let distance = 0
        while distance < self._capacity:
            ref entry = self._entries[index]
            if !entry.occupied:
                return -1
            if entry.hash == hash and equal(entry.key, key):
                return index
            # key would have taken the place of an entry that is closer to its
            # own
            if self._distance(index) < distance:
                return -1
            distance = distance + 1
            index = (index + 1) & (self._capacity - 1)
        return -1

    # Adds a key that is not in the dictionary, which must have room for it.
    fun _place(Int hash, KeyType key, ValueType value):
        self._size = self._size + 1
        let index = hash & (self._capacity - 1)
        let distance = 0
        while self._entries[index].occupied and self._distance(index) >= distance:
            distance = distance + 1
            index = (index + 1) & (self._capacity - 1)

        if !self._entries[index].occupied:
            ref entry = self._entries[index]
            entry.occupied = true
            entry.hash = hash
            entry.key = key
            entry.value = value
            return

        # the entries that are here move forward. key and value are copied
        # first because they can be parts of one of them
        let moving : Entry<KeyType, ValueType>
        moving.occupied = true
        moving.hash = hash
        moving.key = key
        moving.value = value
        while self._entries[index].occupied:
            let here = self._distance(index)
            if here < distance:
                let displaced = self._entries[index]
                self._entries[index] = moving
                moving = displaced
                distance = here
            distance = distance + 1
            index = (index + 1) & (self._capacity - 1)
        self._entries[index] = moving

    # Gives `value` to `key`, in place of the value that it had. Always
    # returns true.
    fun insert(KeyType key, ValueType value) -> Bool:
        let hash = compute_hash_of(key)
        let found = self._find(key, hash)
        if found != -1:
            self._entries[found].value = value
            return true

        # a quarter of the table is always free
        if (self._size + 1) * 4 <= self._capacity * 3:
            self._place(hash, key, value)
            return true

        # key and value can be in the old table, which is released at the end
        let old_entries = self._entries
        let old_capacity = self._capacity
        self._allocate(old_capacity * 2)
        let index = 0
        while index < old_capacity:
            ref entry = old_entries[index]
            if entry.occupied:
                self._place(entry.hash, entry.key, entry.value)
            index = index + 1
        self._place(hash, key, value)
        self._release(old_entries, old_capacity)
        return true

    # Returns a reference to the value of `key`, which must be in the
    # dictionary: see `contains`.
    fun get(KeyType key) -> ref ValueType:
        let index = self._find(key, compute_hash_of(key))
        assert(index != -1, "key not found")
        return self._entries[index].value

    # Whether `key` has a value.
    fun contains(KeyType key) -> Bool:
        return self._find(key, compute_hash_of(key)) != -1

    # Removes `key` and its value. Returns whether it was there.
    fun remove(KeyType key) -> Bool:
        let index = self._find(key, compute_hash_of(key))
        if index == -1:
            return false
        self._size = self._size - 1
        # the entries that follow and are not at their own position move back
        let next = (index + 1) & (self._capacity - 1)
        while self._entries[next].occupied and self._distance(next) != 0:
            self._entries[index] = self._entries[next]
            index = next
            next = (next + 1) & (self._capacity - 1)
        __builtin_destroy_do_not_use(self._entries[index])
        __builtin_construct_do_not_use(self._entries[index])
        self._entries[index].occupied = false
        return true

    # Returns the keys, in no particular order.
    fun keys() -> Vector<KeyType>:
        let to_return : Vector<KeyType>
        let index = 0
        while index < self._capacity:
            if self._entries[index].occupied:
                to_return.append(self._entries[index].key)
            index = index + 1
        return to_return

    # Returns the values, in the order that `keys` returns their keys.
    fun values() -> Vector<ValueType>:
        let to_return : Vector<ValueType>
        let index = 0
        while index < self._capacity:
            if self._entries[index].occupied:
                to_return.append(self._entries[index].value)
            index = index + 1
        return to_return

    # Whether there are no keys.
    fun empty() -> Bool:
        return self._size == 0

    # The number of keys.
    fun size() -> Int:
        return self._size

    # Removes all the keys.
    fun clear():
        self.drop()
        self._allocate(4)

    # Whether two dictionaries have the same keys with equal values, in whatever
    # order they were inserted.
    fun custom_equal(Dict<KeyType, ValueType> rhs) -> Bool:
        if self.size() != rhs.size():
            return false
        let index = 0
        while index < self._capacity:
            ref entry = self._entries[index]
            if entry.occupied:
                let found = rhs._find(entry.key, entry.hash)
                if found == -1:
                    return false
                if !equal(entry.value, rhs._entries[found].value):
                    return false
            index = index + 1
        return true

    # Considers the keys and the values, and not their order.
    fun compute_hash() -> Int:
        let hash = self.size()
        let index = 0
        while index < self._capacity:
            ref entry = self._entries[index]
            if entry.occupied:
                hash = hash + compute_hash_of(entry.hash * 31 + compute_hash_of(entry.value))
            index = index + 1
        return hash & 9223372036854775807

    # Appends the keys and the values, as `{1: 10, 2: 20}`, in no particular order.
    fun append_to_string(String output):
        output.append('{')
        let written = 0
        let index = 0
        while index < self._capacity:
            ref entry = self._entries[index]
            if entry.occupied:
                if written != 0:
                    output.append(", ")
                to_string(entry.key, output)
                output.append(": ")
                to_string(entry.value, output)
                written = written + 1
            index = index + 1
        output.append('}')

    # Reads the keys and the values, as `{1: 10, 2: 20}`, in place of those that
    # the dictionary has.
    fun parse_string(String buffer, Int index) -> Bool:
        self.clear()
        if !_skip(buffer, index, '{'):
            return false
        if _skip(buffer, index, '}'):
            return true
        while true:
            let key : KeyType
            let value : ValueType
            if !from_string(key, buffer, index) or !_skip(buffer, index, ':'):
                return false
            if !from_string(value, buffer, index):
                return false
            self.insert(key, value)
            if !_skip(buffer, index, ','):
                return _skip(buffer, index, '}')
        return false

    # Appends the number of keys, as an Int, and then each key and its value.
    fun append_to_vector(Vector<Byte> output):
        append_to_vector(self.size(), output)
        let index = 0
        while index < self._capacity:
            ref entry = self._entries[index]
            if entry.occupied:
                append_to_byte_vector(entry.key, output)
                append_to_byte_vector(entry.value, output)
            index = index + 1

    # Reads the keys and the values, in place of those that the dictionary has.
    fun parse_from_vector(Vector<Byte> input, Int index) -> Bool:
        self.clear()
        let size : Int
        if !parse_from_vector(size, input, index):
            return false
        let count = 0
        while count < size:
            let key : KeyType
            let value : ValueType
            if !from_byte_vector(key, input, index):
                return false
            if !from_byte_vector(value, input, index):
                return false
            self.insert(key, value)
            count = count + 1
        return true

# Moves `index` after `expected` and the spaces before it, if it comes next.
fun _skip(String buffer, Int index, Byte expected) -> Bool:
    while index < buffer.size() and is_space(buffer.get(index)):
        index = index + 1
    if index >= buffer.size() or buffer.get(index) != expected:
        return false
    index = index + 1
    return true
