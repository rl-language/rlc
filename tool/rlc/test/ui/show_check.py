"""Checks that every widget of stdlib/ui/drawable.rl can be shown as text: it
needs a show in stdlib/ui/show.rl.

    show_check.py STDLIB
"""
import re
import sys
from pathlib import Path

folder = Path(sys.argv[1]) / "ui"
classes = re.findall(
    r"^cls(?:<.*>)? (\w+):\n((?:    .*\n|\n)*)",
    (folder / "drawable.rl").read_text(),
    re.M,
)
widgets = {name for name, body in classes if "    fun _is_drawable():" in body}
text = (folder / "show.rl").read_text()
shown = set(re.findall(r" show\(Screen<A> screen, G game, (\w+)", text))
assert len(widgets) > 30, widgets
missing = sorted(widgets - shown)
if missing:
    sys.exit("no show in ui/show.rl for " + ", ".join(missing))
