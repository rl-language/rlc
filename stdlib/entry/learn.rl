# What Python and JavaScript need of a game, to train on it and to show it.
# `rlc-learn`, `rlc-play` and the other tools ask for it by themselves. When a
# program is compiled by hand, `--entry=learn` adds it.

import action
import algorithms.equal
import observation
import random_action
import serialization.print
import serialization.to_byte_vector

# Uses every function that Python and JavaScript need, so that they are part
# of the program and can be called. It is not meant to run.
fun<G, A, Groups, Any> learn(G game, A variant, Groups groups, Any validators):
  let state : G
  let serialized = as_byte_vector(state)
  from_byte_vector(state, serialized)
  let x : A
  to_string(state)
  to_string(x)
  from_string(x, ""s)
  from_string(state, ""s)
  parse_actions(x, serialized)
  from_byte_vector(x, serialized)
  parse_action_optimized(x, serialized, 0)
  enumerate(x).size()
  equal(variant, variant)
  # the type of each action, which python can build on its own
  for field of variant:
    using ActionType = type(field)
    let action : ActionType
    to_string(action)
    print(action)
  let v : Vector<Float>
  to_observation_tensor(state, 0, v)
  print(variant)
  print(state)
  v.resize(10)
  v.size()
  observation_tensor_size(state)
  let vector : Vector<A>
  load_action_vector_file("dc"s, vector)
  apply(vector, state)

  let v_byte : Vector<Byte>
  # python/rlc/program.py calls it by its mangled name, to train
  get_valid_actions(v_byte, vector, state)
  make_valid_actions_vector(vector, state)
  emit_observation_tensor_warnings(state)
  print_enumeration_errors(variant)
  let tables = policy_action_tables(groups, variant)
  if tables.size() > 0:
    tables.get(0)
  let picker : RandomActions<Groups, A>
  # python writes random bytes in it
  v_byte.resize(10)
  random_action(game, picker, validators, v_byte, variant)
  print_partial_enumeration_errors(variant, game, validators)
  let made = actions_made_of_bytes(groups, variant, game, validators)
  if made.size() > 0:
    made.get(0)
  max_bytes_of_action(variant, game, validators)
  can_make_from_bytes(variant, game, validators)
  make_from_bytes(variant, game, validators, v_byte)

# Returns the candidate actions of each resumption group, which are the
# choices that a network has when the game waits there. The actions are those
# that `enumerate` returns for `AnyGameAction`, without the ones that cannot be
# listed, for which there is `actions_made_of_bytes`.
fun<Groups, Any> policy_action_tables(Groups groups, Any variant) -> Vector<Vector<Any>>:
  let tables : Vector<Vector<Any>>
  # Size the outer vector up front so growing it never copies full tables.
  tables.resize(count_action_groups(groups))
  let i = 0
  for group of groups:
    append_group_actions(group, tables.get(i))
    i = i + 1
  return tables
