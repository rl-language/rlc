# ui.access_entry

An interpreted session for a parameterless play() action.

```rlc
import ui.access_entry
```

It also imports [`ui.text`](../ui/text.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/access_entry.rl)

## interact_ui

```rlc
act interact_ui() -> TextSession:
    act click(Int id) { id >= 0, id < view.count }
```
