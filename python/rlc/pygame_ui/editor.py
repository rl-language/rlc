"""Source navigation for the optional pygame_editor generator."""
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import monotonic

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


class ButtonLocations:
    """Resolve the button list inside a scene rule or a named layout."""
    def __init__(self):
        # Each generated module gets a fresh index, including on hot reload.
        self.files = {}

    @staticmethod
    def index(file):
        try:
            text = Path(file).read_text(encoding="utf-8")
        except (OSError, UnicodeError):
            return {}
        # Preserve offsets while ignoring captions and commented-out buttons.
        text = re.sub(r'"(?:\\.|[^"\\])*"|#[^\n]*',
                      lambda m: re.sub(r'[^\n]', ' ', m.group()), text)
        entries = {}
        for match in re.finditer(r'\b(ActionButtons|LegalButtons)\s*<([^<>]*)>', text):
            line = text.count("\n", 0, match.start()) + 1
            column = match.start() - text.rfind("\n", 0, match.start())
            for action in match[2].split(","):
                entries.setdefault((match[1], action.strip()), []).append((line, column))
        return entries

    def __call__(self, make, kind, action, scene):
        file, line, column = scene.rsplit(":", 2)
        if file not in self.files:
            self.files[file] = self.index(file)
        matches = self.files[file].get((kind, action), [])
        if matches:
            start = (int(line), int(column))
            row, col = next((pos for pos in matches if pos >= start), matches[0])
            scene = f"{file}:{row}:{col}"
        # The list supplies both the visual button and its implicit click.
        return located(make, action, scene, (1, scene))


# Terminal Vim often has timers but no +clientserver. Each game owns a
# private directory. Only the latest jump matters while the editor is busy.
_VIM_SCRIPT = r"""
if !exists('*timer_start') || !exists('*json_decode')
    finish
endif
let s:dir = expand('<sfile>:p:h')
let s:request = s:dir . '/jump'
function! s:Jump(timer) abort
    if !isdirectory(s:dir)
        call timer_stop(a:timer)
        return
    endif
    if !filereadable(s:request) || mode() !=# 'n'
        return
    endif
    let message = s:dir . '/reading'
    if rename(s:request, message) != 0
        return
    endif
    let [file, lnum, col] = json_decode(readfile(message)[0])
    call delete(message)
    if file !=# expand('%:p')
        execute 'hide edit ' . fnameescape(file)
    endif
    call cursor(lnum, col)
    normal! zvzz
endfunction
call writefile([string(getpid())], s:dir . '/pid')
call delete(s:dir . '/starting')
autocmd VimLeavePre * call delete(s:dir . '/pid')
call timer_start(100, function('s:Jump'), {'repeat': -1})
"""


class VimSession:
    def __init__(self):
        self.directory = None
        self.starting_until = 0

    def active(self, folder):
        try:
            pid = int((folder / "pid").read_text())
            if os.name == "posix":
                os.kill(pid, 0)  # Check that Vim survived even if the terminal detached.
            return True
        except (OSError, ValueError):
            return monotonic() < self.starting_until and (folder / "starting").exists()

    def send(self, file, line, column):
        """Return a startup script for a new editor, or queue a jump."""
        if self.directory:
            folder = Path(self.directory.name)
            if self.active(folder):
                pending = folder / "pending"
                pending.write_text(json.dumps([file, line, column]), encoding="utf-8")
                pending.replace(folder / "jump")
                return None
            self.directory.cleanup()
        self.directory = TemporaryDirectory(prefix="rlc-vim-")
        script = Path(self.directory.name) / "start.vim"
        (script.parent / "starting").touch()
        script.write_text(_VIM_SCRIPT, encoding="utf-8")
        self.starting_until = monotonic() + 3
        return str(script)


def editor_command(location, session=None):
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
        return command + ["--reuse-window", "--goto", f"{file}:{line}:{column}"]
    if name in ("vi", "vim", "nvim", "gvim", "mvim"):
        if session is not None and name != "vi":
            script = session.send(file, line, column)
            if script is None:
                return None
            command += ["-S", script]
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


def consume(ctx, event, session):
    if event.type != pygame.MOUSEBUTTONDOWN or event.button not in (1, 3):
        return False
    _, location = target(ctx, event.pos, event.button == 3)
    if location:
        try:
            command = editor_command(location, session)
            if command:
                subprocess.Popen(command)
        except (OSError, ValueError) as error:
            print(f"rlc-pygame: cannot open {location}: {error}", file=sys.stderr)
    return True


def tooltip_lines(ctx, labels, width):
    """Wrap even unbroken paths at the normal UI font size."""
    images = []
    for label in labels:
        if ctx.text_size(label)[0] <= width:
            images.append(ctx.render(label))
            continue
        while label:
            low, high = 1, len(label)
            while low < high:
                mid = (low + high + 1) // 2
                if ctx.text_size(label[:mid])[0] <= width:
                    low = mid
                else:
                    high = mid - 1
            images.append(ctx.render(label[:low]))
            label = label[low:]
    return images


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
    if event and event != location:
        labels.append("Event  " + os.path.basename(event))
    images = tooltip_lines(ctx, labels, surface.get_width() - 12)
    box = pygame.Rect(pos[0] + 12, pos[1] + 12, max(i.get_width() for i in images) + 12,
                      sum(i.get_height() for i in images) + 12)
    box.clamp_ip(surface.get_rect())
    pygame.draw.rect(surface, ctx.theme.background, box)
    pygame.draw.rect(surface, ctx.theme.hover, box, 1)
    y = box.top + 6
    for image in images:
        surface.blit(image, (box.left + 6, y))
        y += image.get_height()
