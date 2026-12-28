# ui.pending_events

Which widget takes the clicks of a rule of `simulation_events`. The generator
and `ui.show` both follow this, so that they agree.

The events of a value wait until a widget inside of it is `Clickable`. That
widget takes all of those that wait.

```rlc
import ui.pending_events
```

It also imports [`ui.drawable`](../ui/drawable.md), [`ui.event`](../ui/event.md).

[Source](https://github.com/rl-language/rlc/blob/master/stdlib/ui/pending_events.rl)

## PendingEvents

```rlc
cls<E, Older...> PendingEvents:
    E newest
    Older previous...
```

The first field is the newest rule of simulation_events. Older rules follow
it in reverse order.

## Functions

```rlc
fun pending_events(type V, type P) -> type
fun child_events(type K, type P) -> type
```
