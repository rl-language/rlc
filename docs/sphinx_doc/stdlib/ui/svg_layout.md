# ui.svg_layout

Pixel layout recorded during the typed scene traversal. Nodes are in paint
order. Children keep local coordinates until serialization.

```rlc
import ui.svg_layout
```

It also imports [`ui.scene`](../ui/scene.md), [`math.numeric`](../math/numeric.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/svg_layout.rl)

## SvgStyle

```rlc
cls SvgStyle:
    Int square
    Int font
    Int gap
    String ink
```

## SvgNode

```rlc
cls SvgNode:
    StringLiteral role
    Int parent
    Int end_index
    Int x
    Int y
    Int w
    Int h
    Int columns
    Int cell_w
    Int cell_h
    Int line_width
    Int radius
    String fill
    String stroke
    String label
    Int font
    String ink
    String click_label
    String secondary_label
    Int click
    Int secondary
    Bool selected
```

## SvgLayout

```rlc
cls SvgLayout:
    Bool active
    SvgStyle style
    Vector<SvgNode> nodes
    Int current
    Int last
```

### Methods of SvgLayout

```rlc
fun init()
fun start()
fun begin(StringLiteral role)
fun finish()
fun text(String label, Bool button)
```

## Functions

```rlc
fun svg_color(Color color, String fallback) -> String
fun svg_size(Size value, Int inherited) -> Int
```
