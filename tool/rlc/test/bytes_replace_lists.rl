# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext

# Reading a value from bytes replaces the lists that it already has.

import string
import collections.vector
import serialization.to_byte_vector

cls Unit:
  String name
  Vector<Int> wounds

cls Army:
  Vector<Unit> units
  BoundedVector<Int, 4> reserves

fun make_army(String name, Int size) -> Army:
  let army : Army
  let i = 0
  while i != size:
    let unit : Unit
    unit.name = name
    unit.wounds.append(i)
    army.units.append(unit)
    army.reserves.append(i)
    i = i + 1
  return army

fun is_army(Army army, String name, Int size) -> Bool:
  if army.units.size() != size or army.reserves.size() != size:
    return false
  let i = 0
  while i != size:
    ref unit = army.units[i]
    if !(unit.name == name) or unit.wounds.size() != 1 or unit.wounds[0] != i or army.reserves[i] != i:
      return false
    i = i + 1
  return true

fun main() -> Int:
  let long = as_byte_vector(make_army("orks"s, 3))
  let short = as_byte_vector(make_army("custodes"s, 1))
  let none = as_byte_vector(make_army(""s, 0))

  let army = make_army("tyranids"s, 2)
  if !from_byte_vector(army, long) or !is_army(army, "orks"s, 3):
    return 1
  if !from_byte_vector(army, short) or !is_army(army, "custodes"s, 1):
    return 2
  if !from_byte_vector(army, none) or !is_army(army, ""s, 0):
    return 3

  let text = "before"s
  if !from_byte_vector(text, as_byte_vector("after"s)) or !(text == "after"s) or text.size() != 5:
    return 4
  return 0
