"""Dispatch generated handlers against the current game, including after reset."""
from dataclasses import dataclass
from typing import Optional

from .nodes import Node


def validate_callbacks(module, callbacks):
    """Check all functions, including handlers in currently empty collections."""
    for name, count in callbacks:
        signature = [None, module.Game, *([int] * count)]
        if not any(module.signatures[f] == signature for f in module.wrappers.get(name, ())):
            raise ValueError(f"expected a void UI callback {name}(Game{', Int' * count})")


@dataclass(frozen=True)
class Click:
    button: int
    name: str
    args: tuple
    # One entry per action field. None here identifies a function callback.
    bounds: Optional[tuple] = None

    def dispatch(self, state):
        if state.is_done():
            return False
        module = state.module
        if self.bounds is None:
            args = (state.state, *self.args)
            precondition = getattr(module, "can_" + self.name, None)
            if precondition is not None and not precondition(*args):
                return False
            getattr(module, self.name)(*args)
        else:
            action = getattr(module, self.name)()
            if len(action._fields_) != len(self.args) or len(self.args) != len(self.bounds):
                raise ValueError(f"wrong argument count for {self.name}")
            for (field, _), value, limit in zip(action._fields_, self.args, self.bounds):
                if limit is None:
                    setattr(action, field, value)
                else:
                    if not limit[0] <= value < limit[1]:
                        return False
                    getattr(action, field).value = value
            if not state.can_apply(action):
                return False
            state.step(action)
        return True


class Interactive(Node):
    def __init__(self, child, *handlers):
        self.child = child
        self.handlers = {handler.button: handler for handler in handlers}
        if len(self.handlers) != len(handlers):
            raise ValueError("duplicate event for the same mouse button")

    def measure(self, value, ctx):
        return self.child.measure(value, ctx)

    def place(self, rect):
        super().place(rect)
        self.child.place(rect)

    def draw(self, surface, value, ctx):
        # Record actual draw order, including overlaid pieces and dynamic lists.
        ctx.targets.append((self.rect, self.handlers))
        self.child.draw(surface, value, ctx)


def dispatch(ctx, state, event):
    for rect, handlers in reversed(ctx.targets):
        if rect.collidepoint(event.pos) and event.button in handlers:
            return handlers[event.button].dispatch(state)
    return False
