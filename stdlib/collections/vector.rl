## Copyright 2024 Massimo Fioravanti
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

# Sequences of elements whose size can change.


# Stores elements contiguously, as the vector of C++. Operations that
# reallocate storage invalidate references to its elements. Retrieve an
# element again after changing the vector.
cls<T> Vector:
    OwningPtr<T> _data
    Int _size
    Int _capacity

    fun _grow(Int target_size):
        if self._capacity >= target_size:
            return
        let old_data = self._data
        let old_capacity = self._capacity
        self._copy_to_new_memory(target_size)
        self._release(old_data, old_capacity)

    # Copies the elements to memory with room for target_size of them and more
    # to come. The caller releases the old memory.
    #
    # This and _release are rarely called by append, but every append would
    # hold a copy of them if they were inlined.
    @never_inline
    fun _copy_to_new_memory(Int target_size):
        let capacity = target_size * 2
        if self._capacity == 0:
            # the elements in excess are constructed too, and most vectors that
            # are filled once stay as they are
            capacity = target_size
        let new_data = __builtin_malloc_do_not_use<T>(capacity)
        let counter = 0
        while counter < capacity:
            __builtin_construct_do_not_use(new_data[counter])
            counter = counter + 1

        # get and size are called rather than reading the fields because the
        # wrappers of other languages have only the methods that are used
        counter = 0
        while counter < self.size():
            new_data[counter] = self.get(counter)
            counter = counter + 1
        self._capacity = capacity
        self._data = new_data

    @never_inline
    fun _release(OwningPtr<T> data, Int capacity):
        if capacity == 0:
            return
        let counter = 0
        while counter < capacity:
            __builtin_destroy_do_not_use(data[counter])
            counter = counter + 1
        __builtin_free_do_not_use(data)

    # A vector starts empty, and allocates no memory until it has elements.
    fun init():
        # nothing is allocated until there is something to hold
        let none : OwningPtr<T>
        self._size = 0
        self._capacity = 0
        self._data = none

    # Destroys the elements and releases their memory.
    fun drop():
        self._release(self._data, self._capacity)
        self._size = 0
        self._capacity = 0

    # Copies the elements of `other`.
    fun assign(Vector<T> other):
        let count = other._size
        let source = other._data
        if count <= self._capacity:
            # the memory at hand is enough, also when other is this vector
            let i = 0
            while i < count:
                self._data[i] = source[i]
                i = i + 1
            while i < self._size:
                __builtin_destroy_do_not_use(self._data[i])
                __builtin_construct_do_not_use(self._data[i])
                i = i + 1
            self._size = count
            return
        let old_data = self._data
        let old_capacity = self._capacity
        self._capacity = count
        self._data = __builtin_malloc_do_not_use<T>(count)
        self._size = 0
        let counter = 0
        while counter < count:
            __builtin_construct_do_not_use(self._data[counter])
            if counter < count - 1:
                self._data[counter] = source[counter]
            counter = counter + 1
        self._size = count - 1
        self.append(source[count - 1])
        self._release(old_data, old_capacity)

    # Changes how many elements there are. The last ones are removed, or
    # default ones are added.
    fun resize(Int new_size):
        if new_size > self._size:
          self._grow(new_size)
          let x : T
          while self._size != new_size:
            self.append(x)
        else:
          self.drop_back(self._size - new_size)

    # Returns a reference to the last element. The vector must not be empty.
    fun back() -> ref T:
        assert(self._size > 0, "out of bound vector access")
        return self._data[self._size - 1]

    # Returns a reference to the element at `index`.
    fun get(Int index) -> ref T:
        assert(index >= 0, "out of bound vector access")
        assert(index < self._size, "out of bound vector access")
        return self._data[index]

    # Assigns `value` to the element at `index`.
    fun set(Int index, T value):
        assert(index >= 0, "out of bound vector access")
        assert(index < self._size, "out of bound vector access")
        self._data[index] = value

    # Appends an element.
    fun append(T value):
        if self._size == self._capacity:
            # value can be an element of this vector, so the old memory is
            # released after it is copied
            let old_data = self._data
            let old_capacity = self._capacity
            self._copy_to_new_memory(self._size + 1)
            self._data[self._size] = value
            self._release(old_data, old_capacity)
        else:
            self._data[self._size] = value
        self._size = self._size + 1

    # Allocates the memory for `quantity` more elements, so that appending
    # them does not move the others.
    fun reserve_more(Int quantity):
        self._grow(self._size + quantity)

    # Appends every element of `other`, which can be this vector.
    fun append_all(Vector<T> other):
        let count = other._size
        if self._size + count > self._capacity:
            self._grow(self._size + count)
        let start = self._size
        let counter = 0
        while counter < count:
            self._data[start + counter] = other._data[counter]
            counter = counter + 1
        self._size = start + count

    # Whether there are no elements.
    fun empty() -> Bool:
        return self._size == 0

    # Removes all the elements.
    fun clear():
        self.drop_back(self._size)

    # Removes the last element and returns it. The vector must not be empty.
    fun pop() -> T:
        assert(self._size > 0, "out of bound vector access")
        let to_return = self._data[self._size - 1]
        self._size = self._size - 1
        __builtin_destroy_do_not_use(self._data[self._size])
        __builtin_construct_do_not_use(self._data[self._size])
        return to_return

    # Removes the last `quantity` elements.
    fun drop_back(Int quantity):
        assert(quantity >= 0, "cannot drop a negative number of elements")
        assert(quantity <= self._size, "out of bound vector access")
        let counter = self._size - quantity
        while counter < self._size: 
            __builtin_destroy_do_not_use(self._data[counter])
            __builtin_construct_do_not_use(self._data[counter])
            counter = counter + 1
        self._size = self._size - quantity

    # Removes the element at `index`, and moves back those that follow.
    fun erase(Int index):
        assert(index >= 0, "out of bound vector access")
        assert(index < self._size, "out of bound vector access")
        let counter = index
        while counter < self._size - 1: 
            self._data[counter] = self._data[counter + 1]
            counter = counter + 1
        self.drop_back(1)

    # The number of elements.
    fun size() -> Int:
        return self._size

# A vector that never has more than `max_size` elements.
#
# Machine learning can observe it, since the room it takes is known: that of
# `max_size` elements, however many there are.
cls<T, Int max_size> BoundedVector:
    Vector<T> _data

    # Copies the elements of `other`.
    fun assign(BoundedVector<T, max_size> other):
        self._data = other._data

    # Changes how many elements there are, up to `max_size`.
    fun resize(Int new_size):
        if new_size > max_size:
            new_size = max_size
        self._data.resize(new_size)

    # The largest number of elements.
    fun max_size() -> Int:
        return max_size

    # As in `Vector`.
    fun back() -> ref T:
        return self._data.back()

    # As in `Vector`.
    fun get(Int index) -> ref T:
        return self._data.get(index)

    # As in `Vector`.
    fun set(Int index, T value):
        self._data.set(index, value)

    # Appends an element and returns true, or does nothing and returns false if
    # there are already `max_size`.
    fun append(T value) -> Bool:
        if self.size() >= max_size:
            return false
        self._data.append(value)
        return true

    # As in `Vector`.
    fun empty() -> Bool:
        return self._data.empty()

    # As in `Vector`.
    fun clear():
        self._data.clear()

    # As in `Vector`.
    fun pop() -> T:
        return self._data.pop()

    # As in `Vector`.
    fun drop_back(Int quantity):
        self._data.drop_back(quantity)

    # As in `Vector`.
    fun erase(Int index):
        self._data.erase(index)

    # The number of elements.
    fun size() -> Int:
        return self._data.size()

# Returns a vector with a copy of each element of an array, as in
# `to_vector([1, 2, 3])`.
fun<T, Int N> to_vector(T[N] values) -> Vector<T>:
    let result : Vector<T>
    let index = 0
    while index < N:
        result.append(values[index])
        index = index + 1
    return result

# rlc --interpret has its own version of the smallest functions of Vector, in
# lib/dialect/src/InterpretLibrary.cpp. A change to one must be made to both.
