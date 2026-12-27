#
# This file is part of the RLC project.
#
# RLC is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License version 2 as published by the Free Software Foundation.
#
# RLC is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with RLC. If not, see <https://www.gnu.org/licenses/>.
#
"""Shows RLC games with pygame, with the classes that
stdlib/ui/interface.rl writes, which build on the widgets of base.py.
See play_ui.py for the rlc-pygame command."""
from .base import (
    ActionList, Context, Mouse, Pictures, Players, Theme, WithActionList, as_text, dispatch, draw, draw_tooltips, hover, look_at,
    rulebook_player, run, selected, selection, theme_of, window_size,
)
