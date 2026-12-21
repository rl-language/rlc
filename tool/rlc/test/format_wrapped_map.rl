# RUN: rlc %s --format > %t.rl
# RUN: rlc %t.rl --format | diff %t.rl -

cls<T...> Group:
    T items...

cls LongElementNameToForceWrappingInBothPositions:
    Int field

using Pair = Group<LongElementNameToForceWrappingInBothPositions, LongElementNameToForceWrappingInBothPositions>
using Next = Int

map transform:
    Int -> Group<LongElementNameToForceWrappingInBothPositions, LongElementNameToForceWrappingInBothPositions>
    Bool -> Int
