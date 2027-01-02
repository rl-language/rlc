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

# Listing every value of a type, as all the moves that an action allows.

import collections.vector
import string
import enum_utils
import serialization.print

# A type that lists its own values: `enumerate` appends all of them to
# `output`. A Bool appends true and false.
#
# Types that are made only of enumerable ones do not need it. They are listed
# by `enumerate(value)`.
trait<T> Enumerable:
  fun enumerate(T obj, Vector<T> output)

# Appends true and false.
fun enumerate(Bool b, Vector<Bool> output):
  output.append(true)
  output.append(false)

fun<T> _enumerate_impl(T obj, Int current_argument, Vector<T> out, Int num_args):
  let counter = 0
  for field of obj:
    if counter == current_argument:
      let vec = enumerate(field)

      let next_current_argument = current_argument + 1
      let is_last_one = next_current_argument == num_args
      let counter_2 = 0
      while counter_2 != vec.size():
        field = vec.get(counter_2)
        if is_last_one:
          out.append(obj)
        else:
          _enumerate_impl(obj, next_current_argument, out, num_args)
        counter_2 = counter_2 + 1
      return
    counter = counter + 1

# Appends to `out` the names of the fields in `context`, separated by dots.
fun write_tensor_warning_context(String out, Vector<String> context):
  let i = 0
  while i != context.size():
    out.append(context[i])
    if i + 1 != context.size():
      out.append(".")
    i = i + 1

# A type that explains why it cannot be enumerated, or that looks for the
# reason in its elements. `context` has the names of the fields that lead to
# `x`.
trait<T> CustomEnumerationError:
  fun enumeration_error(T x, String out, Vector<String> context)

# Appends to `out` why the type has no list of values. Those of an array would
# be too many, since they are the combinations of the values of its elements.
fun enumeration_error(Int x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Int, which is not enumerable. Replace it instead with a BInt with appropriate bounds or specify yourself how to enumerate it.
")

fun enumeration_error(Byte x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Byte, which is not enumerable. Replace it instead with a BInt with appropriate bounds or specify yourself how to enumerate it.
")

fun enumeration_error(Float x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Float, which is not enumerable. Specify yourself how to enumerate it.
")

fun<T> enumeration_error(OwningPtr<T> x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type OwningPtr, which is not enumerable.
")

fun<T, Int size> enumeration_error(T[size] x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is an array, which is not enumerable. Use a separate argument or action for each element, or specify yourself how to enumerate the type that contains it.
")

fun<T> enumeration_error(Vector<T> x, String out, Vector<String> context):
  out.append("ERROR: ")
  write_tensor_warning_context(out, context)
  out.append(" is of type Vector, which is not enumerable. Use a separate argument or action for each element, or specify yourself how to enumerate the type that contains it.
")

# Appends to `out` what `get_enumeration_errors` returns. `context` has the
# names of the fields that lead to `obj`.
fun<T> get_enumeration_errors_impl(T obj, String out, Vector<String> context):
  if obj is CustomEnumerationError:
    obj.enumeration_error(out, context)
    return
  if obj is Enumerable:
    return
  if obj is Alternative:
    for name, field of obj:
      using Type = type(field)
      if needs_enumeration_check(Type):
        let t : Type
        context.append(s(name))
        get_enumeration_errors_impl(t, out, context)
        context.pop()
    return
  for name, field of obj:
    using Field = type(field)
    if needs_enumeration_check(Field):
      context.append(s(name))
      get_enumeration_errors_impl(field, out, context)
      context.pop()

# Returns the fields of a type that prevent it from being enumerated, and why,
# or an empty string if there are none.
fun<T> get_enumeration_errors(T obj) -> String:
  let to_return : String
  if needs_enumeration_check(T):
    let context : Vector<String>
    get_enumeration_errors_impl(obj, to_return, context)

  return to_return

# 0 means no errors, 1 needs a program's hook, 2 has a known error.
# A hook takes a value, so only the standard errors can decide failure here.
fun _enumeration_status(type T) -> Int:
  if T is CustomEnumerationError:
    if T is Int or T is Byte or T is Float:
      return 2
    return 1
  if T is Enumerable:
    return 0
  let status = 0
  if is_alternative(T):
    for Kind in alternative_types(T):
      let child = _enumeration_status(Kind)
      if child > status:
        status = child
  else if is_class(T):
    for Field in field_types(T):
      let child = _enumeration_status(Field)
      if child > status:
        status = child
  return status

# Whether the compiler knows that `get_enumeration_errors` returns an empty string.
fun is_surely_enumerable(type T) -> Bool:
  return _enumeration_status(T) == 0

# Whether a diagnostic can be produced for T. Used to skip whole field paths.
fun needs_enumeration_check(type T) -> Bool:
  return _enumeration_status(T) != 0

fun _has_enumeration_error(type T) -> Bool:
  return _enumeration_status(T) == 2

# Whether a list can be made. Only undecided cases need to run custom hooks.
fun<T> can_enumerate(T obj) -> Bool:
  if is_surely_enumerable(T):
    return true
  if _has_enumeration_error(T):
    return false
  return get_enumeration_errors(obj).size() == 0

# Prints what `get_enumeration_errors` returns. Returns true if there was
# nothing to print.
fun<T> print_enumeration_errors(T obj) -> Bool:
  if is_surely_enumerable(T):
    return true
  let s = get_enumeration_errors(obj)
  if s.size() == 0:
    return true
  print(s)
  return false

# Appends the members of an enum, in order.
fun<Enum T> enumerate(T b, Vector<T> output):
  let i = 0
  while i != b.max() + 1:
    let b : T
    b.from_int(i)
    output.append(b)
    i = i + 1

# Returns every value of the type of `obj`. Those of a type that is not
# `Enumerable` are the combinations of the values of its fields, and those of
# an alternative are the values of each of its types.
#
#     let choice : BInt<0, 3>
#     enumerate(choice).size() # 3
fun<T> enumerate(T obj) -> Vector<T>:
  let to_return : Vector<T>
  if obj is Enumerable:
    obj.enumerate(to_return)
  else if obj is Alternative:
    for field of obj:
      using Type = type(field)
      let new_field : Type
      let alternatives = enumerate(new_field)
      let counter = 0
      while counter < alternatives.size():
        obj = alternatives.get(counter)
        to_return.append(obj)
        counter = counter + 1
  else:
    let num_fields = 0
    for field of obj:
      num_fields = num_fields + 1
    if num_fields == 0:
      to_return.append(obj)
      return to_return
    _enumerate_impl(obj, 0, to_return, num_fields)

  return to_return
