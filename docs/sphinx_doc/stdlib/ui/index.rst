User interfaces
===============

For a working example, start with the :doc:`game interface guide <../../game-interfaces>`.

* Import ``ui.scene`` to write the interface of a game. It imports :doc:`drawable`, :doc:`event`, :doc:`ui_value` and :doc:`theme`.
* To write a widget of your own, start with :doc:`emittable` and :doc:`emitter`.
* The other modules generate the interface: :doc:`interface` calls them.
* Import ``ui.show`` to write how a widget of your own looks as text.

.. toctree::
   :maxdepth: 1

   scene
   drawable
   event
   ui_value
   theme
   emittable
   emitter
   interface
   emit_shown
   emit_parts
   emit_actions
   emit_animations
   clicks
   signatures
   values
   call_now
   pending_events
   play
   screen
   show
   targets
