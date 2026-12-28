# ui.svg

SVG snapshots of interpreted scenes. Geometry uses the Canvas default theme
and estimates text width without requiring a system font in the interpreter.

```rlc
import ui.svg
```

It also imports [`ui.text`](../ui/text.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/svg.rl)

## Functions

```rlc
fun svg_escape(String value) -> String
fun svg_attr(String out, StringLiteral key, Int n)
fun svg_node(String out, SvgNode node)
fun svg_document(SvgLayout layout) -> String
```

```rlc
fun<G> render_svg(G game, TextView view) -> String
fun<G> render_svg(G game) -> String
```

Capture one frame. Keep the view to dispatch its data-click IDs with click_ui.
