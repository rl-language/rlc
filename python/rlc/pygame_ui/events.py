"""Dispatch generated handlers against the current game, including after reset."""
from dataclasses import dataclass, replace
from typing import Optional

import pygame

from .nodes import Button, Node, as_number


def validate_callbacks(module, callbacks):
    """Check all functions, including handlers in currently empty collections."""
    for name, count in callbacks:
        signature = [None, module.Game, *([int] * count)]
        if not any(module.signatures[f] == signature for f in module.wrappers.get(name, ())):
            raise ValueError(f"expected a void UI callback {name}(Game{', Int' * count})")


@dataclass(frozen=True)
class ReadField:
    position: int
    name: str

    def read(self, elements, indices=()):
        return as_number(getattr(elements[self.position], self.name))


@dataclass(frozen=True)
class ReadIndex:
    position: int

    def read(self, elements, indices):
        return indices[self.position]


@dataclass(frozen=True)
class Binding:
    terms: tuple

    def read(self, elements, indices=()):
        return sum(t.read(elements, indices) if isinstance(t, (ReadField, ReadIndex)) else t for t in self.terms)


@dataclass(frozen=True)
class Click:
    button: int
    name: str
    args: tuple
    # One entry per action field. None here identifies a function callback.
    bounds: Optional[tuple] = None

    def bind(self, elements, indices=()):
        if not any(isinstance(arg, Binding) for arg in self.args):
            return self
        args = tuple(arg.read(elements, indices) if isinstance(arg, Binding) else arg
                     for arg in self.args)
        return replace(self, args=args)

    def _prepare(self, state):
        """Return a legal action or callback without applying it."""
        if state.is_done():
            return None
        module = state.module
        if self.bounds is None:
            precondition = getattr(module, "can_" + self.name, None)
            if precondition is not None and not precondition(state.state, *self.args):
                return None
            return getattr(module, self.name)
        action = getattr(module, self.name)()
        if len(action._fields_) != len(self.args) or len(self.args) != len(self.bounds):
            raise ValueError(f"wrong argument count for {self.name}")
        for (field, _), value, limit in zip(action._fields_, self.args, self.bounds):
            if limit is None:
                setattr(action, field, value)
            else:
                if not limit[0] <= value < limit[1]:
                    return None
                getattr(action, field).value = value
        if not state.can_apply(action):
            return None
        return action

    def enabled(self, state):
        return self._prepare(state) is not None

    def dispatch(self, state):
        action = self._prepare(state)
        if action is None:
            return False
        if self.bounds is None:
            action(state.state, *self.args)
        else:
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
        handlers = {button: handler.bind(ctx.elements, ctx.path_indices)
                    for button, handler in self.handlers.items()}
        ctx.targets.append((self.rect, handlers))
        self.child.draw(surface, value, ctx)
        if ctx.state is None:
            return
        enabled = {button for button, handler in handlers.items()
                   if handler.enabled(ctx.state)}
        if not enabled and isinstance(self.child, Button):
            shade = pygame.Surface(self.rect.size)
            shade.fill(ctx.theme.background)
            shade.set_alpha(165)
            surface.blit(shade, self.rect)
        if 1 in enabled:
            pygame.draw.rect(surface, ctx.theme.active, self.rect, 2, border_radius=3)
        if 3 in enabled:
            # Keep the second cue visible when both buttons are legal.
            pygame.draw.rect(surface, ctx.theme.secondary, self.rect.inflate(-4, -4),
                             2, border_radius=2)


def hit(ctx, pos, button):
    for rect, handlers in reversed(ctx.targets):
        if rect.collidepoint(pos) and button in handlers:
            return rect, handlers[button]
    return None


def hover(surface, ctx, pos):
    for button in (1, 3):
        target = hit(ctx, pos, button)
        if target and target[1].enabled(ctx.state):
            pygame.draw.rect(surface, ctx.theme.hover, target[0], 3, border_radius=3)
            return True
    return False


def dispatch(ctx, state, event):
    target = hit(ctx, event.pos, event.button)
    return target is not None and target[1].dispatch(state)
