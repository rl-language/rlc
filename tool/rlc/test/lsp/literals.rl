# RUN: split-file %s %t
# RUN: rlc-lsp --annotated %t/complete.rl -i %stdlib | FileCheck %t/complete.rl
# RUN: rlc-lsp --annotated %t/written.rl -i %stdlib | FileCheck %t/written.rl
# RUN: rlc-lsp --annotated %t/unclosed.rl -i %stdlib | FileCheck %t/unclosed.rl
# RUN: rlc-lsp --annotated %t/interface.rl -i %stdlib | FileCheck %t/interface.rl

# The fields between the braces of a class in a template argument, and their
# values.

#--- complete.rl
enum Side:
    left
    right

cls Point:
    Int x
    Int y

using Place = Side | Point | Int

cls Look:
    Int width
    Side side
    Place place
    Bool shown
    StringLiteral name

cls<Look L, T> Styled:
    T child

using Spot = Look

# a brace in a comment { or in a string does not count
using A = Styled<Look{width: 3, side: left}, Styled<Spot{name: "a{\"", shown: true}, Int>>
#                     ^ completion
# CHECK: completion
# CHECK-NEXT: width Int
# CHECK-NEXT: side Side
# CHECK-NEXT: place
# CHECK-NEXT: shown Bool
# CHECK-NEXT: name StringLiteral
#                       ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: width Int
# CHECK-NEXT: side Side
# CHECK-NEXT: place
# CHECK-NEXT: shown Bool
# CHECK-NEXT: name StringLiteral
#                               ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: side Side
# CHECK-NEXT: place
# CHECK-NEXT: shown Bool
# CHECK-NEXT: name StringLiteral
# only a number fits
#                            ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: none
#                                     ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: left Side
# CHECK-NEXT: right Side
#                                                                       ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: width Int
# CHECK-NEXT: side Side
# CHECK-NEXT: place
# CHECK-NEXT: shown Bool
#                                                                              ^ completion
# CHECK-NEXT: completion
# CHECK-NEXT: true Bool
# CHECK-NEXT: false Bool

# over more lines, in another literal, and by order
using B = Styled<
    Look{
        width: 3, # the size }
        place: Point{x: 1, y: 2}},
        #      ^ completion
        # CHECK-NEXT: completion
        # CHECK-NEXT: left Side
        # CHECK-NEXT: right Side
        # CHECK-NEXT: Point
        #                  ^ completion
        # CHECK-NEXT: completion
        # CHECK-NEXT: y Int
    Styled<Look{1, left, 3, true, "b"}, Int>>
    #              ^ completion
    # CHECK-NEXT: completion
    # CHECK-NEXT: left Side
    # CHECK-NEXT: right Side
    # CHECK-NOT: {{.}}

#--- written.rl
enum Side:
    left
    right

cls Look:
    Int width
    Side side

cls<Look L, T> Styled:
    T child

cls Board:
    Int score

# what is not finished leads to an error, and what the fields are is known still
# CHECK: error
map kinds:
    Board -> Styled<Look{width: 3, }, Int>
    #                              ^ completion
    # CHECK: completion
    # CHECK-NEXT: side Side
    # CHECK-NOT: {{.}}

#--- unclosed.rl
enum Side:
    left
    right

cls Look:
    Int width
    Side side

cls<Look L, T> Styled:
    T child

# CHECK: error
using A = Styled<Look{side: 
#                           ^ completion
# CHECK: completion
# CHECK-NEXT: left Side
# CHECK-NEXT: right Side
# CHECK-NOT: {{.}}

#--- interface.rl
import ui.scene

cls Game:
    Int score

map to_scene:
    # CHECK: error
    Game -> Boxed<Area{padding: 15, color: }, Field<Game.score>>
    #                               ^ completion
    # CHECK: completion
    # CHECK-NEXT: width
    # CHECK-NEXT: height
    # CHECK-NEXT: radius
    # CHECK-NEXT: color
    # CHECK-NEXT: border
    # CHECK-NEXT: centered
    # CHECK-NEXT: fade
    # CHECK-NEXT: shadow
    #                                      ^ completion
    # CHECK-NEXT: completion
    # CHECK-NEXT: none
    # CHECK: yellow
    # CHECK: Rgb
    # CHECK-NOT: {{.}}
