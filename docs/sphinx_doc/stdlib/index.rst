Standard library
================

Use dotted module names in an ``import`` statement. For example,
``import collections.vector`` makes ``Vector`` available.

* **Store data** with :doc:`collections/vector`, :doc:`collections/dictionary` and :doc:`string`.
* **Represent choices** with :doc:`bounded_arg` and :doc:`enum_utils`.
* **Read and replay actions** with :doc:`action`.
* **Report errors in a generator** with :doc:`diagnostics`.
* **Inspect and serialize state** with :doc:`serialization/print` and :doc:`serialization/to_byte_vector`.
* **Hide information from players** with :doc:`hidden`.
* **Build an environment** with :doc:`observation`, :doc:`enumeration` and :doc:`../gym_tutorial`.
* **Fuzz a game** with :doc:`entry/index` and the :doc:`language tour <../language_tour>`.
* **Generate an interface** with :doc:`ui/index` and the :doc:`game interface guide <../game-interfaces>`.

.. toctree::
   :hidden:
   :maxdepth: 1
   :glob:

   ./*/index
   ./*

.. rubric:: Modules

.. include:: modules.md
   :parser: myst_parser.sphinx_

These pages are written from the comments of the `source of the library
<https://github.com/rl-language/rlc/tree/master/stdlib>`_.
