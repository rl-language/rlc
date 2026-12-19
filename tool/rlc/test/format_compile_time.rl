# Formats a messy file that uses every compile time construct and compares
# the result with a golden file. The golden file must be a fixed point of
# the formatter, and must still compile to the same program.
# RUN: split-file %s %t
# RUN: rlc %t/input.rl --format -i %stdlib 2>/dev/null > %t/formatted.rl
# RUN: diff %t/expected.rl %t/formatted.rl
# RUN: rlc %t/expected.rl --format -i %stdlib 2>/dev/null | diff %t/expected.rl -
# RUN: rlc %t/expected.rl -o %t/exec -i %stdlib 2> %t/log
# RUN: FileCheck %s < %t/log
# RUN: %t/exec%exeext

# CHECK-DAG: expected.rl:123:3: remark: Point
# CHECK-DAG: expected.rl:124:3: remark: 16
# CHECK-DAG: expected.rl:128:3: remark: Int[3][2]
# CHECK-DAG: expected.rl:129:3: remark: Int[2]
# CHECK-DAG: expected.rl:130:3: remark: 88
# CHECK-DAG: expected.rl:131:3: remark: ["points", "shape", "cells"]
# CHECK-DAG: expected.rl:132:3: remark: shape
# CHECK-DAG: expected.rl:133:3: remark: Vector<Int>
# CHECK-DAG: expected.rl:134:3: remark: true
# CHECK-DAG: expected.rl:135:3: remark: true
# CHECK-DAG: expected.rl:136:3: remark: 4
# CHECK-DAG: expected.rl:137:3: remark: 2
# CHECK-DAG: expected.rl:138:3: remark: 2
# CHECK-DAG: expected.rl:139:3: remark: Vector<Int>
# CHECK-DAG: expected.rl:140:3: remark: Visit{count: 2, last: Int, first: Box<type>{content: Int}}

#--- input.rl
import collections.vector

trait<T> Shaped:
  fun area(T self) -> Int

cls   Point :
      Int x
      Int y

fun area(Point p) -> Int:
  return p.x*p.y

using Shape = Point|Float|Int[2]

cls Board:
  Point[3] points
  Shape   shape
  Vector<Int> cells

# returns the type unchanged
fun identity( type T )->type :
  return T

fun pair_of(type T)  -> type: # an array of two T
  return T[2]

fun   grid(type T,Int rows,Int columns) -> type:
  return T[columns][rows]

fun is_shaped(type T)->Bool:
  return T is Shaped

fun is_shape(type T) -> Bool:
  return T is Alternative

# a value of a compile time function can depend on a type
fun size_of(type T) -> Int:
  if T is Int:
    return 8
  else if is_array( T ):
    return array_size(T)*size_of(element_type(T))
  else if is_alternative(T):
    let largest = 0
    let i = 0
    let options = alternative_types(T)
    while i < alternative_count(T):
      let current = size_of(options[i])
      if current > largest:
        largest = current
      i = i+1
    return largest + 8
  else if is_class(T):
    let total = 0
    for   F   in field_types( T ):  # each field
      total = total + size_of(F)
    return total
  return 0

fun first_field(type T) -> type:
  let F = field_types(T)[0]
  return F

fun field_name(type T, Int i) -> StringLiteral:
  return field_names(T)[i]

fun index_of(type T,StringLiteral wanted)->Int:
  let i = 0
  for name in field_names(T):
    if name==wanted:
      break
    i = i+1
  return i

fun non_bool_count(type T) -> Int:
  let n = 0
  for F in field_types(T):
    if F is Bool:
      continue # skip it
    n = n + 1
  return n

fun describe(type T) -> StringLiteral:
  let name = type_name(T)
  return name

cls<T> Box:
  T content

cls   Visit:   # exists only at compile time
  Int   count
  type last
  Box< type >   first

fun record( type T,Visit visit ):
  if visit.count==0:
    visit.first.content = T
  visit.count = visit.count+1
  visit.last=T

fun reset(Visit visit) :
  visit.count = 0
  return

fun visit_all(type T)->Visit:
  let visit : Visit
  for F in field_types(T):
    record(F,visit)
  return visit

fun last_visited(type T) -> type:
  let visit = visit_all(T)
  let result :   type
  result = visit.last
  reset(visit)
  return result

fun<T> twice(T value) -> Int:
  static_print(type identity(T))
  static_print(size_of(T))
  return size_of(T) * 2

fun main() -> Int:
  static_print(type grid(identity(Int), 2, 3))
  static_print(type pair_of(first_field(Point)))
  static_print(size_of(Board))
  static_print(field_names(Board))
  static_print(field_name(Board, 1))
  static_print(describe(type Vector<Int>))
  static_print(is_shaped(Point))
  static_print(is_shape(Shape))
  static_print(array_size(type Int[4]))
  static_print(index_of(Board, "cells"))
  static_print(non_bool_count(Point))
  static_print(type last_visited(Board))
  static_print(visit_all(Point))
  let g : grid(Int, 2, 3)
  g[1][2] = 5
  let p : first_field(Board)
  p[0].x = 1
  if twice(p[0]) != 32:
    return 1
  return g[1][2] - 5 + p[0].x - 1
#--- expected.rl
import collections.vector

trait<T> Shaped:
  fun area(T self) -> Int

cls Point:
  Int x
  Int y

fun area(Point p) -> Int:
  return p.x * p.y

using Shape = Point | Float | Int[2]

cls Board:
  Point[3] points
  Shape shape
  Vector<Int> cells

# returns the type unchanged
fun identity(type T) -> type:
  return T

fun pair_of(type T) -> type: # an array of two T
  return T[2]

fun grid(type T, Int rows, Int columns) -> type:
  return T[columns][rows]

fun is_shaped(type T) -> Bool:
  return T is Shaped

fun is_shape(type T) -> Bool:
  return T is Alternative

# a value of a compile time function can depend on a type
fun size_of(type T) -> Int:
  if T is Int:
    return 8
  else if is_array(T):
    return array_size(T) * size_of(element_type(T))
  else if is_alternative(T):
    let largest = 0
    let i = 0
    let options = alternative_types(T)
    while i < alternative_count(T):
      let current = size_of(options[i])
      if current > largest:
        largest = current
      i = i + 1
    return largest + 8
  else if is_class(T):
    let total = 0
    for F in field_types(T): # each field
      total = total + size_of(F)

    return total

  return 0

fun first_field(type T) -> type:
  let F = field_types(T)[0]
  return F

fun field_name(type T, Int i) -> StringLiteral:
  return field_names(T)[i]

fun index_of(type T, StringLiteral wanted) -> Int:
  let i = 0
  for name in field_names(T):
    if name == wanted:
      break
    i = i + 1

  return i

fun non_bool_count(type T) -> Int:
  let n = 0
  for F in field_types(T):
    if F is Bool:
      continue # skip it
    n = n + 1

  return n

fun describe(type T) -> StringLiteral:
  let name = type_name(T)
  return name

cls<T> Box:
  T content

cls Visit: # exists only at compile time
  Int count
  type last
  Box<type> first

fun record(type T, Visit visit):
  if visit.count == 0:
    visit.first.content = T
  visit.count = visit.count + 1
  visit.last = T

fun reset(Visit visit):
  visit.count = 0
  return

fun visit_all(type T) -> Visit:
  let visit : Visit
  for F in field_types(T):
    record(F, visit)

  return visit

fun last_visited(type T) -> type:
  let visit = visit_all(T)
  let result : type
  result = visit.last
  reset(visit)
  return result

fun<T> twice(T value) -> Int:
  static_print(type identity(T))
  static_print(size_of(T))
  return size_of(T) * 2

fun main() -> Int:
  static_print(type grid(identity(Int), 2, 3))
  static_print(type pair_of(first_field(Point)))
  static_print(size_of(Board))
  static_print(field_names(Board))
  static_print(field_name(Board, 1))
  static_print(describe(type Vector<Int>))
  static_print(is_shaped(Point))
  static_print(is_shape(Shape))
  static_print(array_size(type Int[4]))
  static_print(index_of(Board, "cells"))
  static_print(non_bool_count(Point))
  static_print(type last_visited(Board))
  static_print(visit_all(Point))
  let g : grid(Int, 2, 3)
  g[1][2] = 5
  let p : first_field(Board)
  p[0].x = 1
  if twice(p[0]) != 32:
    return 1
  return g[1][2] - 5 + p[0].x - 1

