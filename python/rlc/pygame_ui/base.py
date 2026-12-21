"""The base classes of the widgets that stdlib/ui/python_classes.rl writes.

The generated module declares one class for each distinct widget of the
scene of a game. Those classes say what they show: their children and the
fields each child receives, the text of a label, the faces of a cell, and
which action a click builds. This module only provides what does not depend
on the game: building the children, the geometry of the layouts, drawing,
and delivering clicks.

Every widget is built with indices, the positions of the elements of the
enclosing collections, outermost first. A widget measures the value its
parent gives it, is placed in a rectangle and draws the value.
"""
import ctypes
from dataclasses import dataclass, replace
from operator import attrgetter

import pygame


@dataclass
class Theme:
    font_size: int = 28
    text: tuple = (20, 20, 20)
    background: tuple = (250, 250, 250)
    cell: tuple = (220, 220, 220)
    cell_size: int = 64
    gap: int = 6
    padding: int = 8
    active: tuple = (0, 125, 96)
    secondary: tuple = (102, 55, 180)
    hover: tuple = (0, 156, 234)


class Context:
    """The theme of a frame, and the clickable widgets drawn in it."""

    def __init__(self, theme, state=None):
        self.theme = theme
        self.state = state
        self.targets = []
        self.font = pygame.font.Font(None, theme.font_size)
        self.styles = {}

    def restyled(self, sizes):
        """A context with other sizes, sharing the targets and the state."""
        key = tuple(sorted(sizes.items()))
        if key not in self.styles:
            self.styles[key] = Context(replace(self.theme, **sizes))
        styled = self.styles[key]
        styled.state, styled.targets = self.state, self.targets
        return styled

    def render(self, text):
        return self.font.render(text, True, self.theme.text)


# ---- reading values of the game


def as_text(value):
    """The text of a value of the game, reading RLC strings as the wrapper
    exposes them."""
    if isinstance(value, ctypes._SimpleCData):
        value = value.value
    if type(value).__name__ == "String":
        data = ctypes.cast(value.get(0), ctypes.c_char_p).value
        return data.decode("utf-8") if data else ""
    return str(value)


def as_number(value):
    """A number of the game, as an int, reading bounded ints by their value."""
    return int(getattr(value, "value", value))


def items(collection):
    """The elements of an array, or of a vector of the game, which has size
    and get methods."""
    if hasattr(collection, "size") and hasattr(collection, "get"):
        found = (collection.get(i) for i in range(collection.size()))
        return [getattr(item, "contents", item) for item in found]
    return list(collection)


def same(value):
    return value


def reader(access):
    """Reads the fields access names, as "turn_count.value", from a value."""
    return attrgetter(access) if access else same


def callback(state, name, *args):
    """A call of the function name of the game, or None when its
    precondition, if it has one, does not hold."""
    module = state.module
    precondition = getattr(module, "can_" + name, None)
    if precondition is not None and not precondition(state.state, *args):
        return None
    return lambda: getattr(module, name)(state.state, *args)


# ---- widgets


class Node:
    """A widget. A clickable one lists its mouse buttons in buttons and
    builds what a click does in action."""

    buttons = ()
    rect = pygame.Rect(0, 0, 0, 0)

    def __init__(self, indices):
        self.indices = indices

    def measure(self, value, ctx):
        return (0, 0)

    def place(self, rect):
        self.rect = pygame.Rect(rect)

    def draw(self, surface, value, ctx):
        pass

    def action(self, state, button):
        """An action to apply, a function to call, or None."""
        return None


class Label(Node):
    """Text: the value, or what the subclass computes from it in text."""

    def text(self, value):
        return as_text(value)

    def measure(self, value, ctx):
        return ctx.font.size(self.text(value))

    def draw(self, surface, value, ctx):
        image = ctx.render(self.text(value))
        surface.blit(image, image.get_rect(midleft=self.rect.midleft))


class Caption(Label):
    """A fixed text."""

    def __init__(self, title):
        super().__init__(())
        self.title = title

    def text(self, value):
        return self.title


class EnumLabel(Label):
    """The name of the member of an enum, from names."""

    names = []

    def text(self, value):
        return self.names[as_number(value)]


class Cell(Node):
    """A square showing the (text, color) pair of faces at the value minus
    first, where color is a pygame color name, an (r, g, b) tuple or None
    for the theme."""

    faces = []
    first = 0

    def face(self, value):
        return self.faces[as_number(value) - self.first]

    def measure(self, value, ctx):
        return (ctx.theme.cell_size, ctx.theme.cell_size)

    def draw(self, surface, value, ctx):
        text, color = self.face(value)
        surface.fill(pygame.Color(color) if color else ctx.theme.cell, self.rect)
        image = ctx.render(text)
        surface.blit(image, image.get_rect(center=self.rect.center))


class Button(Node):
    """The caption title in a padded rectangle."""

    def measure(self, value, ctx):
        return tuple(n + 2 * ctx.theme.padding for n in ctx.font.size(self.title))

    def draw(self, surface, value, ctx):
        pygame.draw.rect(surface, ctx.theme.cell, self.rect, border_radius=4)
        image = ctx.render(self.title)
        surface.blit(image, image.get_rect(center=self.rect.center))


# ---- layouts: a layout shows (child, value of the child) pairs that parts
# returns, and decides where each child goes


class Layout(Node):
    def measure(self, value, ctx):
        self.gap = ctx.theme.gap
        self.shown = self.parts(value)
        self.sizes = [child.measure(part, ctx) for child, part in self.shown]
        return self.arrange()

    def draw(self, surface, value, ctx):
        for child, part in self.shown:
            draw_child(child, surface, part, ctx)


class Container(Layout):
    """The children the subclass lists in children as (attribute, class,
    fields) triples, each showing the fields of the value."""

    children = []

    def __init__(self, indices):
        super().__init__(indices)
        self.nodes = []
        for attribute, make, access in self.children:
            node = make(indices)
            setattr(self, attribute, node)
            self.nodes.append((node, reader(access)))

    def parts(self, value):
        return [(node, read(value)) for node, read in self.nodes]


class Column(Container):
    axis = 1

    def arrange(self):
        a = self.axis
        main = sum(size[a] for size in self.sizes) + self.gap * max(0, len(self.sizes) - 1)
        cross = max((size[1 - a] for size in self.sizes), default=0)
        return (main, cross) if a == 0 else (cross, main)

    def place(self, rect):
        super().place(rect)
        position = list(self.rect.topleft)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(pygame.Rect(position, size))
            position[self.axis] += size[self.axis] + self.gap


class Row(Column):
    axis = 0


class Titled(Row):
    """The fixed text title before child, a (class, fields) pair."""

    title = ""
    child = None

    def __init__(self, indices):
        make, access = self.child
        self.children = [("caption", lambda _: Caption(self.title), ""), ("content", make, access)]
        super().__init__(indices)


class Layers(Container):
    """Children over each other from the top left corner, the first at the
    bottom."""

    def arrange(self):
        return tuple(max((size[a] for size in self.sizes), default=0) for a in (0, 1))

    def place(self, rect):
        super().place(rect)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(pygame.Rect(self.rect.topleft, size))


class Styled(Layers):
    """The children drawn with the sizes of the theme in style replaced."""

    style = {}

    def measure(self, value, ctx):
        return super().measure(value, ctx.restyled(self.style))

    def draw(self, surface, value, ctx):
        super().draw(surface, value, ctx.restyled(self.style))


class Root(Layers):
    """The whole game: child is a (class, fields) pair."""

    def __init__(self):
        self.children = [("game",) + tuple(self.child)]
        super().__init__(())


class Grid(Layout):
    """The count elements of an array in rows of columns, each shown by
    item, a (class, fields) pair, and as large as the largest."""

    columns = 1
    count = 0
    item = None

    def __init__(self, indices):
        super().__init__(indices)
        make, access = self.item
        self.items = [make(indices + (i,)) for i in range(self.count)]
        self.read = reader(access)

    def parts(self, value):
        return [(node, self.read(value[i])) for i, node in enumerate(self.items)]

    def arrange(self):
        self.cell = tuple(max((size[a] for size in self.sizes), default=0) for a in (0, 1))
        rows = -(-len(self.sizes) // self.columns)
        return tuple(max(0, n * extent + self.gap * (n - 1))
                     for n, extent in zip((self.columns, rows), self.cell))

    def place(self, rect):
        super().place(rect)
        w, h = self.cell
        for i, (child, _) in enumerate(self.shown):
            row, column = divmod(i, self.columns)
            child.place((self.rect.x + column * (w + self.gap),
                         self.rect.y + row * (h + self.gap), w, h))


class Elements:
    """The elements of a vector or an array, each shown by item, a
    (class, fields) pair, created as the collection grows."""

    item = None

    def __init__(self, indices):
        super().__init__(indices)
        self.items = []
        self.read = reader(self.item[1])

    def parts(self, value):
        elements = items(value)
        while len(self.items) < len(elements):
            self.items.append(self.item[0](self.indices + (len(self.items),)))
        return [(node, self.read(element)) for node, element in zip(self.items, elements)]


class List(Elements, Column):
    """The elements one under the other."""


class Scatter(Elements, Layout):
    """The elements on the squares of a grid of cells of the theme, at the
    column and row their fields x and y hold. It takes no space, so that in
    Layers the elements appear over a grid."""

    x = y = ""

    def measure(self, value, ctx):
        super().measure(value, ctx)
        self.pitch = ctx.theme.cell_size + ctx.theme.gap
        self.side = ctx.theme.cell_size
        self.at = [(as_number(getattr(e, self.x)), as_number(getattr(e, self.y)))
                   for e in items(value)]
        return (0, 0)

    def arrange(self):
        return (0, 0)

    def place(self, rect):
        super().place(rect)
        for (child, _), (column, row) in zip(self.shown, self.at):
            child.place((self.rect.x + column * self.pitch,
                         self.rect.y + row * self.pitch, self.side, self.side))


# ---- clicks


def draw_child(child, surface, value, ctx):
    """Draws child, then marks it if a click on it is legal now."""
    child.draw(surface, value, ctx)
    if not child.buttons:
        return
    ctx.targets.append(child)
    if ctx.state is None:
        return
    enabled = {b for b in child.buttons if prepare(ctx.state, child, b) is not None}
    if not enabled and isinstance(child, Button):
        shade = pygame.Surface(child.rect.size)
        shade.fill(ctx.theme.background)
        shade.set_alpha(165)
        surface.blit(shade, child.rect)
    if 1 in enabled:
        pygame.draw.rect(surface, ctx.theme.active, child.rect, 2, border_radius=3)
    if 3 in enabled:
        # Keep the second cue visible when both buttons are legal.
        pygame.draw.rect(surface, ctx.theme.secondary, child.rect.inflate(-4, -4),
                         2, border_radius=2)


def prepare(state, node, button):
    """What clicking node with button would do now, or None when it is not
    legal."""
    if state.is_done():
        return None
    effect = node.action(state, button)
    if effect is None or callable(effect):
        return effect
    return effect if state.can_apply(effect) else None


def hit(ctx, pos, button, state):
    """The topmost widget under pos where a click with button is legal now,
    with what the click would do, so that a unit standing on a square does
    not hide the moves of the square."""
    for node in reversed(ctx.targets):
        if node.rect.collidepoint(pos) and button in node.buttons:
            effect = prepare(state, node, button)
            if effect is not None:
                return node, effect
    return None, None


def dispatch(ctx, state, event):
    """Applies the click of event on the widgets of the last frame. Returns
    whether something happened."""
    node, effect = hit(ctx, event.pos, event.button, state)
    if effect is None:
        return False
    if callable(effect):
        effect()
    else:
        state.step(effect)
    return True


def hover(surface, ctx, pos):
    for button in (1, 3):
        node, effect = hit(ctx, pos, button, ctx.state)
        if node is not None:
            pygame.draw.rect(surface, ctx.theme.hover, node.rect, 3, border_radius=3)
            return True
    return False


# ---- frames


def window_size(root, value, ctx):
    pad = ctx.theme.padding
    width, height = root.measure(value, ctx)
    return (max(1, width + 2 * pad), max(1, height + 2 * pad))


def draw(surface, root, value, ctx, state=None):
    """Lays root out for value inside the padding of surface and draws it."""
    pad = ctx.theme.padding
    root.place(pygame.Rect((pad, pad), root.measure(value, ctx)))
    ctx.state = state
    ctx.targets.clear()
    surface.fill(ctx.theme.background)
    root.draw(surface, value, ctx)


def run(root, state, step=None, title="rlc", theme=None, fps=30, frames=None):
    """Shows state until the window is closed or, when given, for frames
    frames, calling step before each frame without a move."""
    theme = theme or Theme()
    pygame.display.init()
    pygame.font.init()
    try:
        ctx = Context(theme)
        surface = pygame.display.set_mode(window_size(root, state.state, ctx))
        pygame.display.set_caption(title)
        clock = pygame.time.Clock()
        draw(surface, root, state.state, ctx, state)
        count = 0
        while frames is None or count < frames:
            events = pygame.event.get()
            if any(event.type == pygame.QUIT for event in events):
                break
            moved = any(dispatch(ctx, state, event)
                        for event in events if event.type == pygame.MOUSEBUTTONDOWN)
            if step and not moved:
                step()
            wanted = window_size(root, state.state, ctx)
            if wanted != surface.get_size():
                surface = pygame.display.set_mode(wanted)
            draw(surface, root, state.state, ctx, state)
            if pygame.mouse.get_focused():
                hover(surface, ctx, pygame.mouse.get_pos())
            pygame.display.flip()
            clock.tick(fps)
            count += 1
        return surface.copy()
    finally:
        pygame.quit()
