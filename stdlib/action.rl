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

# What is needed to play a game from the outside: listing its actions, telling
# which are legal, applying them, and reading them from texts and bytes.
#
# An action marked with `@classes` has a type for each of its actions, and an
# alternative of all of them, as `AnyGameAction` for a game named `Game`. The
# functions of this module take that alternative to know what to read or list.
#
#     let any : AnyGameAction
#     let choices = enumerate(any)
#     let legal = make_valid_actions_vector(choices, game)
#     get_valid_actions(legal, choices, game)

import collections.vector
import serialization.to_byte_vector
import serialization.print
import bounded_arg
import math.numeric
import algorithms.equal
import enum_utils
import enumeration

# An action that can be applied to a game of type `FrameType`. `@classes`
# makes one for each action of a game, as `GameMove`, and `AnyGameAction`,
# which holds any of them. `can apply(action, game)` tells whether the game
# allows it.
trait<FrameType, ActionType> ApplicableTo:
  fun apply(ActionType action, FrameType frame)

# Applies the actions one after the other, and stops at the first that the
# game does not allow. Returns whether all of them were applied.
fun<FrameType, ActionType> apply(Vector<ActionType> action, FrameType frame) -> Bool:
  for current in action:
    if current is ApplicableTo<FrameType>:
      if !can apply(current, frame):
        return false
      apply(current, frame)

  return true

# Reads actions from `input`, from the byte at `read_bytes` on, and applies to
# `state` those that it allows. The others are skipped. Stops at the first
# that cannot be read. `variant` tells the type of the actions, as
# `AnyGameAction`, and holds the last one that was read.
fun<FrameType, AllActionsVariant> parse_and_execute(FrameType state, AllActionsVariant variant, Vector<Byte> input, Int read_bytes):
  let before = -1
  while read_bytes < input.size() and read_bytes != before:
    before = read_bytes
    if !from_byte_vector(variant, input, read_bytes):
      return
    if variant is ApplicableTo<FrameType>:
      if can apply(variant, state):
        apply(variant, state)

# Returns the actions written in `input` from the byte at `read_bytes` on, up
# to the first that cannot be read. `variant` tells their type, as
# `AnyGameAction`.
fun<AllActionsVariant> parse_actions(AllActionsVariant variant, Vector<Byte> input, Int read_bytes) -> Vector<AllActionsVariant>:
  let to_return : Vector<AllActionsVariant>
  let before = -1
  while read_bytes < input.size() and read_bytes != before:
    before = read_bytes
    if !from_byte_vector(variant, input, read_bytes):
      return to_return
    to_return.append(variant)

  return to_return

# Moves `current` after the spaces and the lines that start with `#`.
fun _consume_comments(String input, Int current):
  while current < input.size():
    if input[current] == '#':
      while current < input.size() and input[current] != '\n':
        current = current + 1
    else if is_space(input[current]):
      current = current + 1
    else:
      return

# Returns the actions written in a text, as `print` writes them, up to the
# first that cannot be read. Lines that start with `#` can come before each of
# them.
fun<AllActionsVariant> parse_actions(AllActionsVariant variant, String input) -> Vector<AllActionsVariant>:
  let to_return : Vector<AllActionsVariant>
  let counter = 0
  _consume_comments(input, counter)
  while from_string(variant, input, counter):
    _consume_comments(input, counter)
    to_return.append(variant)
  return to_return

# Parses an action whose kind takes a single byte. The kind is the remainder of
# that byte divided by the number of kinds, so that every byte is valid.
fun<AllActionsVariant> parse_action_optimized(AllActionsVariant variant, Vector<Byte> input, Int read_bytes) -> Bool:
  let num_actions = 0
  for field of variant:
    num_actions = num_actions + 1

  let kind : Byte
  if !from_byte_vector(kind, input, read_bytes):
    return false

  let counter = (int(kind) & 255) % num_actions

  for field of variant:
    if counter == 0:
      using Type = type(field)
      let to_parse : Type
      if !from_byte_vector(to_parse, input, read_bytes):
        return false
      variant = to_parse
      return true
    counter = counter - 1

  return false

# Reads a number from 0 to `count - 1`, to choose one of `count` things. It takes
# as few bytes as that number needs, and at least one. A missing byte counts as 0.
fun parse_choice(Int count, Vector<Byte> input, Int read_bytes) -> Int { count > 0 }:
  let value = 0
  let limit = 1
  while limit < count or limit == 1:
    let digit : Byte
    from_byte_vector(digit, input, read_bytes)
    value = value * 256 + (int(digit) & 255)
    limit = limit * 256
  return value % count

# The same as with `read_bytes`, from the first byte.
fun<AllActionsVariant> parse_actions(AllActionsVariant variant, Vector<Byte> input) -> Vector<AllActionsVariant>:
  return parse_actions(variant, input, 0)

# The same, from the first byte.
fun<FrameType, AllActionsVariant> parse_and_execute(FrameType state, AllActionsVariant variant, Vector<Byte> input):
  parse_and_execute(state, variant, input, 0)

# Returns the vector that `get_valid_actions` writes to, with an element for
# each of `all_actions`.
fun<FrameType, ActionType> make_valid_actions_vector(Vector<ActionType> all_actions, FrameType state) -> Vector<Byte>:
  let valid_actions : Vector<Byte>
  let i = 0
  while i != all_actions.size():
    valid_actions.append(byte(1))
    i = i + 1
  return valid_actions

# How many candidates of the same kind `get_valid_actions` checks together.
const VALID_ACTIONS_CHUNK = 64

# Writes in `valid_actions` a 1 for each of `all_actions` that can be applied
# to `state`, and a 0 for the others.
#
# The candidates of a kind follow each other in what `enumerate` returns, and
# are checked together by a loop that knows their type. What a precondition
# asks of the state alone, such as whether a nested action is the one that
# waits, is then the same in the whole loop, and optimized builds ask it once.
fun<FrameType, ActionType> get_valid_actions(Vector<Byte> valid_actions, Vector<ActionType> all_actions, FrameType state):
  let i = 0
  let kinds : ActionType
  if kinds is Alternative:
    let before = -1
    while i != before:
      before = i
      for kind of kinds:
        using Kind = type(kind)
        let known : Kind
        if known is ApplicableTo<FrameType>:
          while _is_kind(all_actions, i, known):
            i = _check_valid_chunk(valid_actions, all_actions, state, i, known)
  while i != all_actions.size():
    ref action = all_actions[i]
    if action is ApplicableTo<FrameType>:
      if can apply(action, state):
        valid_actions[i] = byte(1)
      else:
        valid_actions[i] = byte(0)
    i = i + 1

fun<ActionType, Kind> _is_kind(Vector<ActionType> all_actions, Int i, Kind kind) -> Bool:
  if i >= all_actions.size():
    return false
  ref action = all_actions[i]
  return action is Kind

# Checks the candidates from the one at first, up to a chunk of them or to the
# next kind, and returns the position after them. The answers are written to a
# local array, which cannot be a part of the state: otherwise the state would
# have to be read again after each of them.
fun<FrameType, ActionType, Kind> _check_valid_chunk(Vector<Byte> valid_actions, Vector<ActionType> all_actions, FrameType state, Int first, Kind kind) -> Int:
  let chunk : Kind[VALID_ACTIONS_CHUNK]
  let legal : Bool[VALID_ACTIONS_CHUNK]
  let count = 0
  while count != VALID_ACTIONS_CHUNK and _is_kind(all_actions, first + count, kind):
    ref action = all_actions[first + count]
    if action is Kind:
      chunk[count] = action
    count = count + 1
  if kind is ApplicableTo<FrameType>:
    let i = 0
    while i != count:
      legal[i] = can apply(chunk[i], state)
      i = i + 1
  let written = 0
  while written != count:
    valid_actions[first + written] = byte(int(legal[written]))
    written = written + 1
  return first + count

# Reads the actions written in a file, as `parse_actions` does with a text.
# Returns false if the file cannot be read.
fun<ActionType> load_action_vector_file(String file_name, Vector<ActionType> out) -> Bool:
  let content : String
  if !load_file(file_name, content):
    return false
  let variant : ActionType
  out = parse_actions(variant, content)
  return true

# Appends every value of every action in a resumption group to out,
# converted to the variant type of out.
fun<Group, AllActionsVariant> append_group_actions(Group group, Vector<AllActionsVariant> out):
  for field of group:
    using Action = type(field)
    let action : Action
    # enumerate has a value even for an Int, which is not one of its choices
    if is_surely_enumerable(Action):
      _append_values(action, out)
    else if get_enumeration_errors(action).size() == 0:
      _append_values(action, out)

fun<Action, AllActionsVariant> _append_values(Action action, Vector<AllActionsVariant> out):
  for value in enumerate(action):
    let choice : AllActionsVariant
    choice = value
    out.append(choice)

# Number of distinct resumption groups of a Resumption*Action alternative.
fun<Groups> count_action_groups(Groups groups) -> Int:
  let count = 0
  for group of groups:
    count = count + 1
  return count

# Appends to out the candidate actions of the group at position target
# of a Resumption*Action alternative.
fun<Groups, AllActionsVariant> append_group_actions(Groups groups, Int target, Vector<AllActionsVariant> out):
  let current = 0
  for group of groups:
    if current == target:
      append_group_actions(group, out)
    current = current + 1

# Implemented by every Resumption*Action alternative generated by @classes.
trait<T> ResumptionGroups:
  fun resumption_group(T groups, Int resume_index) -> Int

# Returns the `resume_index` of a game, to give to `ActionGroupCache`. A template
# cannot read the field itself, since it does not know the type of the game.
fun<G> resume_index_of(G game) -> Int:
  # it is the first field of every action
  for field of game:
    if field is Int:
      return field
  return -1

# Candidate actions of a game, enumerated one resumption group at a time
# the first time the game waits on that group. Groups is the
# Resumption*Action alternative and AllActionsVariant the Any*Action one
# generated by @classes.
cls<Groups, AllActionsVariant> ActionGroupCache:
  Vector<Vector<AllActionsVariant>> _tables
  Vector<Bool> _filled
  Vector<AllActionsVariant> _none

  # Returns the candidates of the group the game waits on at resume_index,
  # or an empty vector when it waits on nothing. Candidates still need
  # can apply to check their preconditions against the state.
  fun get(Int resume_index) -> ref Vector<AllActionsVariant>:
    let groups : Groups
    let group = -1
    if groups is ResumptionGroups:
      group = resumption_group(groups, resume_index)
    if group == -1:
      return self._none
    if self._filled.size() == 0:
      # Size the tables once, while they are all still empty.
      let count = count_action_groups(groups)
      self._tables.resize(count)
      self._filled.resize(count)
    if !self._filled.get(group):
      append_group_actions(groups, group, self._tables.get(group))
      self._filled.set(group, true)
    return self._tables.get(group)
