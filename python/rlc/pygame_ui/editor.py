"""Source navigation for the optional pygame_editor generator."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

import pygame

from .base import outline, reaches


def located(make, path, scene, *events):
    """Keep the source of each use separate from the shared widget class."""
    rules = dict(events)

    def build(indices):
        node = make(indices)
        node.ui_source = (path, scene, rules)
        return node

    return build


def editor_command(location):
    """Build the platform-specific launcher arguments for an RLC source position."""
    file, line, column = location.rsplit(":", 2)
    file = str(Path(file).resolve())
    line, column = int(line), int(column)
    setting = os.getenv("RLC_EDITOR") or os.getenv("VISUAL") or os.getenv("EDITOR")
    if not setting:
        if sys.platform == "win32":
            return ["explorer.exe", file]
        return ["open" if sys.platform == "darwin" else "xdg-open", file]
    command = shlex.split(setting)
    if not command:
        raise ValueError("empty editor command")
    name = Path(command[0]).stem.lower()
    if name in ("code", "code-insiders", "codium"):
        return command + ["--goto", f"{file}:{line}:{column}"]
    if name in ("vi", "vim", "nvim", "gvim", "mvim"):
        command += [f"+normal! {line}G{column}|", "--", file]
        if name in ("gvim", "mvim"):
            return command
        if sys.platform == "win32":
            return ["wt.exe", *command]
        if sys.platform == "darwin":
            script = ('on run argv\n tell application "Terminal" to do script (item 1 of argv)'
                      '\n tell application "Terminal" to activate\nend run')
            return ["osascript", "-e", script, shlex.join(command)]
        for terminal, flag in (("x-terminal-emulator", "-e"), ("gnome-terminal", "--"),
                               ("konsole", "-e"), ("xterm", "-e")):
            if shutil.which(terminal):
                return [terminal, flag, *command]
        if sys.stdin and sys.stdin.isatty():
            return command
        raise OSError("no terminal emulator found for Vim")
    return command + [file]


def target(ctx, pos, event=False):
    """Prefer the innermost visible widget, including disabled actions."""
    for node in reversed(ctx.inspectable):
        path, scene, rules = node.ui_source
        location = (rules.get(1) or rules.get(3) or rules.get(0)) if event else scene
        if location and reaches(ctx, node, pos):
            return node, location
    return None, None


def consume(ctx, event):
    if event.type != pygame.MOUSEBUTTONDOWN or event.button not in (1, 3):
        return False
    _, location = target(ctx, event.pos, event.button == 3)
    if location:
        try:
            subprocess.Popen(editor_command(location))
        except (OSError, ValueError) as error:
            print(f"rlc-pygame: cannot open {location}: {error}", file=sys.stderr)
    return True


def highlight(surface, ctx, pos):
    node, location = target(ctx, pos)
    if node is None:
        return
    outline(surface, ctx, node, ctx.theme.hover, 3)
    path = node.ui_source[0]
    for i, index in enumerate(node.indices):
        path = path.replace(f"[i{i}]", f"[{index}]")
    labels = [type(node).__name__, path, os.path.basename(location)]
    _, event = target(ctx, pos, True)
    if event:
        labels.append("Event  " + os.path.basename(event))
    images = [ctx.render(label, 0.65) for label in labels]
    scale = min(1, max(1, surface.get_width() - 12) / max(i.get_width() for i in images),
                max(1, surface.get_height() - 12) / sum(i.get_height() for i in images))
    if scale < 1:
        images = [pygame.transform.smoothscale(i, (max(1, int(i.get_width() * scale)),
                                                   max(1, int(i.get_height() * scale)))) for i in images]
    box = pygame.Rect(pos[0] + 12, pos[1] + 12, max(i.get_width() for i in images) + 12,
                      sum(i.get_height() for i in images) + 12)
    box.clamp_ip(surface.get_rect())
    pygame.draw.rect(surface, ctx.theme.background, box)
    pygame.draw.rect(surface, ctx.theme.hover, box, 1)
    y = box.top + 6
    for image in images:
        surface.blit(image, (box.left + 6, y))
        y += image.get_height()
