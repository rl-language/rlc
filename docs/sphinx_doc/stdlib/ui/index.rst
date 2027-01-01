User interfaces
===============

For a working example, start with the :doc:`game interface guide <../../game-interfaces>`.

* Import ``ui.scene`` to write the interface of a game. It imports :doc:`drawable`, :doc:`event`, :doc:`ui_value` and :doc:`theme`.
* To write a widget of your own, start with :doc:`emittable` and :doc:`emitter`.
* The other modules generate the interface: :doc:`interface` calls them.
* Import ``ui.show`` to write how a widget of your own looks as text.

The before and after pictures isolate each feature in a small game. Some pairs
show a change to the layout. Others show the same screen before and after an
action or at two points in an animation. The examples use artwork from the
guide and sometimes smaller dimensions to fit both views on the page.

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
   screen_layout
   show
   targets
