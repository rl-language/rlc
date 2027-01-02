#
#Copyright 2024 Massimo Fioravanti
#
#Licensed under the Apache License, Version 2.0 (the "License");
#you may not use this file except in compliance with the License.
#You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
#Unless required by applicable law or agreed to in writing, software
#distributed under the License is distributed on an "AS IS" BASIS,
#WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#See the License for the specific language governing permissions and
#limitations under the License.
#

# Turning values into the numbers that machine learning observes.
#
#     to_observation_tensor(state, 0) # what the first player sees

import collections.vector
import string
import bounded_arg
import enum_utils
import enumeration
import hidden
import math.numeric
import serialization.print

# A type that chooses how machine learning observes it.
# `size_as_observation_tensor` returns how many numbers it takes, which must
# not depend on the value. `write_in_observation_tensor` writes that many from
# `counter` on, and moves `counter` after them. They should be from -1 to 1,
# and one-hot when they stand for a choice. `observer_id` is the player that
# observes, for what is not shown to everyone.
#
# Types that do not implement it are observed through their fields.
trait<T> Tensorable:
  fun write_in_observation_tensor(T obj, Int observer_id, Vector<Float> output, Int counter)
  fun size_as_observation_tensor(T obj) -> Int

# Writes `count` zeros from `index` on and moves `index` after them. Whatever
# has nothing to show must still fill the room that size_as_observation_tensor
# declares: the tensor can hold the observation of another player.
fun write_zeros_in_observation_tensor(Int count, Vector<Float> output, Int index):
  let written = 0
  while written < count:
    output.get(index) = 0.0
    index = index + 1
    written = written + 1

# Writes `value` as a one-hot vector: a number for each value from `min` to
# `max - 1`, all of them 0 but that of `value`, which is 1.
fun write_in_observation_tensor(Int value, Int min, Int max, Vector<Float> output, Int index):
  let counter = min
  while counter < max:
    if counter == value:
      output.get(index) = 1.0
    else:
      output.get(index) = 0.0
    index = index + 1
    counter = counter + 1

# Writes nothing. What an Int without bounds means is not known, so it is not
# observed, and `tensorable_warning` tells it.
fun write_in_observation_tensor(Int obj, Int observer_id, Vector<Float> output, Int index):
  return

# An Int is not observed.
fun size_as_observation_tensor(Int obj) -> Int:
  return 0

# Writes nothing, as for an Int.
fun write_in_observation_tensor(Float obj, Int observer_id, Vector<Float> output, Int index):
  return

# A Float is not observed.
fun size_as_observation_tensor(Float obj) -> Int:
  return 0

# Writes 1 for true and 0 for false.
fun write_in_observation_tensor(Bool obj, Int observer_id, Vector<Float> output, Int index):
  if obj:
    output.get(index) = 1.0
  else:
    output.get(index) = 0.0
  index = index + 1

# A Bool is a number.
fun size_as_observation_tensor(Bool obj) -> Int:
  return 1

# Writes a one-hot vector.
fun write_in_observation_tensor(Byte obj, Int observer_id, Vector<Float> output, Int index):
  write_in_observation_tensor(int(obj), -128, 128, output, index)

# A Byte has 256 values.
fun size_as_observation_tensor(Byte obj) -> Int:
  return 256

# Writes the elements one after the other.
fun<T, Int X> write_in_observation_tensor(T[X] obj, Int observer_id, Vector<Float> output, Int index):
  let counter = 0
  while counter < X:
    _to_observation_tensor(obj[counter], observer_id, output, index)
    counter = counter + 1

# An array takes the room of all of its elements.
fun<T, Int X> size_as_observation_tensor(T[X] obj) -> Int:
  return _size_as_observation_tensor_impl(obj[0]) * X

# Writes nothing, because a Vector can have any size. Use a `BoundedVector`
# for what must be observed.
fun<T> write_in_observation_tensor(Vector<T> obj, Int observer_id, Vector<Float> output, Int index):
  return

# A Vector is not observed.
fun<T> size_as_observation_tensor(Vector<T> obj) -> Int:
  return 0

# Writes the elements one after the other, and zeros for those that are
# missing up to `max_size`.
fun<T, Int max_size> write_in_observation_tensor(BoundedVector<T, max_size> obj, Int observer_id, Vector<Float> output, Int index):
  let counter = 0
  while counter < obj.size():
    _to_observation_tensor(obj.get(counter), observer_id, output, index)
    counter = counter + 1
  # the elements that are missing keep their place, so that what follows is
  # always at the same position
  let missing : T
  write_zeros_in_observation_tensor((max_size - obj.size()) * _size_as_observation_tensor_impl(missing), output, index)

# A BoundedVector always takes the room of `max_size` elements.
fun<T, Int max_size> size_as_observation_tensor(BoundedVector<T, max_size> obj) -> Int:
  let t : T
  return _size_as_observation_tensor_impl(t) * max_size

# Writes a one-hot vector.
fun<Int min, Int max> write_in_observation_tensor(BInt<min, max> obj, Int observer_id, Vector<Float> output, Int index):
  write_in_observation_tensor(obj.value, min, max, output, index)

# A BInt has a number for each of its values.
fun<Int min, Int max> size_as_observation_tensor(BInt<min, max> obj) -> Int:
  return max - min

# Writes a number, which is -0.5 for `min` and less than 0.5 for all the
# others.
fun<Int min, Int max> write_in_observation_tensor(LinearlyDistributedInt<min, max> obj, Int observer_id, Vector<Float> output, Int index):
  output[index] = (float(obj.value - min) - (float(max - min) / 2.0)) / float(max - min)
  index = index + 1

# A LinearlyDistributedInt is a single number.
fun<Int min, Int max> size_as_observation_tensor(LinearlyDistributedInt<min, max> obj) -> Int:
  return 1

# Writes nothing, whoever observes.
fun<T> write_in_observation_tensor(Hidden<T> obj, Int observer_id, Vector<Float> output, Int index):
    return

# What is hidden takes no room.
fun<T> size_as_observation_tensor(Hidden<T> obj) -> Int:
    return 0

# Writes the value for the players that see it, and zeros for the others.
fun<T> write_in_observation_tensor(HiddenInformation<T> obj, Int observer_id, Vector<Float> output, Int index):
    if observer_id == obj.owner or obj.owner == -1:
        to_observation_tensor(obj.value, observer_id, output, index)
    else:
        write_zeros_in_observation_tensor(observation_tensor_size(obj.value), output, index)

# The room of the value, whether it is visible or not.
fun<T> size_as_observation_tensor(HiddenInformation<T> obj) -> Int:
    return observation_tensor_size(obj.value)

fun<T> _size_as_observation_tensor_impl(T obj) -> Int:
  if obj is Tensorable:
    return obj.size_as_observation_tensor()
  else if obj is Enum:
    return obj.max() + 1
  else if obj is Alternative:
    let alternative_count = 0
    for field of obj:
      alternative_count = alternative_count + 1
    let max_size = 0
    for field of obj:
      using Type = type(field)
      let fake : Type
      max_size = max(_size_as_observation_tensor_impl(fake), max_size)
    return max_size + alternative_count
  else:
    let to_return = 0
    for field of obj:
      to_return = to_return + _size_as_observation_tensor_impl(field)
    return to_return

fun<T> _to_observation_tensor(T obj, Int observer_id, Vector<Float> output, Int index):
  if obj is Tensorable:
    obj.write_in_observation_tensor(observer_id, output, index)
    return
  else if obj is Enum:
    write_in_observation_tensor(obj.as_int(), 0, obj.max() + 1, output, index)
    return
  else if obj is Alternative:
    let alternative_count = 0
    for field of obj:
      alternative_count = alternative_count + 1
    let current = 0
    let largest_field = _size_as_observation_tensor_impl(obj) - alternative_count
    for field of obj:
      using Type = type(field)
      if obj is Type:
        let zeros_to_add = largest_field - _size_as_observation_tensor_impl(obj)
        write_in_observation_tensor(current, 0, alternative_count, output, index)
        _to_observation_tensor(field, observer_id, output, index)
        write_zeros_in_observation_tensor(zeros_to_add, output, index)
        return
      current = current + 1
  else:
    for field of obj:
      _to_observation_tensor(field, observer_id, output, index)

# Writes in `output` what the player `observer_id` sees of `obj`. `output`
# must already have room for the `observation_tensor_size` of `obj`.
fun<T> to_observation_tensor(T obj, Int observer_id, Vector<Float> output):
  _to_observation_tensor(obj, observer_id, output, 0)

# The same, from the position `written_bytes` on, which is moved after what is
# written. In spite of its name it counts numbers.
fun<T> to_observation_tensor(T obj, Int observer_id, Vector<Float> output, Int written_bytes):
  _to_observation_tensor(obj, observer_id, output, written_bytes)

# Returns what the player `observer_id` sees of `obj`.
fun<T> to_observation_tensor(T obj, Int observer_id) -> Vector<Float>:
  let output : Vector<Float>
  let x = _size_as_observation_tensor_impl(obj)
  while x != 0:
    x = x - 1
    output.append(0.0)
  _to_observation_tensor(obj, observer_id, output, 0)
  return output

# How many numbers the observation of `obj` takes. It does not depend on its
# value.
fun<T> observation_tensor_size(T obj) -> Int:
  return _size_as_observation_tensor_impl(obj)

# A type that warns when machine learning would not observe it, or that looks
# for such types in its elements. `context` has the names of the fields that
# lead to `x`.
trait<T> CustomTensorWarnings:
  fun tensorable_warning(T x, String out, Vector<String> context)

# Appends to `out` that values of this type are not observed. The elements of
# arrays and bounded vectors are checked instead of them.
fun tensorable_warning(Int x, String out, Vector<String> context):
  out.append("WARNING: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Int, which is not tensorable. Replace it instead with a BInt with appropriate bounds or specify yourself how to serialize it, or wrap it in a Hidden object. It will be ignored by machine learning.
")

fun tensorable_warning(Float x, String out, Vector<String> context):
  out.append("WARNING: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Float, which is not tensorable. Specify yourself how to serialize it, or wrap it in a Hidden object. It will be ignored by machine learning
")

fun<T> tensorable_warning(OwningPtr<T> x, String out, Vector<String> context):
  out.append("WARNING: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type OwningPtr, which is not tensorable. Specify yourself how to serialize it, or wrap it in a Hidden object. It will be ignored by machine learning.
")

fun<T, Int size> tensorable_warning(T[size] x, String out, Vector<String> context):
  let t : T
  context.append("[0]"s)
  _observation_tensor_warnings(t, out, context)
  context.pop()

fun<T, Int max_size> tensorable_warning(BoundedVector<T, max_size> x, String out, Vector<String> context):
  let t : T
  context.append("[0]"s)
  _observation_tensor_warnings(t, out, context)
  context.pop()

fun<T> tensorable_warning(Vector<T> x, String out, Vector<String> context):
  out.append("WARNING: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Vector, which is not tensorable. Replace it instead with a BoundedVector or specify yourself how to serialize it, or wrap it in a Hidden object. It will be ignored by machine learning.
")

# Check types before constructing field paths. Custom warnings take precedence
# over Tensorable, since even an ignored value can have a tensor size of zero.
fun _needs_tensor_warning(type T) -> Bool:
  if is_array(T):
    return _needs_tensor_warning(element_type(T))
  if T is CustomTensorWarnings:
    return true
  if T is Tensorable or T is Enum:
    return false
  if is_alternative(T):
    for Kind in alternative_types(T):
      if _needs_tensor_warning(Kind):
        return true
  else if is_class(T):
    let i = 0
    for Field in field_types(T):
      if field_names(T)[i] != "resume_index":
        if _needs_tensor_warning(Field):
          return true
      i = i + 1
  return false

fun<T, Int N> _needs_tensor_warning(type<BoundedVector<T, N>> V) -> Bool:
  return _needs_tensor_warning(T)

fun<T> _observation_tensor_warnings(T obj, String out, Vector<String> context):
  if obj is CustomTensorWarnings:
    obj.tensorable_warning(out, context)
    return
  if obj is Alternative:
    for field of obj:
      using Type = type(field)
      if _needs_tensor_warning(Type):
        let t : Type
        _observation_tensor_warnings(t, out, context)
    return
  for name, field of obj:
    using Field = type(field)
    if _needs_tensor_warning(Field):
      if s(name) != "resume_index":
        context.append(s(name))
        _observation_tensor_warnings(field, out, context)
        context.pop()

# Returns the fields of `obj` that machine learning does not observe, and why,
# or an empty string if there are none. Wrap in `Hidden` what is left out on
# purpose.
fun<T> to_observation_tensor_warnings(T obj) -> String:
  let warnings : String
  if _needs_tensor_warning(T):
    let x : Vector<String>
    x.append("obj"s)
    _observation_tensor_warnings(obj, warnings, x)
  return warnings

# Prints what `to_observation_tensor_warnings` returns, if there is something.
fun<T> emit_observation_tensor_warnings(T obj):
  if _needs_tensor_warning(T):
    let errors = to_observation_tensor_warnings(obj)
    if errors.size() != 0:
      print(errors)
