# The values that a type of the game can have, as an interface shows them and
# gives them to actions.

import string
import bounded_arg
import enumeration
import enum_utils
import collections.vector

cls<Paths...> FieldPaths:
    Paths paths...

fun paths_type(type C) -> type:
    return FieldPaths<field_paths(C)...>

# The numbers that stand for the values of a type: those of a `BInt`, the
# positions of the members of an enum, 0 and 1 for a `Bool`. They go from
# `low` to `high` excluded, and `names` has the names of the values, in order.
# A type that is not `bounded` has too many values, and no names.
cls ValueRange:
    Bool bounded
    Int low
    Int high
    Vector<String> names

# Returns the names of the members of an enum, in order, and none for other
# types.
fun<V> enum_names(V value) -> Vector<String>:
    let names : Vector<String>
    let member : V
    if member is Enum:
        let i = 0
        while i <= member.max():
            member.from_int(i)
            names.append(s(member.as_string_literal()))
            i = i + 1
    return names

# Whether the type is a number that lists its values, as a `BInt`: an
# `Enumerable` class with a single field, `Int value`.
fun<T> is_bounded_number(T value) -> Bool:
    if is_enumeration(T):
        return false
    if is_class(T):
        if value is Enumerable:
            return only_has_value(value)
    return false

# Whether two texts are the same.
fun same_text(StringLiteral a, StringLiteral b) -> Bool:
    let i = 0
    while a[i] == b[i]:
        if a[i] == '\0':
            return true
        i = i + 1
    return false

# Whether `Int value` is the only field of a class.
fun<T> only_has_value(T value) -> Bool:
    let fields = 0
    let found = false
    for name, field of value:
        fields = fields + 1
        if field is Int:
            found = same_text(name, "value")
    return found and fields == 1

# Returns the number in a value of a type that `is_bounded_number` accepts.
fun<T> number_in(T value) -> Int:
    for name, field of value:
        if field is Int:
            return field
    return 0

# The first number that a value can be, and the one after the last. It is not
# `bounded` when it can be any number.
cls ValueBounds:
    Bool bounded
    Int low
    Int high

# A number that knows its bounds, as `BInt`.
trait<T> KnowsBounds:
    fun known_bounds(T value) -> ValueBounds

fun<Int Low, Int High> known_bounds(BInt<Low, High> value) -> ValueBounds:
    let bounds : ValueBounds
    bounds.bounded = High > Low
    bounds.low = Low
    bounds.high = High
    return bounds

fun<Int Low, Int High> known_bounds(LinearlyDistributedInt<Low, High> value) -> ValueBounds:
    let bounds : ValueBounds
    bounds.bounded = High > Low
    bounds.low = Low
    bounds.high = High
    return bounds

# Returns the numbers that a value can be, without their names as in `value_range`,
# which takes a lot longer.
fun<T> value_bounds(T value) -> ValueBounds:
    let bounds : ValueBounds
    if value is KnowsBounds:
        return known_bounds(value)
    if value is Bool:
        bounds.bounded = true
        bounds.high = 2
        return bounds
    if value is Enum:
        bounds.bounded = true
        bounds.high = value.max() + 1
        return bounds
    if is_bounded_number(value):
        let range = value_range(value)
        bounds.bounded = range.bounded
        bounds.low = range.low
        bounds.high = range.high
    return bounds

# Returns the values that a type can have. Without `Enumerable` it has no
# range.
fun<T> value_range(T value) -> ValueRange:
    let range : ValueRange
    if value is Bool:
        range.names.append("no"s)
        range.names.append("yes"s)
        range.high = 2
    if is_enumeration(T):
        range.names = enum_names(value)
        range.high = range.names.size()
    if is_class(T):
        if value is Enumerable:
            if is_bounded_number(value):
                let values : Vector<T>
                enumerate(value, values)
                let i = 0
                while i < values.size():
                    range.names.append(to_string(number_in(values.get(i))))
                    i = i + 1
                if values.size() != 0:
                    range.low = number_in(values.get(0))
                    range.high = number_in(values.back()) + 1
    range.bounded = range.high > range.low
    return range

fun<P> field_key(P path) -> String:
    return s(type_name(P))

# Store the complete reflected path of each numeric field for Get. The
# collection stack may hold elements of different types at every depth.
fun<T> number_fields(T element) -> Vector<String>:
    let fields : Vector<String>
    if is_class(T):
        let paths : paths_type(Path<T>)
        for name, field, path of element, paths:
            if field is Int or is_bounded_number(field):
                fields.append(field_key(path))
    return fields

# One field for each type that a variable such as `Unit | Door` can hold.
cls<Types...> HeldTypes:
    Types types...

fun held_types(type T) -> type:
    if is_alternative(T):
        return HeldTypes<alternative_types(T)...>
    return HeldTypes<>

# Whether `value` has the fields `x` and `y`, which are numbers.
fun<T> is_pixel(T value) -> Bool:
    if !is_class(T):
        return false
    let coordinates = 0
    for name, field of value:
        if same_text(name, "x") or same_text(name, "y"):
            if field is Int or is_bounded_number(field):
                coordinates = coordinates + 1
    return coordinates == 2

# Whether a selector is one of the fields of the given value.
fun<R, Q> has_field(R value, Q selector) -> Bool:
    if is_class(R):
        let paths : paths_type(Path<R>)
        for path of paths:
            if path is Q:
                return true
    return false
