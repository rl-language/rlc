# RUN: rlc %s -o %t -i %stdlib
# RUN: %t%exeext
# RUN: rlc %s -o %t2 -i %stdlib -O2
# RUN: %t2%exeext

# Numbers are the same after they are written to bytes and read again, also
# those with a byte of 128 or more, which is negative as a Byte.

import serialization.to_byte_vector

fun keeps(Int number) -> Bool:
  let bytes = as_byte_vector(number)
  let read : Int
  return from_byte_vector(read, bytes) and read == number

fun keeps(Float number) -> Bool:
  let bytes = as_byte_vector(number)
  let read : Float
  return from_byte_vector(read, bytes) and read == number

fun main() -> Int:
  let number = 0
  while number != 70000:
    if !keeps(number) or !keeps(-number):
      return 1
    number = number + 1

  # each bit
  number = 1
  while number != 0:
    if !keeps(number) or !keeps(-number) or !keeps(number - 1):
      return 2
    number = number * 2

  if !keeps(0.1) or !keeps(-0.1) or !keeps(1.0 / 3.0) or !keeps(123456.789):
    return 3

  number = -128
  while number != 128:
    let bytes = as_byte_vector(byte(number))
    let read : Byte
    if !from_byte_vector(read, bytes) or int(read) != number:
      return 4
    number = number + 1

  let yes = true
  let no = false
  let read : Bool
  if !from_byte_vector(read, as_byte_vector(yes)) or !read:
    return 5
  if !from_byte_vector(read, as_byte_vector(no)) or read:
    return 6
  return 0
