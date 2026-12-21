#
# This file is part of the RLC project.
#
# RLC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 2 as published by the Free Software Foundation.
#
# RLC is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with RLC. If not, see <https://www.gnu.org/licenses/>.
#
"""Shows RLC games with pygame, with the widgets that stdlib/ui/pygame.rl
generates. See play_ui.py for the rlc-pygame command."""
from .nodes import (
    Theme, Context, Label, Cell, Column, Row, Field, Fields, Grid, Layers, List, Scatter,
    Style, Titled, Button, as_text, names, text,
)
from .app import run, draw
from .events import Binding, Click, Interactive, ReadField, ReadIndex, dispatch
