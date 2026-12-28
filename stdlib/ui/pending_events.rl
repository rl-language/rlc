# Which widget takes the clicks of a rule of `simulation_events`. The generator
# and `ui.show` both follow this, so that they agree.
#
# The events of a value wait until a widget inside of it is `Clickable`. That
# widget takes all of those that wait.

import ui.drawable
import ui.event

# The first field is the newest rule of simulation_events. Older rules follow
# it in reverse order.
cls<E, Older...> PendingEvents:
    E newest
    Older previous...

fun pending_events(type V, type P) -> type:
    if simulation_events(V) is Events<>:
        return P
    return PendingEvents<simulation_events(V), field_types(P)...>

fun child_events(type K, type P) -> type:
    if K is Clickable:
        return Events<>
    return P
