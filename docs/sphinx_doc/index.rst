Rulebook documentation
======================

Rulebook lets you describe a turn as a sequence of decisions. An action function
pauses when it needs input. The caller can check a proposed move against the
current rules before resuming the function. A graphical client and a learning
agent can drive the same simulation.

Start with the :doc:`language_tour` to see how action functions work.

Build a game
------------

Follow a turn from the rules to the screen in :doc:`game-interfaces`.
See :doc:`ui_gameplay` for ways to separate input and rendering from the
simulation, or explore a complete example in :doc:`4hammer`.

Train an agent
--------------

Use the :doc:`environment tutorial <tutorial>` to define a game and score
its outcomes. If you already have a training loop, the
:doc:`Gym guide <gym_tutorial>` shows how to obtain observations, mask
illegal actions and compute rewards in Python.

.. toctree::
   :maxdepth: 1
   :caption: Concepts

   language_tour
   the_inversion_of_control_problem
   project_rationale

.. toctree::
   :maxdepth: 2
   :caption: Games and interfaces

   game-interfaces
   ui_gameplay
   4hammer
   board_games

.. toctree::
   :maxdepth: 2
   :caption: Reinforcement learning

   tutorial
   gym_tutorial

.. toctree::
   :maxdepth: 1
   :caption: Tools and integration

   rlc
   building
   interoperating

.. toctree::
   :maxdepth: 2
   :caption: Reference

   language-reference
   stdlib/index
