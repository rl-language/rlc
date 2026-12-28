# ui.svg_entry

An interpreted session for a parameterless play() action.

```rlc
import ui.svg_entry
```

It also imports [`ui.svg`](../ui/svg.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/svg_entry.rl)

## interact_svg

```rlc
act interact_svg() -> SvgSession:
    act click(Int id) { id >= 0, id < view.count }
```

## Functions

```rlc
fun preview_svg() -> String
```

Export the opening frame with --interpret=preview_svg.
