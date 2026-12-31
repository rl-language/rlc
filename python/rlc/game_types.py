#
# Copyright 2024 Massimo Fioravanti
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#   http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
"""What the wrapper of a program calls the types of a game. An action called play
that returns a Game has the actions AnyGameAction, and the names of the others
follow the class that the action returns."""


class GameTypes:
    def __init__(self, module, action="play"):
        self.module = module
        self.action = action
        starts = [overload for overload in module.wrappers.get(action, ())
                  if len(module.signatures[overload]) == 1]
        if not starts:
            raise ValueError(f"the program has no action {action} without arguments")
        self.start = starts[0]
        self.Game = module.signatures[self.start][0]
        self.name = self.Game.__name__

    def _type(self, name):
        kind = getattr(self.module, name, None)
        if kind is None:
            raise ValueError(f"the action {self.action} needs @classes")
        return kind

    @property
    def AnyAction(self):
        """The class that holds any action of the game."""
        return self._type(f"Any{self.name}Action")

    @property
    def ResumptionAction(self):
        """The class with the groups of actions that the game can wait for."""
        return self._type(f"Resumption{self.name}Action")

    @property
    def ActionVector(self):
        return self._type(f"VectorTAny{self.name}ActionT")

    @property
    def AnyValidators(self):
        """The class that holds the validators of any action of the game."""
        return self._type(f"Any{self.name}Validators")

    @property
    def RandomActions(self):
        """The class that random_action takes, to find legal actions."""
        for overload in self.module.wrappers["random_action"]:
            kinds = self.module.signatures[overload]
            if self.Game in kinds:
                return next(kind for kind in kinds if kind.__name__.startswith("RandomActions"))
        raise ValueError(f"the action {self.action} has no random_action")

    def function(self, mangled):
        """The function with this mangled name, in which {game} is the class of
        the game, or None."""
        return getattr(self.module, mangled.replace("{game}", self.name), None)


def game_types(module):
    """The types of the game that the program was loaded for."""
    known = getattr(module, "_game_types", None)
    if known is None:
        known = module._game_types = GameTypes(module)
    return known
