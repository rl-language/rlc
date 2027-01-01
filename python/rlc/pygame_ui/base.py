"""The base classes of the widgets that stdlib/ui/interface.rl writes.

The generated module declares one class for each distinct widget of the
scene of a game. Those classes say what they show: their children and the
fields each child receives, the text of a label, the color of a square, and
which action a click builds. This module only provides what does not depend
on the game: building the children, the geometry of the layouts, drawing,
and delivering clicks.

Every widget is built with indices, the positions of the elements of the
enclosing collections, outermost first. A widget measures the value its
parent gives it, is placed in a rectangle and draws the value.
"""
import ctypes
import os
import random
import time
import sys
from dataclasses import dataclass, replace
from functools import lru_cache
from itertools import product
from keyword import iskeyword
from math import ceil, exp, floor, hypot, log
from operator import attrgetter

import pygame

from ..game_types import game_types


@dataclass
class Theme:
    font_size: int = 28
    text: tuple = (20, 20, 20)
    background: tuple = (250, 250, 250)
    cell: tuple = (220, 220, 220)
    square_size: int = 64
    gap: int = 6
    padding: int = 8
    active: tuple = (0, 125, 96)
    secondary: tuple = (102, 55, 180)
    hover: tuple = (0, 156, 234)
    selected: tuple = (235, 140, 20)
    # the color that the Tinted around a widget gives
    tint: object = None
    # the background of buttons, None for that of the cells, the color at its
    # bottom, None for the same, how round they are and how far their shadow goes
    button: object = None
    button_fade: object = None
    button_radius: int = 4
    button_shadow: int = 0
    # a font file, or names of fonts of the computer, and otherwise that of
    # pygame
    font_name: str = ""
    bold: bool = False


def load_font(theme, assets="."):
    """The font of theme. A face with a dot is a file in assets, and others
    are fonts of the computer. One that is missing is that of pygame."""
    face = theme.font_name
    path = os.path.join(assets, face) if "." in face else face and pygame.font.match_font(face)
    font = None
    if path:
        try:
            # at the same size the font of pygame is smaller than others
            font = pygame.font.Font(path, round(theme.font_size * 0.7))
        except (OSError, pygame.error):
            pass
    font = font or pygame.font.Font(None, theme.font_size)
    font.set_bold(theme.bold)
    return font


# ---- parts that are larger or smaller


class Frame:
    """Where the pixels of a Scaled or a Viewport are in the window: the pixel
    (a, b) is at (x + a * scale, y + b * scale), and shows only inside
    clip."""

    def __init__(self, x, y, scale, clip):
        self.x, self.y, self.scale, self.clip = x, y, scale, clip

    def local(self, pos):
        """The pixel of the frame at pos in the window."""
        return ((pos[0] - self.x) / self.scale, (pos[1] - self.y) / self.scale)

    def place(self, pos):
        """Where a pixel of the frame is in the window."""
        return (round(self.x + pos[0] * self.scale), round(self.y + pos[1] * self.scale))

    def whole(self, rect):
        """Where rect is in the window, also what is cut off."""
        x, y, w, h = rect
        left, top = self.place((x, y))
        right, low = self.place((x + w, y + h))
        return pygame.Rect(left, top, right - left, low - top)

    def outside(self, rect):
        """Where rect is in the window, without what is cut off."""
        return self.whole(rect) if self.clip is None else self.whole(rect).clip(self.clip)

    def length(self, n):
        """How long n pixels are in the window, at least one unless none."""
        return n and max(1, round(n * self.scale))


class Zoomed:
    """What the widgets in frame draw on instead of surface. What draws a shape
    or a text makes it in its new size, so that nothing gets blurred."""

    def __init__(self, surface, frame):
        self.surface, self.frame = surface, frame


# ---- smooth shapes, which pygame draws with hard edges

SMOOTH = 4


def draw_circle(radius, width, color):
    # the large ones have smooth edges with fewer pixels
    smooth = SMOOTH if radius <= 256 else 2
    n = 2 * radius * smooth
    large = pygame.Surface((n, n), pygame.SRCALPHA, 32)
    large.fill(color[:3] + (0,))
    pygame.draw.circle(large, color, (n // 2, n // 2), n // 2, width * smooth)
    return pygame.transform.smoothscale(large, (2 * radius, 2 * radius))


small_circle, large_circle = lru_cache(maxsize=512)(draw_circle), lru_cache(maxsize=4)(draw_circle)


def circle_image(radius, width, color):
    """A circle whose line is width pixels wide, or a filled one."""
    return (small_circle if radius <= 256 else large_circle)(radius, width, color)


def circle(surface, color, center, radius, width=0):
    if isinstance(surface, Zoomed):
        frame, surface = surface.frame, surface.surface
        center, radius, width = frame.place(center), frame.length(radius), frame.length(width)
    if radius > 0:
        image = circle_image(int(radius), int(width), tuple(pygame.Color(color)))
        surface.blit(image, (center[0] - int(radius), center[1] - int(radius)))


def see_through(surface, color, rect, paint):
    """Draws what paint does with a layer, an opaque color and a rectangle, in
    a color that is not opaque, which pygame would not mix with what is
    behind."""
    rect = pygame.Rect(rect)
    layer = pygame.Surface(rect.size, pygame.SRCALPHA, 32)
    paint(layer, tuple(color[:3]) + (255,), layer.get_rect())
    layer.set_alpha(color[3])
    surface.blit(layer, rect)


def rounded(surface, color, rect, radius, width=0):
    """A rectangle with round corners, whose line is width pixels wide, or a
    filled one."""
    if isinstance(surface, Zoomed):
        frame, surface = surface.frame, surface.surface
        rect, radius, width = frame.whole(rect), frame.length(radius), frame.length(width)
    color = tuple(pygame.Color(color))
    if color[3] != 255:
        see_through(surface, color, rect, lambda layer, solid, inside: rounded(layer, solid, inside, radius, width))
        return
    x, y, w, h = pygame.Rect(rect)
    r = min(radius, w // 2, h // 2)
    if width and r < width:
        pygame.draw.rect(surface, color, rect, width)
        return
    if width:
        for side in ((x + r, y, w - 2 * r, width), (x + r, y + h - width, w - 2 * r, width),
                     (x, y + r, width, h - 2 * r), (x + w - width, y + r, width, h - 2 * r)):
            surface.fill(color, side)
    else:
        surface.fill(color, (x + r, y, w - 2 * r, h))
        surface.fill(color, (x, y + r, r, h - 2 * r))
        surface.fill(color, (x + w - r, y + r, r, h - 2 * r))
    if r > 0:
        image = circle_image(r, width, color)
        for right in (0, 1):
            for low in (0, 1):
                surface.blit(image, (x + right * (w - r), y + low * (h - r)), (right * r, low * r, r, r))


def draw_box(size, radius, color, fade, shadow):
    w, h = size
    shape = pygame.Surface(size, pygame.SRCALPHA, 32)
    rounded(shape, (255, 255, 255), shape.get_rect(), radius)
    image = pygame.Surface((w + 2 * shadow, h + 2 * shadow), pygame.SRCALPHA, 32)
    if shadow:
        dark = shape.copy()
        dark.fill((0, 0, 0, 115 * color[3] // 255), special_flags=pygame.BLEND_RGBA_MULT)
        image.blit(dark, (shadow, shadow))
        # smaller and larger again is a blur
        full, less = image.get_size(), max(1, shadow / 2)
        image = pygame.transform.smoothscale(image, [max(1, round(n / less)) for n in full])
        image = pygame.transform.smoothscale(image, full)
    colors = pygame.Surface(size, pygame.SRCALPHA, 32)
    for y in range(h):
        far = y / max(1, h - 1)
        colors.fill(tuple(round(a + (b - a) * far) for a, b in zip(color, fade)), (0, y, w, 1))
    colors.blit(shape, (0, 0), special_flags=pygame.BLEND_RGBA_MULT)
    if not shadow:
        return colors
    whole = pygame.Surface(image.get_size(), pygame.SRCALPHA, 32)
    whole.blit(image, (0, shadow // 3))
    whole.blit(colors, (shadow, shadow))
    return whole


small_box, large_box = lru_cache(maxsize=512)(draw_box), lru_cache(maxsize=4)(draw_box)


def box_image(size, radius, color, fade, shadow):
    """A rectangle of size pixels with color at the top and fade at the bottom,
    over a shadow, with shadow pixels more on each side."""
    return (small_box if size[0] * size[1] <= 250000 else large_box)(size, radius, color, fade, shadow)


def fill_box(surface, color, rect, radius, fade=None, shadow=0):
    """Fills a rectangle with color at the top, and fade at the bottom unless
    it is None, over a shadow that reaches shadow pixels around it."""
    if fade is None and not shadow:
        rounded(surface, color, rect, radius)
        return
    if isinstance(surface, Zoomed):
        frame, surface = surface.frame, surface.surface
        rect, radius, shadow = frame.whole(rect), frame.length(radius), frame.length(shadow)
    rect = pygame.Rect(rect)
    color = tuple(pygame.Color(color))
    fade = color if fade is None else tuple(pygame.Color(fade))
    surface.blit(box_image(rect.size, radius, color, fade, shadow), (rect.x - shadow, rect.y - shadow))


def fill_button(surface, node, ctx):
    """Fills the background of the button node."""
    theme = ctx.theme
    node.corner = theme.button_radius
    fill_box(surface, theme.button or theme.cell, node.rect, theme.button_radius, theme.button_fade, theme.button_shadow)


class Pictures:
    """The pictures of a game, read once from the directory assets."""

    def __init__(self, assets="."):
        self.assets = assets
        self.scaled = {}
        self.originals = {}

    def get(self, file, size):
        """The picture in file scaled to size, or None when there is none."""
        key = (file, size)
        if key not in self.scaled:
            self.scaled[key] = self.load(file, size)
        return self.scaled[key]

    def load(self, file, size):
        picture = self.original(file)
        return picture and pygame.transform.smoothscale(picture, size)

    def original(self, file):
        """The picture in file, or None when there is none."""
        if file not in self.originals:
            self.originals[file] = self.read(file)
        return self.originals[file]

    def read(self, file):
        try:
            image = pygame.image.load(os.path.join(self.assets, file))
        except (OSError, pygame.error):
            return None
        # smoothscale only takes pictures without a palette
        picture = pygame.Surface(image.get_size(), pygame.SRCALPHA, 32)
        picture.blit(image, (0, 0))
        return picture


def show_part(surface, picture, rect):
    """Draws the part of a picture that shows on surface when the whole is at
    rect, which can be a lot larger."""
    seen = rect.clip(surface.get_clip())
    if not seen.w or not seen.h:
        return
    # the pixels of the picture that show, and where those are
    source, to = [], []
    for a in (0, 1):
        full, each = picture.get_size()[a], rect.size[a] / picture.get_size()[a]
        first = max(0, floor((seen.topleft[a] - rect.topleft[a]) / each) - 1)
        last = min(full, ceil((seen.bottomright[a] - rect.topleft[a]) / each) + 1)
        start = round(rect.topleft[a] + first * each)
        source.append((first, last - first))
        to.append((start, max(1, round(rect.topleft[a] + last * each) - start)))
    part = picture.subsurface((source[0][0], source[1][0], source[0][1], source[1][1]))
    surface.blit(pygame.transform.smoothscale(part, (to[0][1], to[1][1])), (to[0][0], to[1][0]))


# what a color is when it is that of the Tinted around the widget
TINT = "tint"


class Clock:
    """How far the animation that is being measured is."""

    # in milliseconds, since it started or since its Delayed ended
    elapsed = 0
    # from 0 to 1000, in the Lasts around what is measured
    progress = 0
    # whether something in it is still to be shown
    running = False
    # whether a Glides moves its elements, or shows them where they are now
    moving = True

    def now(self):
        return int(time.monotonic() * 1000)


class Context:
    """The theme of a frame, and the clickable widgets drawn in it.

    viewer is the player who looks at the game, who does not see what only
    other players know. It is None for someone who only sees what everyone
    knows, and "all" for someone who sees everything."""

    def __init__(self, theme, state=None, viewer=None, pictures=None):
        self.theme = theme
        self.state = state
        self.viewer = viewer
        self.pictures = pictures or Pictures()
        self.targets = []
        self.inspectable = None
        # the Tooltips of the frame, with the value and the context of each
        self.tooltips = {}
        # the WithTooltips of the frame, the topmost last, with the value and
        # the context of what each shows beside the mouse
        self.hints = []
        # where the one under the mouse is, or None
        self.over = None
        # the Viewports of the frame, the topmost last
        self.views = []
        # the InputBlockings of the frame, the topmost last
        self.blockers = []
        # the Frame of the Scaled or the Viewport that is being drawn
        self.frame = None
        # what the mouse is over, as (name, value) of its OnHover, and since
        # when, in seconds
        self.pointed = None
        self.since = 0.0
        self.tooltip_delay = 0.3
        # the Animations of the frame
        self.animations = []
        self.clock = Clock()
        # whether what can be clicked now is marked
        self.marks = True
        self.font = load_font(theme, self.pictures.assets)
        # most texts are the same in the next frame, and to measure or draw
        # one takes longer than anything else about it
        self.text_size = lru_cache(maxsize=4096)(self.font.size)
        self.render = lru_cache(maxsize=512)(self.draw_text)
        # the same font for what is drawn larger or smaller, by its size
        self.fonts = {}
        self.styles = {}

    def look(self, state):
        """Says to state who looks, for the functions of the game that take
        the viewer: a player, -1 for nobody, or -2 for "all"."""
        self.state = state
        if state is not None:
            state.viewer = {None: -1, "all": -2}.get(self.viewer, self.viewer)

    def restyled(self, sizes):
        """A context with other sizes, sharing the targets and the state."""
        sizes = {name: (self.theme.tint or getattr(self.theme, name)) if value == TINT else value
                 for name, value in sizes.items()}
        key = tuple(sorted(sizes.items()))
        if key not in self.styles:
            self.styles[key] = Context(replace(self.theme, **sizes), pictures=self.pictures)
        styled = self.styles[key]
        styled.state, styled.targets, styled.viewer = self.state, self.targets, self.viewer
        styled.inspectable = self.inspectable
        styled.marks, styled.tooltips = self.marks, self.tooltips
        styled.hints, styled.views, styled.blockers = self.hints, self.views, self.blockers
        styled.frame = self.frame
        styled.animations, styled.clock = self.animations, self.clock
        return styled

    def paint(self, color, usual=None):
        """The color of a widget, or usual when it has none."""
        return (self.theme.tint if color == TINT else color) or usual

    def draw_text(self, text, scale=1):
        """A picture of text. render returns the same one for the same text,
        so do not draw on it."""
        color = pygame.Color(self.theme.text)
        font = self.font
        size = max(1, round(self.theme.font_size * scale))
        if size != self.theme.font_size:
            if size not in self.fonts:
                self.fonts[size] = load_font(replace(self.theme, font_size=size), self.pictures.assets)
            font = self.fonts[size]
        image = font.render(text, True, color)
        if color.a != 255:
            image.set_alpha(color.a)
        return image

    def write(self, surface, text, **where):
        """Draws a text with one of its points, such as center, somewhere."""
        scale = 1
        if isinstance(surface, Zoomed):
            frame, surface = surface.frame, surface.surface
            scale, where = frame.scale, {name: frame.place(pos) for name, pos in where.items()}
        image = self.render(text, scale)
        surface.blit(image, image.get_rect(**where))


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


def current_value(value):
    """What a value of several types, such as Unit | Door, holds now."""
    return getattr(value._content, f"_alternative{value.resume_index}")


def items(collection):
    """The elements of an array, or of a vector of the game, which has size
    and get methods."""
    if hasattr(collection, "size") and hasattr(collection, "get"):
        found = (collection.get(i) for i in range(collection.size()))
        elements = [getattr(item, "contents", item) for item in found]
        for element in elements:
            # it is in the memory of the collection, which may be what a
            # function has just returned, so it must not outlive it
            if isinstance(element, ctypes.Structure):
                element.kept_alive = collection
        return elements
    # BoundedVector wraps a Vector. Its forwarding methods may be unused.
    if hasattr(getattr(collection, "_data", None), "get"):
        return items(collection._data)
    return list(collection)


def same(value):
    return value


def reader(access):
    """Reads the fields access names, as "turn_count.value", from a value."""
    return attrgetter(access) if access else same


def selection(state):
    """The values Select clicks chose, by name, kept next to the game."""
    if not hasattr(state, "ui_selection"):
        state.ui_selection = {}
    return state.ui_selection


def selected(state, name):
    """The value selected under name, or None."""
    return selection(state).get(name)


def select(state, name, value):
    """A click that selects value under name, or clears the selection when
    value is selected already."""
    def effect():
        chosen = selection(state)
        if chosen.get(name) == value:
            del chosen[name]
        else:
            chosen[name] = value
    return effect


def look(state, name, value):
    """The mouse over a widget that selects value under name."""
    def effect():
        selection(state)[name] = value
    effect.pointed = (name, value)
    return effect


def moment(state):
    """What changes whenever the legal clicks can change, or None when the
    state does not count its moves."""
    version = getattr(state, "version", None)
    if version is None:
        return None
    return (version, getattr(state, "busy", False), getattr(state, "viewer", None),
            tuple(sorted(selection(state).items())))


def allowed(module, name, args):
    """Whether the precondition of the function name, if it has one, holds."""
    precondition = getattr(module, "can_" + name, None)
    return precondition is None or precondition(*args)


def exported(name):
    """What the wrapper calls the function name of the game, as pythonGlobal
    of lib/conversions/src/ReservedNames.cpp."""
    reserved = ("lib", "ctypes", "builtins", "wrappers", "signatures")
    return name + "_" if iskeyword(name) or name in reserved else name


def ask(state, name, *args):
    """What the function name returns for args, or None when its
    precondition does not hold."""
    if isinstance(name, list):
        method, guard = name
        receiver, *rest = args
        # Python exposes member guards in the overload table, keyed by
        # their original names. Other classes can have the same method.
        for check in state.module.wrappers.get(guard, ()):
            if state.module.signatures[check][1:] == [type(arg) for arg in args]:
                if not check(*args):
                    return None
                break
        return getattr(receiver, method)(*rest)
    if not allowed(state.module, name, args):
        return None
    return getattr(state.module, exported(name))(*args)


def call(state, name, *args):
    """What the function name of the game returns, or None when one of args
    is None or the precondition of the function does not hold."""
    if None in args:
        return None
    return ask(state, name, state.state, *args)


def pixel(state, name, *args):
    """The pixel in the fields x and y of what the function name of the game
    returns, or two None when there is none, as in call."""
    position = call(state, name, *args)
    return (None, None) if position is None else (as_number(position.x), as_number(position.y))


# ---- widgets


class Node:
    """A widget. A clickable one lists its mouse buttons in buttons and
    builds what a click does in action."""

    buttons = ()
    rect = pygame.Rect(0, 0, 0, 0)
    # whether a legal click is marked, and an illegal one drawn in a shade
    marked = True
    shaded = False
    # how round what it draws is, for its marks, or None for the usual ones
    corner = None
    # the Frame it was drawn in, or None when it is as large as it says, and
    # its rect is in pixels of the window
    frame = None
    # how many InputBlockings were drawn before it was finished: those after
    # them are in front of it
    after = 0

    def __init__(self, indices):
        self.indices = indices

    def measure(self, value, ctx):
        """The size of the widget, or None when there is nothing to show."""
        return (0, 0)

    def place(self, rect):
        self.rect = pygame.Rect(rect)

    def draw(self, surface, value, ctx):
        pass

    def outline(self, surface, color, width, inset=0):
        """Marks the widget, inset pixels inside its border."""
        radius = 4 if self.corner is None else max(0, self.corner - inset)
        rounded(surface, color, self.rect.inflate(-2 * inset, -2 * inset), radius, width)

    def action(self, state, button):
        """An action to apply, a function to call, or None."""
        return None

    def first_legal(self, state, *effects):
        """The first of effects, which action can return, that is legal."""
        for effect in effects:
            if effect is not None and (callable(effect) or state.can_apply(effect)):
                return effect
        return None

    def is_selected(self, state):
        """Whether a Select click on the widget chose what it shows."""
        return False


class Label(Node):
    """Text: the value, or what the subclass computes from it in text."""

    def text(self, value):
        return as_text(value)

    def measure(self, value, ctx):
        return ctx.text_size(self.text(value))

    def draw(self, surface, value, ctx):
        ctx.write(surface, self.text(value), midleft=self.rect.midleft)


class Paragraph(Label):
    """Text that continues on another line after width pixels."""

    width = 0

    def measure(self, value, ctx):
        self.lines = []
        for part in self.text(value).split("\n"):
            line = ""
            for word in part.split():
                longer = f"{line} {word}" if line else word
                if line and ctx.text_size(longer)[0] > self.width:
                    self.lines.append(line)
                    longer = word
                line = longer
            self.lines.append(line)
        return (max(ctx.text_size(line)[0] for line in self.lines), len(self.lines) * ctx.font.get_linesize())

    def draw(self, surface, value, ctx):
        for i, line in enumerate(self.lines):
            ctx.write(surface, line, topleft=(self.rect.x, self.rect.y + i * ctx.font.get_linesize()))


class Caption(Label):
    """The fixed text title."""

    title = ""

    def text(self, value):
        return self.title


class EnumLabel(Label):
    """The name of the member of an enum, from names."""

    names = []

    def text(self, value):
        return self.names[as_number(value)]


class Square(Node):
    """A square with text in the middle, where color is a pygame color name, an
    (r, g, b) tuple or None for the theme."""

    text = ""
    color = None

    def measure(self, value, ctx):
        return (ctx.theme.square_size, ctx.theme.square_size)

    def draw(self, surface, value, ctx):
        rounded(surface, ctx.paint(self.color, ctx.theme.cell), self.rect, 0)
        if self.text:
            ctx.write(surface, self.text, center=self.rect.center)


class Unseen(Node):
    """A value that is not shown."""

    def measure(self, value, ctx):
        return None


class Ring(Node):
    """A circle of radius pixels, drawn with a line width pixels wide, or
    filled when width is 0. color is None for that of the theme."""

    radius = 0
    width = 0
    color = None

    def measure(self, value, ctx):
        return (2 * self.radius, 2 * self.radius)

    def draw(self, surface, value, ctx):
        circle(surface, ctx.paint(self.color, ctx.theme.active), self.rect.center, self.radius, self.width)

    def outline(self, surface, color, width, inset=0):
        circle(surface, color, self.rect.center, self.radius - inset, width)


class Filled(Node):
    """A rectangle of size pixels filled with color, or with that of the
    cells of the theme when it is None."""

    size = (0, 0)
    color = None
    fade = None
    radius = 0
    shadow = 0

    def measure(self, value, ctx):
        return self.size

    def draw(self, surface, value, ctx):
        self.corner = self.radius or None
        fill_box(surface, ctx.paint(self.color, ctx.theme.cell), self.rect, self.radius, ctx.paint(self.fade), self.shadow)


class Picture(Node):
    """The picture in file scaled to size, or a box with its name when it
    is missing."""

    file = ""
    size = (0, 0)

    def file_of(self, value):
        return self.file

    def measure(self, value, ctx):
        return self.size

    def draw(self, surface, value, ctx):
        file = self.file_of(value)
        if ctx.pictures.original(file) is not None:
            if isinstance(surface, Zoomed):
                show_part(surface.surface, ctx.pictures.original(file), surface.frame.whole(self.rect))
            else:
                surface.blit(ctx.pictures.get(file, self.size), self.rect)
            return
        rect, scale = self.rect, 1
        if isinstance(surface, Zoomed):
            rect, scale, surface = surface.frame.whole(rect), surface.frame.scale, surface.surface
        clip = surface.get_clip()
        surface.set_clip(rect.clip(clip))
        surface.fill(ctx.theme.cell, rect)
        pygame.draw.rect(surface, ctx.theme.text, rect, 1)
        name = ctx.render(file, scale)
        place = name.get_rect(center=rect.center)
        # a name that does not fit shows its beginning
        place.left = max(place.left, rect.left + 2)
        surface.blit(name, place)
        surface.set_clip(clip)


class PictureOf(Picture):
    """The picture whose name has the value in place of {} in file: the
    name in names for the member of an enum, otherwise its text."""

    names = None

    def file_of(self, value):
        if self.names:
            text = self.names[as_number(value)]
        else:
            text = as_text(getattr(value, "value", value))
        return self.file.replace("{}", text)


class Button(Node):
    """The caption title in a padded rectangle."""

    shaded = True

    def measure(self, value, ctx):
        return tuple(n + 2 * ctx.theme.padding for n in ctx.text_size(self.title))

    def draw(self, surface, value, ctx):
        fill_button(surface, self, ctx)
        ctx.write(surface, self.title, center=self.rect.center)


# ---- layouts: a layout shows (child, value of the child) pairs that parts
# returns, and decides where each child goes


class Layout(Node):
    """Children that measure None show nothing now, and are left out. A
    layout of such children shows nothing either, as does an empty one that
    hides."""

    hides = False

    def measure(self, value, ctx):
        self.gap = ctx.theme.gap
        parts = self.parts(value, ctx)
        sizes = [child.measure(part, ctx) for child, part in parts]
        # the positions in parts of the children that are shown
        self.kept = [i for i, size in enumerate(sizes) if size is not None]
        self.shown = [parts[i] for i in self.kept]
        self.sizes = [sizes[i] for i in self.kept]
        if not self.kept and (parts or self.hides):
            return None
        return self.arrange()

    def draw(self, surface, value, ctx):
        for child, part in self.shown:
            draw_child(child, surface, part, ctx)


class Container(Layout):
    """The children the subclass lists in children as (attribute, class,
    fields) triples, each showing the fields of the value. A child is also
    the attribute of that name, unless the widget uses the name itself, as
    for a field of the game called place."""

    children = []

    def __init__(self, indices):
        super().__init__(indices)
        self.nodes = []
        for attribute, make, access in self.children:
            node = make(indices)
            if not hasattr(self, attribute):
                setattr(self, attribute, node)
            self.nodes.append((node, reader(access)))

    def parts(self, value, ctx):
        return [(node, read(value)) for node, read in self.nodes]


class Column(Container):
    axis = 1
    # whether the children go to the middle of the other axis
    middle = False

    def arrange(self):
        a = self.axis
        main = sum(size[a] for size in self.sizes) + self.gap * max(0, len(self.sizes) - 1)
        cross = max((size[1 - a] for size in self.sizes), default=0)
        return (main, cross) if a == 0 else (cross, main)

    def place(self, rect):
        super().place(rect)
        position = list(self.rect.topleft)
        a = 1 - self.axis
        start, cross = position[a], max((size[a] for size in self.sizes), default=0)
        for (child, _), size in zip(self.shown, self.sizes):
            if self.middle:
                position[a] = start + (cross - size[a]) // 2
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
        caption = type("TitleCaption", (Caption,), {"title": self.title})
        self.children = [("caption", caption, ""), ("content", make, access)]
        super().__init__(indices)


def flows(node):
    """Whether the children of node can continue on the next line of a Wrap:
    those of a list, and the buttons of a row of buttons."""
    if node.buttons:
        return False
    if isinstance(node, Elements):
        return isinstance(node, List)
    return (isinstance(node, Row) and not isinstance(node, Titled)
            and all(child.buttons for child, _ in node.nodes))


class Wrap(Container):
    """Children side by side in lines of at most width pixels."""

    width = 0
    hides = True

    def parts(self, value, ctx):
        parts = []
        for node, part in super().parts(value, ctx):
            parts.extend(node.parts(part, ctx) if flows(node) else [(node, part)])
        return parts

    def arrange(self):
        self.at = []
        x = y = height = widest = 0
        for w, h in self.sizes:
            if x and x + w > self.width:
                x, y, height = 0, y + height + self.gap, 0
            self.at.append((x, y))
            widest = max(widest, x + w)
            height = max(height, h)
            x += w + self.gap
        return (widest, y + height)

    def place(self, rect):
        super().place(rect)
        for (child, _), size, (x, y) in zip(self.shown, self.sizes, self.at):
            child.place((self.rect.x + x, self.rect.y + y) + tuple(size))


class Layers(Container):
    """Children over each other from the top left corner, the first at the
    bottom."""

    def arrange(self):
        return tuple(max((size[a] for size in self.sizes), default=0) for a in (0, 1))

    def place(self, rect):
        super().place(rect)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(pygame.Rect(self.rect.topleft, size))

    def outline(self, surface, color, width, inset=0):
        # what shows a single child is marked as the child is
        if len(self.shown) == 1:
            self.shown[0][0].outline(surface, color, width, inset)
        else:
            super().outline(surface, color, width, inset)


class When(Layers):
    """The first child while the function of the game returns true for the
    value, or for the whole game, and otherwise the second, if there is
    one."""

    function = ""
    whole_game = False
    # whether the function takes the viewer too
    asks_viewer = False
    hides = True

    def ask(self, value, ctx):
        if ctx.state is None:
            return None
        about = ctx.state.state if self.whole_game else value
        return ask(ctx.state, self.function, about, *([ctx.state.viewer] if self.asks_viewer else []))

    def parts(self, value, ctx):
        chosen = 0 if self.ask(value, ctx) else 1
        return [(node, read(value)) for node, read in self.nodes[chosen:chosen + 1]]


class Switch(Layers):
    """The child at the position of the value, a number or the member of an
    enum. The first child is for the number first."""

    first = 0
    hides = True

    def parts(self, value, ctx):
        node, read = self.nodes[as_number(value) - self.first]
        return [(node, read(value))]


class CurrentValue(Layers):
    """The child for the type that a value of several types holds now."""

    hides = True

    def parts(self, value, ctx):
        node, read = self.nodes[value.resume_index]
        return [(node, read(current_value(value)))]


class Computed(When):
    """The child showing what the function of the game returns."""

    def parts(self, value, ctx):
        result = self.ask(value, ctx)
        if result is None:
            return []
        return [(node, read(result)) for node, read in self.nodes]


class ComputedFor(Layers):
    """The child showing the result of a function of the game for arguments
    that the subclass reads."""

    hides = True

    def result(self, state):
        return None

    def parts(self, value, ctx):
        result = None if ctx.state is None else self.result(ctx.state)
        return [] if result is None else [(node, read(result)) for node, read in self.nodes]


class Disc(When):
    """A circle as a Ring, whose radius is what the function of the game
    returns, with the child at its center."""

    radius = 0
    width = 0
    color = None

    def parts(self, value, ctx):
        return [(node, read(value)) for node, read in self.nodes]

    def measure(self, value, ctx):
        radius = self.ask(value, ctx)
        if radius is None:
            return None
        self.radius = as_number(radius)
        # the disc is there also when the child shows nothing
        super().measure(value, ctx)
        return (2 * self.radius, 2 * self.radius)

    def place(self, rect):
        super().place(rect)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(centered(size, self.rect.center))

    def draw(self, surface, value, ctx):
        Ring.draw(self, surface, value, ctx)
        super().draw(surface, value, ctx)

    outline = Ring.outline


class Tinted(When):
    """The children with the color that the function of the game returns, an
    Rgb or a member of the enum Palette, whose names are in names."""

    names = None
    tint = None

    def parts(self, value, ctx):
        return [(node, read(value)) for node, read in self.nodes]

    def measure(self, value, ctx):
        color = self.ask(value, ctx)
        if color is None:
            return None
        if self.names is None:
            opaque = max(0, min(255, (100 - as_number(color.transparency)) * 255 // 100))
            self.tint = (as_number(color.r), as_number(color.g), as_number(color.b), opaque)
        else:
            name = self.names[as_number(color)]
            self.tint = None if name in ("none", TINT) else name
        return super().measure(value, ctx.restyled({"tint": self.tint}))

    def draw(self, surface, value, ctx):
        super().draw(surface, value, ctx.restyled({"tint": self.tint}))


class Polygon(When):
    """The shape whose corners the function of the game returns, in pixels
    from its place, where it takes no space. It has a line width pixels wide,
    or is filled when width is 0."""

    width = 0
    color = None
    corners = ()

    def parts(self, value, ctx):
        return []

    def measure(self, value, ctx):
        corners = self.ask(value, ctx)
        if corners is None:
            return None
        self.corners = [(as_number(corner.x), as_number(corner.y)) for corner in items(corners)]
        super().measure(value, ctx)
        return (0, 0)

    def draw(self, surface, value, ctx):
        color = pygame.Color(ctx.paint(self.color, ctx.theme.active))
        corners = [(self.rect.x + x, self.rect.y + y) for x, y in self.corners]
        if len(corners) < 3:
            return
        line = self.width
        if isinstance(surface, Zoomed):
            frame, surface = surface.frame, surface.surface
            corners, line = [frame.place(corner) for corner in corners], frame.length(line)
        if color.a != 255:
            left, top = (min(corner[a] for corner in corners) for a in (0, 1))
            right, low = (max(corner[a] for corner in corners) for a in (0, 1))
            room = line + 1

            def paint(layer, solid, _):
                moved = [(x - left + room, y - top + room) for x, y in corners]
                pygame.draw.polygon(layer, solid, moved, line)
                if line < 2:
                    pygame.draw.aalines(layer, solid, True, moved)

            see_through(surface, tuple(color), (left - room, top - room, right - left + 2 * room, low - top + 2 * room), paint)
            return
        pygame.draw.polygon(surface, color, corners, line)
        if line < 2:
            pygame.draw.aalines(surface, color, True, corners)


class OwnerOnly(Layers):
    """The first child when the viewer may see the value, which its field
    owner tells, and otherwise the second, if there is one."""

    hides = True

    def parts(self, value, ctx):
        owner = as_number(value.owner)
        chosen = 0 if owner == -1 or ctx.viewer in ("all", owner) else 1
        return [(node, read(value)) for node, read in self.nodes[chosen:chosen + 1]]


class Framed(Container):
    """The child on the background of a button."""

    shaded = True

    def measure(self, value, ctx):
        size = super().measure(value, ctx)
        return size and tuple(n + 2 * ctx.theme.padding for n in size)

    def arrange(self):
        return self.sizes[0] if self.sizes else (0, 0)

    def place(self, rect):
        super().place(rect)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(centered(size, self.rect.center))

    def draw(self, surface, value, ctx):
        fill_button(surface, self, ctx)
        super().draw(surface, value, ctx)


class ContentButton(Framed):
    """A button that shows its child, which receives the action that
    shown_action builds, instead of a title."""

    # the action that a click on the button makes
    button_action = None

    def shown_action(self, state):
        return None

    def parts(self, value, ctx):
        if ctx.state is None:
            return []
        if self.button_action is None:
            self.button_action = self.shown_action(ctx.state)
        return [(node, read(self.button_action)) for node, read in self.nodes]

    def measure(self, value, ctx):
        # a button is there also when its child shows nothing
        return super().measure(value, ctx) or (2 * ctx.theme.padding,) * 2


class LegalRow(Row):
    """The buttons that a click can press now."""

    hides = True

    def parts(self, value, ctx):
        parts = super().parts(value, ctx)
        if ctx.state is None:
            return parts
        return [(node, part) for node, part in parts
                if any(prepare(ctx.state, node, button) is not None for button in node.buttons)]


class WithSizes(Layers):
    """The children drawn with the sizes of the theme in style replaced."""

    style = {}

    def measure(self, value, ctx):
        return super().measure(value, ctx.restyled(self.style))

    def draw(self, surface, value, ctx):
        super().draw(surface, value, ctx.restyled(self.style))


class WithButtons(WithSizes):
    """The children with the look of the buttons of the theme in style
    replaced."""


class Boxed(Container):
    """The child in a rectangle of at least size pixels, padding pixels away
    from its border. color and border are None for what is not drawn."""

    size = (0, 0)
    padding = 0
    radius = 0
    color = None
    border = None
    fade = None
    shadow = 0
    centered = False

    def inside(self, ctx):
        # what is not legal fades into the panel, unless one sees through it
        color = ctx.paint(self.color)
        return ctx.restyled({"background": color}) if color and pygame.Color(color).a == 255 else ctx

    def measure(self, value, ctx):
        size = super().measure(value, self.inside(ctx))
        return size and tuple(max(least, n + 2 * self.padding) for least, n in zip(self.size, size))

    def arrange(self):
        return self.sizes[0] if self.sizes else (0, 0)

    def place(self, rect):
        super().place(rect)
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(centered(size, self.rect.center) if self.centered else
                        pygame.Rect(self.rect.move(self.padding, self.padding).topleft, size))

    def draw(self, surface, value, ctx):
        color, border = ctx.paint(self.color), ctx.paint(self.border)
        self.corner = self.radius or None
        if color:
            fill_box(surface, color, self.rect, self.radius, ctx.paint(self.fade), self.shadow)
        if border:
            rounded(surface, border, self.rect, self.radius, 1)
        super().draw(surface, value, self.inside(ctx))


class Unmarked(Layers):
    """The children without the marks of what can be clicked now."""

    def draw(self, surface, value, ctx):
        marks, ctx.marks = ctx.marks, False
        super().draw(surface, value, ctx)
        ctx.marks = marks


class InputBlocking(Layers):
    """The child, which keeps the mouse from what is behind it."""

    def draw(self, surface, value, ctx):
        # before the child, which is not behind it
        ctx.blockers.append(self)
        super().draw(surface, value, ctx)


class Tooltip(Layers):
    """The children beside the mouse and over everything else, while the mouse
    rests on a widget whose OnHover selects a value under selection."""

    selection = ""

    def measure(self, value, ctx):
        # draw_tooltips shows it, after the rest of the frame
        ctx.tooltips[self] = (value, ctx)
        return None

    def show(self, surface, value, ctx, pos):
        def paint(target, rect):
            self.place(rect)
            self.draw(target, value, ctx)
        show_beside(surface, super().measure(value, ctx), pos, ctx, paint)


def show_beside(surface, size, pos, ctx, paint):
    """Draws something of size beside the mouse at pos: after it, or before
    it where there is no room. What is larger than surface gets smaller. It
    cannot be clicked, and what is under it still can."""
    if size is None or min(size) <= 0:
        return
    room = surface.get_size()
    scale = min(1, *(most / n for most, n in zip(room, size)))
    distance, corner = 18, []
    for at, n, most in zip(pos, size, room):
        length, start = round(n * scale), at + distance
        if start + length > most:
            start = at - distance - length
        corner.append(max(0, min(start, most - length)))
    names = "targets", "marks", "hints", "views", "blockers", "frame"
    before = [getattr(ctx, name) for name in names]
    ctx.targets, ctx.marks, ctx.hints, ctx.views, ctx.blockers, ctx.frame = [], False, [], [], [], None
    if scale == 1:
        paint(surface, pygame.Rect(corner, size))
    else:
        paint(Zoomed(surface, Frame(*corner, scale, None)), pygame.Rect((0, 0), size))
    for name, value in zip(names, before):
        setattr(ctx, name, value)


class WithTooltip(Layers):
    """The first child, and the second beside the mouse while it rests on the
    first."""

    def parts(self, value, ctx):
        return super().parts(value, ctx)[:1]

    def draw(self, surface, value, ctx):
        # what is inside comes later, so its own tooltip wins
        self.frame = ctx.frame
        ctx.hints.append((self, value, ctx))
        super().draw(surface, value, ctx)

    def show(self, surface, value, ctx, pos):
        tip, read = self.nodes[1]
        shown = read(value)

        def paint(target, rect):
            tip.place(rect)
            tip.draw(target, shown, ctx)
        show_beside(surface, tip.measure(shown, ctx), pos, ctx, paint)


class Resized(Layers):
    """The child with pixels of another size."""

    def draw_at(self, surface, value, ctx, scale, at, clip):
        """Draws the child scale times as large, with its pixel at in the
        corner of the widget, cut off outside the widget with clip."""
        outer = ctx.frame or Frame(0, 0, 1, None)
        window = surface.surface if isinstance(surface, Zoomed) else surface
        self.frame = ctx.frame
        ctx.frame = Frame(outer.x + (self.rect.x - at[0] * scale) * outer.scale,
                          outer.y + (self.rect.y - at[1] * scale) * outer.scale,
                          scale * outer.scale, outer.outside(self.rect) if clip else outer.clip)
        before = window.get_clip()
        if clip:
            window.set_clip(ctx.frame.clip.clip(before))
        super().draw(Zoomed(window, ctx.frame), value, ctx)
        window.set_clip(before)
        ctx.frame = self.frame

    def place(self, rect):
        super().place(pygame.Rect((0, 0), pygame.Rect(rect).size))
        self.rect = pygame.Rect(rect)

    # the child has pixels of another size
    outline = Node.outline


class Scaled(Resized):
    """The child, percent as large as it is."""

    percent = 100

    def measure(self, value, ctx):
        size = super().measure(value, ctx)
        return size and tuple(ceil(n * self.percent / 100) for n in size)

    def draw(self, surface, value, ctx):
        self.draw_at(surface, value, ctx, self.percent / 100, (0, 0), False)


class Viewport(Resized):
    """A window of size pixels onto the child, which the mouse makes larger
    and moves. most is how large the child gets, in percent, and start how
    large it is at first, or 0 to show all of it. What the player sees is no
    part of the game."""

    size = (0, 0)
    most = 400
    start = 0
    # the scale of the child and its pixel in the corner, or None before the
    # player changed them
    view = None

    def measure(self, value, ctx):
        self.whole = super().measure(value, ctx)
        return self.whole and self.size

    def settle(self):
        """Finds out what shows now, within what is possible."""
        self.least = min(1, *(n / max(1, whole) for n, whole in zip(self.size, self.whole)))
        self.largest = max(self.least, self.most / 100)
        scale, at = self.view or (self.start / 100, None)
        scale = min(self.largest, max(self.least, scale))
        rest = [whole - n / scale for n, whole in zip(self.size, self.whole)]
        self.now = (scale, tuple(most / 2 if most <= 0 or at is None else min(most, max(0, at[a]))
                                 for a, most in enumerate(rest)))
        if self.view:
            self.view = self.now

    def show(self, scale, at):
        """Shows the pixel at of the child in the corner. Returns whether that
        is something else than before."""
        before = self.now
        self.view = (scale, at)
        self.settle()
        return before[0] != self.now[0] or any(abs(a - b) > 1e-6 for a, b in zip(before[1], self.now[1]))

    def zoom(self, pos, factor):
        """Makes the child factor times as large, around pos."""
        return self.zoom_to(pos, self.now[0] * factor)

    def zoom_to(self, pos, wanted):
        scale, at = self.now
        wanted = min(self.largest, max(self.least, wanted))
        if wanted == scale:
            return False
        inside = (pos[0] - self.rect.x, pos[1] - self.rect.y)
        return self.show(wanted, [a + n / scale - n / wanted for a, n in zip(at, inside)])

    def move(self, by):
        scale, at = self.now
        return self.show(scale, [a - n / scale for a, n in zip(at, by)])

    def reset(self):
        before, self.view = self.view, None
        return before is not None

    def approach(self, pos, wanted, part):
        """Goes a part of the way to a scale, around pos. Returns whether it
        is there."""
        scale = wanted * (self.now[0] / wanted) ** (1 - part)
        there = abs(log(scale / wanted)) < 0.001
        self.zoom_to(pos, wanted if there else scale)
        return there

    def approach_start(self, part):
        """Goes a part of the way to what showed at first. Returns whether it
        is there."""
        def middle(scale, at):
            return [a + n / 2 / scale for a, n in zip(at, self.size)]
        before, self.view = self.now, None
        self.settle()
        scale = self.now[0] * (before[0] / self.now[0]) ** (1 - part)
        to = middle(*self.now)
        now = [a + (b - a) * part for a, b in zip(middle(*before), to)]
        if abs(log(scale / self.now[0])) < 0.001 and all(abs(a - b) * scale < 0.3 for a, b in zip(now, to)):
            return True
        self.show(scale, [a - n / 2 / scale for a, n in zip(now, self.size)])
        return False

    @property
    def movable(self):
        """Whether some of the child is cut off."""
        return any(whole * self.now[0] > n + 1e-6 for n, whole in zip(self.size, self.whole))

    def draw(self, surface, value, ctx):
        self.settle()
        ctx.views.append(self)
        self.draw_at(surface, value, ctx, *self.now, True)


def views_at(ctx, pos):
    """The Viewports under pos, the topmost first."""
    return [view for view in reversed(ctx.views) if reaches(ctx, view, pos)]


def zoom_at(ctx, pos, factor):
    """Makes what a Viewport shows under pos factor times as large. Returns
    whether something changed."""
    return any(view.zoom(view.frame.local(pos) if view.frame else pos, factor) for view in views_at(ctx, pos))


def grab(ctx, pos):
    """The Viewport under pos that shows only a part of its child, to give to
    drag, or None."""
    return next((view for view in views_at(ctx, pos) if view.movable), None)


def drag(view, by):
    """Moves what view shows by pixels of the window. Returns whether
    something changed."""
    scale = view.frame.scale if view.frame else 1
    return view.move([n / scale for n in by])


def reset_view(ctx, pos):
    """Shows again what the Viewport under pos showed at first. Returns
    whether something changed."""
    found = views_at(ctx, pos)
    return bool(found) and found[0].reset()


class SmoothZoom:
    """Changes what a Viewport shows over some frames, as the wheel of a mouse
    does, whose steps are large. step goes on with it, once a frame."""

    # two thirds of the way in this time, in milliseconds
    time = 60

    def __init__(self, ctx):
        self.ctx = ctx
        self.view = None
        # where the mouse is, the scale to reach or None for what showed at
        # first, and when the last step was
        self.pos = self.scale = self.since = None

    def goal(self, view):
        """The scale that view will have."""
        return self.scale if view is self.view and self.scale is not None else view.now[0]

    def start(self, view, pos, scale):
        if view is not self.view:
            self.since = self.ctx.clock.now()
        self.view, self.pos, self.scale = view, pos, scale

    def zoom(self, pos, factor):
        """As zoom_at. Returns whether the Viewport there changes, or still
        does."""
        views = views_at(self.ctx, pos)
        for view in views:
            goal = self.goal(view)
            if goal < view.largest if factor > 1 else goal > view.least:
                self.start(view, pos, min(view.largest, max(view.least, goal * factor)))
                return True
        return self.view in views

    def reset(self, pos):
        """As reset_view."""
        view = next(iter(views_at(self.ctx, pos)), None)
        if view is None or view.view is None:
            return False
        self.start(view, pos, None)
        return True

    def step(self):
        """Returns whether something changed."""
        view, clock = self.view, self.ctx.clock
        if view is None:
            return False
        now = clock.now()
        part = 1 - exp((self.since - now) / self.time) if clock.moving else 1
        self.since = now
        if self.scale is None:
            there = view.approach_start(part)
        else:
            there = view.approach(view.frame.local(self.pos) if view.frame else self.pos, self.scale, part)
        if there:
            self.view = None
        return True


class Mouse:
    """Finds the clicks among the events of the mouse. The other events change
    what the Viewports of ctx show: the wheel makes it larger, dragging moves
    it, and two clicks on nothing show all of it again."""

    # how far the mouse moves with its button down before that is no click, in
    # pixels, and how soon a second click makes it a double one, in seconds
    still = 5
    double = 0.4

    def __init__(self, ctx):
        self.ctx = ctx
        self.glide = SmoothZoom(ctx)
        # the Viewport under the button that is down
        self.held = None
        self.down = None
        self.dragged = False
        # when and where the last click on nothing was
        self.last = None

    def click(self, event):
        """The click that event ends, or None."""
        if event.type == pygame.MOUSEBUTTONDOWN:
            if event.button != 1:
                return event if event.button == 3 else None
            self.held, self.down, self.dragged = grab(self.ctx, event.pos), event, False
            if self.held and self.glide.scale is None:
                self.glide.view = None
            # what can be dragged waits for the button to go up
            return self.press(event) if self.held is None else None
        if event.type == pygame.MOUSEMOTION and self.held is not None:
            far = hypot(*(a - b for a, b in zip(event.pos, self.down.pos)))
            if self.dragged:
                drag(self.held, event.rel)
            elif far > self.still:
                self.dragged = True
                drag(self.held, [a - b for a, b in zip(event.pos, self.down.pos)])
        elif event.type == pygame.MOUSEBUTTONUP and event.button == 1 and self.held is not None:
            self.held = None
            return None if self.dragged else self.press(self.down)
        elif event.type == pygame.MOUSEWHEEL:
            self.glide.zoom(pygame.mouse.get_pos(), exp(0.15 * (getattr(event, "precise_y", 0) or event.y)))
        return None

    def press(self, event):
        before, self.last = self.last, None
        if hit(self.ctx, event.pos, 1, self.ctx.state)[0] is None:
            now = time.monotonic()
            if before and now - before[0] < self.double and hypot(
                    *(a - b for a, b in zip(event.pos, before[1]))) < 4 * self.still:
                self.glide.reset(event.pos)
                return None
            self.last = now, event.pos
        return event


# ---- animations: what they show takes no space, and no clicks


class Animation(Node):
    """Plays what the function of the game returns for the action called
    before when it is about to be applied: a value or, with many, several.
    Each is shown by item, a (class, fields) pair."""

    before = ""
    function = ""
    many = False
    item = None

    def __init__(self, indices):
        super().__init__(indices)
        # the widget, the value and the start of each one that plays
        self.playing = []
        self.shown = []
        self.sizes = []

    def start(self, state, action, now):
        """Plays what the function returns for action, if it is the one."""
        action = active_action(action)
        if type(action).__name__ != self.before:
            return
        result = ask(state, self.function, state.state, action)
        if result is None:
            return
        make, access = self.item
        # elements are views into the result, which must stay alive
        self.playing += [(make(self.indices), reader(access)(value), now, result)
                         for value in (items(result) if self.many else [result])]

    def measure(self, value, ctx):
        ctx.animations.append(self)
        clock, now, playing = ctx.clock, ctx.clock.now(), []
        self.shown, self.sizes = [], []
        for entry in self.playing:
            node, shown, start, _ = entry
            clock.elapsed, clock.progress, clock.running = now - start, 0, False
            size = node.measure(shown, ctx)
            if clock.running:
                playing.append(entry)
                if size is not None:
                    self.shown.append((node, shown))
                    self.sizes.append(size)
        self.playing = playing
        return (0, 0)

    def place(self, rect):
        super().place(rect)
        for (node, _), size in zip(self.shown, self.sizes):
            node.place(pygame.Rect(self.rect.topleft, size))

    def draw(self, surface, value, ctx):
        before = ctx.targets, ctx.blockers, ctx.marks
        ctx.targets, ctx.blockers, ctx.marks = [], [], False
        for node, shown in self.shown:
            node.draw(surface, shown, ctx)
        ctx.targets, ctx.blockers, ctx.marks = before


def active_action(action):
    """The action that an AnyGameAction holds, or action itself."""
    content = getattr(action, "_content", None)
    if content is None:
        return action
    return getattr(content, content._fields_[action.resume_index][0])


def animate(ctx, state):
    """Starts the Animations of the frames of ctx when state applies their
    actions."""
    def before_step(action):
        for animation in list(ctx.animations):
            animation.start(state, action, ctx.clock.now())
    state.before_step = before_step


class Lasts(Layers):
    """The child for milliseconds, while the progress goes from 0 to 1000."""

    milliseconds = 1

    def measure(self, value, ctx):
        clock = ctx.clock
        if clock.elapsed >= self.milliseconds:
            return None
        clock.running = True
        progress, clock.progress = clock.progress, clock.elapsed * 1000 // self.milliseconds
        size = super().measure(value, ctx)
        clock.progress = progress
        return size


class Delayed(Layers):
    """The child, milliseconds later."""

    milliseconds = 0

    def measure(self, value, ctx):
        clock = ctx.clock
        if clock.elapsed < self.milliseconds:
            clock.running = True
            return None
        clock.elapsed -= self.milliseconds
        size = super().measure(value, ctx)
        clock.elapsed += self.milliseconds
        return size


def point(position):
    """The pixel in the fields x and y of position."""
    return (as_number(position.x), as_number(position.y))


class Moving(Container):
    """The child centered at the pixel that position returns."""

    def position(self, value, ctx):
        return (0, 0)

    def measure(self, value, ctx):
        size = super().measure(value, ctx)
        self.at = size and self.position(value, ctx)
        return self.at and (0, 0)

    def arrange(self):
        return (0, 0)

    def place(self, rect):
        super().place(rect)
        center = (self.rect.x + self.at[0], self.rect.y + self.at[1])
        for (child, _), size in zip(self.shown, self.sizes):
            child.place(centered(size, center))


class Travels(Moving):
    """From the pixel in the field start to that in end."""

    start = end = ""

    def position(self, value, ctx):
        first, last = point(getattr(value, self.start)), point(getattr(value, self.end))
        return tuple(a + (b - a) * ctx.clock.progress // 1000 for a, b in zip(first, last))


class Rises(Moving):
    """From the pixel in the field start, up by pixels."""

    start = ""
    pixels = 0

    def position(self, value, ctx):
        x, y = point(getattr(value, self.start))
        return (x, y - self.pixels * ctx.clock.progress // 1000)


class Follows(Moving):
    """At the pixel the function of the game returns for the progress."""

    function = ""

    def position(self, value, ctx):
        position = ask(ctx.state, self.function, value, ctx.clock.progress)
        return position and point(position)


class Expands(Node):
    """A circle around the pixel in the field start, growing to radius."""

    start = ""
    radius = 0
    width = 0
    color = None

    def measure(self, value, ctx):
        self.at = point(getattr(value, self.start))
        self.size = self.radius * ctx.clock.progress // 1000
        return (0, 0)

    def draw(self, surface, value, ctx):
        center = (self.rect.x + self.at[0], self.rect.y + self.at[1])
        circle(surface, ctx.paint(self.color, ctx.theme.active), center, self.size, min(self.width, self.size))


class Root(Layers):
    """The whole game: child is a (class, fields) pair, and theme the colors
    that replace those of a Theme."""

    theme = {}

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

    def parts(self, value, ctx):
        return [(node, self.read(value[i])) for i, node in enumerate(self.items)]

    def arrange(self):
        self.cell = tuple(max((size[a] for size in self.sizes), default=0) for a in (0, 1))
        rows = -(-self.count // self.columns)
        return tuple(max(0, n * extent + self.gap * (n - 1))
                     for n, extent in zip((self.columns, rows), self.cell))

    def place(self, rect):
        super().place(rect)
        w, h = self.cell
        for i, (child, _) in zip(self.kept, self.shown):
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

    def parts(self, value, ctx):
        elements = items(value)
        while len(self.items) < len(elements):
            self.items.append(self.item[0](self.indices + (len(self.items),)))
        return [(node, self.read(element)) for node, element in zip(self.items, elements)]


class List(Elements, Column):
    """The elements one under the other."""


class Gliding:
    """A layout whose elements move from where they were to where they have
    just been placed, for glides milliseconds. An element is known by its
    number, and one that was not there before starts at its place."""

    glides = 0

    def __init__(self, indices):
        super().__init__(indices)
        # the last place of each element, with where it left from and when
        self.places = {}
        # the numbers of the elements that move, as an Animation has what it plays
        self.playing = []

    def measure(self, value, ctx):
        self.clock = ctx.clock
        if self.glides:
            ctx.animations.append(self)
        return super().measure(value, ctx)

    def start(self, state, action, now):
        """It moves because of a new position, and not because of an action."""

    def place(self, rect):
        super().place(rect)
        if self.glides:
            self.glide(self.clock.now())

    def glide(self, now):
        before, self.places, self.playing = self.places, {}, []
        for child, _ in self.shown:
            # centers, since what an element shows can change its size
            to = tuple(a - b for a, b in zip(child.rect.center, self.rect.topleft))
            number = child.indices[-1]
            place = before.get(number)
            if place is None or not self.clock.moving:
                place = (to, to, None)
            elif place[1] != to:
                place = (self.position_at(place, now), to, now)
            self.places[number] = place
            if place[2] is None or now - place[2] >= self.glides:
                continue
            x, y = self.position_at(place, now)
            child.place(child.rect.move(x - to[0], y - to[1]))
            self.playing.append(number)

    def position_at(self, place, now):
        """Where an element is now. It starts and stops slowly."""
        first, last, start = place
        done = 1 if start is None else min(1, max(0, (now - start) / self.glides))
        part = done * done * (3 - 2 * done)
        return tuple(round(a + (b - a) * part) for a, b in zip(first, last))


class Squares(Elements, Layout):
    """The elements on the squares of a grid of cells of the theme, at the
    column and row their fields x and y hold. It takes no space, so that in
    Layers the elements appear over a grid."""

    x = y = ""

    def measure(self, value, ctx):
        super().measure(value, ctx)
        self.pitch = ctx.theme.square_size + ctx.theme.gap
        self.side = ctx.theme.square_size
        self.at = [(as_number(getattr(e, self.x)), as_number(getattr(e, self.y)))
                   for e in items(value)]
        return (0, 0)

    def arrange(self):
        return (0, 0)

    def place(self, rect):
        super().place(rect)
        for i, (child, _) in zip(self.kept, self.shown):
            column, row = self.at[i]
            child.place((self.rect.x + column * self.pitch,
                         self.rect.y + row * self.pitch, self.side, self.side))


class Scatter(Gliding, Squares):
    """The elements of Squares, which can move to their new squares."""


def centered(size, center):
    rect = pygame.Rect((0, 0), size)
    rect.center = center
    return rect


class Centered(Layout):
    """Children centered at the pixels in at, one for each of the parts,
    counted from the top left corner of the layout, where those at the same
    pixel are put side by side. It takes no space."""

    def arrange(self):
        return (0, 0)

    def place(self, rect):
        super().place(rect)
        groups = {}
        for i, (child, _), size in zip(self.kept, self.shown, self.sizes):
            if getattr(self, "stack", False):
                x, y = self.at[i]
                w, h = size
                child.place((self.rect.x + x - w // 2, self.rect.y + y - h // 2, w, h))
                continue
            groups.setdefault(self.at[i], []).append((child, size))
        for (x, y), group in groups.items():
            width = sum(w for _, (w, _) in group) + self.gap * (len(group) - 1)
            left = self.rect.x + x - width // 2
            for child, (w, h) in group:
                child.place((left, self.rect.y + y - h // 2, w, h))
                left += w + self.gap


class Placed(Gliding, Elements, Centered):
    """The elements at the pixels that position gives, with functions of the
    game, for the element at i. An element is not shown while the
    precondition of one of them does not hold."""

    def position(self, state, i):
        return (None, None)

    def parts(self, value, ctx):
        self.at = []
        if ctx.state is None:
            return []
        shown = []
        for i, part in enumerate(super().parts(value, ctx)):
            position = self.position(ctx.state, i)
            if None not in position:
                self.at.append(position)
                shown.append(part)
        return shown


# ---- targets for the legal values of an action


class Spot(Layers):
    """A target for an action with the values choices of its free
    arguments. content is a (class, fields) pair, which shows the action."""

    content = None
    # a spot is only there while it is legal, so nothing else tells it
    marked = False

    def __init__(self, indices, choices):
        self.children = [("shown_content",) + tuple(self.content)]
        super().__init__(indices)
        self.choices = choices

    def position(self, state):
        return (None, None)


class Spots(Centered):
    """A target of the class item for each legal choice among values, the
    values of each free argument of an action."""

    # the name of the action
    makes = ""
    values = []
    item = None

    def __init__(self, indices):
        super().__init__(indices)
        self.items = [self.item(indices, choices) for choices in product(*self.values)]
        self.moment = None

    def parts(self, value, ctx):
        if ctx.state is None:
            return []
        # the legal actions only change with a move
        now = moment(ctx.state)
        if now is None or now != self.moment:
            self.moment = now
            self.legal, self.at = [], []
            # nearly always the game waits for other actions, which is much
            # faster to find out than that none of these is legal
            waits_for = getattr(ctx.state, "waits_for", None)
            if waits_for is not None and not waits_for(self.makes):
                return self.legal
            for spot in self.items:
                action = prepare(ctx.state, spot, 1)
                if action is None:
                    continue
                position = spot.position(ctx.state)
                if None not in position:
                    self.legal.append((spot, action))
                    self.at.append(position)
        return self.legal


# ---- the list of legal actions


class ActionItem(Node):
    """A legal action, which a click applies."""

    buttons = (1,)

    def __init__(self, move, text):
        super().__init__(())
        self.move = move
        self.text = text

    def measure(self, value, ctx):
        width, height = ctx.text_size(self.text)
        return (width + 2 * ctx.theme.padding, height + ctx.theme.padding)

    def draw(self, surface, value, ctx):
        rounded(surface, ctx.theme.cell, self.rect, 4)
        ctx.write(surface, self.text, midleft=(self.rect.x + ctx.theme.padding, self.rect.centery))

    def action(self, state, button):
        return self.move


class ActionList(Layout):
    """Every action that is legal now, in columns of at most rows actions,
    each applied by a click. It needs enumerate and to_string of the
    actions of the game, which programs built for Python have."""

    rows = 18
    style = dict(font_size=20, padding=4, gap=3)

    def __init__(self, state):
        super().__init__(())
        self.state = state
        module = state.module
        # the actions are views into the vector, which must stay alive
        self.actions = module.enumerate(game_types(module).AnyAction())
        self.items = [ActionItem(move, as_text(module.to_string(move)))
                      for move in items(self.actions)]
        self.moment = None

    def parts(self, value, ctx):
        now = moment(self.state)
        if now is None or now != self.moment:
            self.moment = now
            self.legal = [item for item in self.items if prepare(self.state, item, 1) is not None]
        return [(item, value) for item in self.legal]

    def measure(self, value, ctx):
        return super().measure(value, ctx.restyled(self.style))

    def draw(self, surface, value, ctx):
        super().draw(surface, value, ctx.restyled(self.style))

    def arrange(self):
        self.columns = [self.sizes[i:i + self.rows] for i in range(0, len(self.sizes), self.rows)]
        widths = [max(width for width, _ in column) for column in self.columns]
        heights = [sum(height for _, height in column) + self.gap * (len(column) - 1)
                   for column in self.columns]
        width = sum(widths) + self.gap * max(0, len(widths) - 1)
        self.widths = widths
        return (width, max(heights, default=0))

    def place(self, rect):
        super().place(rect)
        x = self.rect.x
        for c, column in enumerate(self.columns):
            y = self.rect.y
            for r, (width, height) in enumerate(column):
                child, _ = self.shown[c * self.rows + r]
                child.place((x, y, self.widths[c], height))
                y += height + self.gap
            x += self.widths[c] + self.gap


class WithActionList(Row):
    """The interface of the game with the list of legal actions beside it."""

    def __init__(self, root, state):
        Node.__init__(self, ())
        self.nodes = [(root, same), (ActionList(state), same)]


# ---- clicks


def draw_child(child, surface, value, ctx):
    """Draws child, then marks it if a click on it is legal now."""
    inspect = ctx.inspectable is not None and hasattr(child, "ui_source")
    if inspect and not isinstance(child, ContentButton):
        ctx.inspectable.append(child)
    child.frame = ctx.frame
    child.draw(surface, value, ctx)
    # The whole face of an action button, including its caption, is one target.
    if inspect and isinstance(child, ContentButton):
        ctx.inspectable.append(child)
    child.after = len(ctx.blockers)
    if ctx.state is not None and child.is_selected(ctx.state):
        child.outline(surface, ctx.theme.selected, 3)
    if not child.buttons:
        return
    ctx.targets.append(child)
    if not any(child.buttons):
        # only the mouse over it matters
        return
    if ctx.state is None or not ctx.marks or not child.marked:
        return
    enabled = {b for b in child.buttons if b and prepare(ctx.state, child, b) is not None}
    if not enabled and child.shaded:
        rounded(surface, tuple(pygame.Color(ctx.theme.background))[:3] + (165,), child.rect, child.corner or 0)
    if 1 in enabled:
        child.outline(surface, ctx.theme.active, 2)
    if 3 in enabled:
        # Keep the second cue visible when both buttons are legal.
        child.outline(surface, ctx.theme.secondary, 2, inset=2)


def prepare(state, node, button):
    """What clicking node with button would do now, or None when it is not
    legal, as nothing is while a program has the turn."""
    if state.is_done() or getattr(state, "busy", False):
        return None
    effect = node.action(state, button)
    if effect is None or callable(effect):
        return effect
    return effect if state.can_apply(effect) else None


def covers(node, pos):
    """Whether node is under pos in the window."""
    frame = node.frame
    if frame is None:
        return node.rect.collidepoint(pos)
    x, y = frame.local(pos)
    return ((frame.clip is None or frame.clip.collidepoint(pos))
            and node.rect.left <= x < node.rect.right and node.rect.top <= y < node.rect.bottom)


def reaches(ctx, node, pos):
    """Whether the mouse at pos is over node, with no InputBlocking
    between."""
    return covers(node, pos) and not any(covers(blocker, pos) for blocker in ctx.blockers[node.after:])


def place_of(node):
    """Where node is in the window, without what a Viewport cuts off."""
    return node.rect if node.frame is None else node.frame.outside(node.rect)


def outline(surface, ctx, node, color, width):
    """Marks node with a line, over the finished frame."""
    frame = node.frame
    if frame is None:
        node.outline(surface, color, width)
        return
    before = surface.get_clip()
    if frame.clip is not None:
        surface.set_clip(frame.clip.clip(before))
    node.outline(Zoomed(surface, frame), color, width)
    surface.set_clip(before)


def hit(ctx, pos, button, state):
    """The topmost widget under pos where a click with button is legal now,
    with what the click would do, so that a unit standing on a square does
    not hide the moves of the square."""
    for node in reversed(ctx.targets):
        if button in node.buttons and reaches(ctx, node, pos):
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
        if hasattr(state, "version"):
            state.version += 1
    else:
        state.step(effect)
    return True


def look_at(ctx, state, pos):
    """Makes the OnHover of the topmost widget under pos that has one, or
    of none when pos is None. Returns whether it changed the selection."""
    pointed = None
    for node in reversed(ctx.targets) if pos is not None else ():
        if 0 in node.buttons and reaches(ctx, node, pos):
            effect = node.action(state, 0)
            if effect is not None:
                pointed = effect.pointed
                changed = selected(state, pointed[0]) != pointed[1]
                effect()
            break
    hint = hint_at(ctx, pos)
    over = hint and (tuple(hint[0].rect), hint[0].frame and tuple(place_of(hint[0])))
    if pointed != ctx.pointed or over != ctx.over:
        ctx.pointed, ctx.over, ctx.since = pointed, over, time.monotonic()
    return pointed is not None and changed


def hint_at(ctx, pos):
    """The topmost WithTooltip under pos, with its value and its context, or
    None."""
    if pos is None:
        return None
    return next((found for found in reversed(ctx.hints) if reaches(ctx, found[0], pos)), None)


def draw_tooltips(surface, ctx, pos):
    """Draws over the frame the tooltips of what the mouse, at pos, rests
    on."""
    if time.monotonic() - ctx.since < ctx.tooltip_delay:
        return
    hint = hint_at(ctx, pos)
    if hint is not None:
        node, value, styled = hint
        node.show(surface, value, styled, pos)
    if ctx.pointed is None:
        return
    for tooltip, (value, styled) in list(ctx.tooltips.items()):
        if tooltip.selection == ctx.pointed[0]:
            tooltip.show(surface, value, styled, pos)


def hover(surface, ctx, pos):
    for button in (1, 3):
        node, effect = hit(ctx, pos, button, ctx.state)
        if node is not None:
            outline(surface, ctx, node, ctx.theme.hover, 3)
            return True
    return False


# ---- players that are not at the mouse

CHANCE = -1


def current_player(state):
    """The player who has the turn, CHANCE when nobody does, or None when
    the game is over."""
    if state.is_done():
        return None
    function = getattr(state.module, "get_current_player", None)
    return 0 if function is None else as_number(function(state.state))


def rulebook_player(module, name, seed=None):
    """The player that the function name of the game chooses for. It takes a
    copy of the game, the player who has the turn and a random number, and
    returns an AnyGameAction."""
    takes = [[getattr(kind, "__name__", str(kind)) for kind in module.signatures[overload]]
             for overload in getattr(module, "wrappers", {}).get(name, ())]
    game = game_types(module).name
    if [f"Any{game}Action", game, "int", "int"] not in takes:
        raise ValueError(f"rl:{name} needs a function "
                         f"{name}({game} game, Int player, Int random) -> Any{game}Action in the game")
    choose = getattr(module, exported(name))
    generator = random.Random(seed)
    return lambda state: choose(state.state.clone(), current_player(state), generator.randrange(2**31))


class Players:
    """Plays the turns of chance, at random, and those of the seats given to
    a program, a function from the state to one of its legal actions. Each
    move comes after delay frames, while which nothing can be clicked.
    Without chance, its turns are left to the mouse."""

    def __init__(self, state, seats=None, delay=15, seed=None, chance=True):
        self.state = state
        self.seats = dict(seats or {})
        self.random = random.Random(seed)
        if chance:
            self.seats.setdefault(CHANCE, lambda state: self.random.choice(state.legal_actions))
        self.delay = delay
        self.waited = 0
        self.update()

    def update(self):
        """The program that has the turn, or None."""
        program = self.seats.get(current_player(self.state))
        self.state.busy = program is not None
        return program

    def __call__(self):
        """Called once a frame."""
        program = self.update()
        if program is None:
            self.waited = 0
            return
        self.waited += 1
        if self.waited <= self.delay:
            return
        self.waited = 0
        action = program(self.state)
        if action is None or not self.state.can_apply(action):
            raise ValueError(f"the program of player {current_player(self.state)} "
                             "did not choose a legal action")
        self.state.step(action)
        self.update()


# ---- frames


def theme_of(root, theme=None):
    """theme with the colors that the game gives to its interface."""
    return replace(theme or Theme(), **root.theme)


def window_size(root, value, ctx, state=None):
    pad = ctx.theme.padding
    if state is not None:
        ctx.look(state)
    ctx.tooltips.clear()
    ctx.animations.clear()
    width, height = root.measure(value, ctx) or (0, 0)
    return (max(1, width + 2 * pad), max(1, height + 2 * pad))


def draw(surface, root, value, ctx, state=None):
    """Lays root out for value inside the padding of surface and draws it."""
    pad = ctx.theme.padding
    ctx.look(state)
    ctx.tooltips.clear()
    ctx.animations.clear()
    root.place(pygame.Rect((pad, pad), root.measure(value, ctx) or (0, 0)))
    ctx.targets.clear()
    if ctx.inspectable is not None:
        ctx.inspectable.clear()
    ctx.hints.clear()
    ctx.views.clear()
    ctx.blockers.clear()
    ctx.frame = None
    surface.fill(ctx.theme.background)
    root.draw(surface, value, ctx)


def run(root, state, step=None, title="rlc", theme=None, fps=30, frames=None, actions=False,
        viewer=None, assets=".", players=None, hotseat=False, animations=True, reload_ui=None, editor_mode=False):
    """Shows state until the window is closed or, when given, for frames
    frames, calling step before each frame without a move. With actions,
    the list of legal actions is shown beside the game. The A key shows or
    hides it. viewer is the player who looks, as in Context, assets the
    directory of the pictures, and players a Players, called before each
    frame. Without animations, nothing of an Animation is
    shown, and nothing glides."""
    pygame.display.init()
    pygame.font.init()
    try:
        ctx = Context(theme or theme_of(root), state, viewer, Pictures(assets))
        if editor_mode:
            from . import editor
            session = editor.VimSession()
            ctx.inspectable = []
        if animations:
            animate(ctx, state)
        else:
            ctx.clock.moving = False
        listed = None
        def shown():
            nonlocal listed
            if not actions:
                return root
            if listed is None:
                listed = WithActionList(root, state)
            return listed
        from .hotseat import Hotseat
        handoff = Hotseat(state, ctx, players) if hotseat else None

        def reload_if_ready():
            nonlocal root, listed, ctx, mouse
            candidate = reload_ui()
            if candidate is None:
                return
            # Validate layout and drawing before replacing any live widgets.
            fresh = Context(theme or theme_of(candidate), state, ctx.viewer, Pictures(assets))
            if editor_mode:
                fresh.inspectable = []
            fresh.clock.moving = animations
            panel = WithActionList(candidate, state) if actions else None
            tree = panel if actions else candidate
            preview = pygame.Surface(window_size(tree, state.state, fresh, state))
            draw(preview, tree, state.state, fresh, state)
            mouse = Mouse(fresh)
            root, listed, ctx = candidate, panel, fresh
            if handoff:
                handoff.ctx = ctx
            if animations:
                animate(ctx, state)
            return True

        def size():
            if handoff:
                handoff.update()
                return handoff.size(shown())
            return window_size(shown(), state.state, ctx, state)

        def paint():
            if handoff:
                handoff.paint(surface, shown())
            else:
                draw(surface, shown(), state.state, ctx, state)

        requested = size()
        surface = pygame.display.set_mode(requested)
        # Repeating set_mode can raise and reposition the window on every
        # change of text width or number of legal actions.
        try:
            from pygame._sdl2 import Window
            window = Window.from_display_module()
        except (ImportError, AttributeError):
            window = None
        pygame.display.set_caption(title)
        clock = pygame.time.Clock()
        mouse = Mouse(ctx)
        paint()
        count = 0
        while frames is None or count < frames:
            events = pygame.event.get()
            if any(event.type == pygame.QUIT for event in events):
                break
            refit = any(event.type == pygame.KEYDOWN and event.key == pygame.K_a for event in events)
            if refit:
                actions = not actions
            inspecting = editor_mode and pygame.key.get_mods() & pygame.KMOD_CTRL
            if inspecting and not (handoff and handoff.covered):
                events = [event for event in events if not editor.consume(ctx, event, session)]
            clicks = filter(None, map(mouse.click, events))
            moved = any((handoff.click(event) if handoff else dispatch(ctx, state, event)) for event in clicks)
            if players:
                players()
            if step and not moved:
                step()
            if reload_ui and not (handoff and handoff.covered):
                try:
                    refit = reload_if_ready() or refit
                except Exception as error:
                    print(f"rlc-pygame: UI reload failed: {error}", file=sys.stderr)
            wanted = size()
            # Keep space for transient content between moves. A new layout
            # or an explicit action-list toggle can shrink the window again.
            if not refit:
                wanted = tuple(max(old, new) for old, new in zip(requested, wanted))
            if wanted != requested:
                requested = wanted
                if window is not None:
                    window.size = wanted
                    pygame.event.pump()
                    surface = pygame.display.get_surface()
                elif pygame.key.get_focused():
                    surface = pygame.display.set_mode(wanted)
                else:
                    requested = surface.get_size()
            pos = pygame.mouse.get_pos() if pygame.mouse.get_focused() else None
            mouse.glide.step()
            if not inspecting:
                look_at(ctx, state, pos)
            paint()
            if inspecting and pos is not None and not (handoff and handoff.covered):
                editor.highlight(surface, ctx, pos)
            elif pos is not None:
                hover(surface, ctx, pos)
                draw_tooltips(surface, ctx, pos)
            pygame.display.flip()
            clock.tick(max(fps, 60) if mouse.glide.view else fps)
            count += 1
        return surface.copy()
    finally:
        state.before_step = None
        pygame.quit()
