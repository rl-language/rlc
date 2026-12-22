Standard library
================

Use dotted module names in an ``import`` statement. For example,
``import collections.vector`` makes ``Vector`` available. The final
``.rl`` in a page title is the source file extension.

* **Store data** with :doc:`collections/vector`, :doc:`collections/dictionary` and :doc:`string`.
* **Represent choices** with :doc:`bounded_arg` and :doc:`enum_utils`.
* **Read and replay actions** with :doc:`action`.
* **Report errors in a generator** with :doc:`diagnostics`.
* **Inspect and serialize state** with :doc:`serialization/print` and :doc:`serialization/to_byte_vector`.
* **Build an environment** with :doc:`machine_learning` and :doc:`../gym_tutorial`.
* **Generate an interface** with :doc:`ui/index` and the :doc:`game interface guide <../game-interfaces>`.

These pages cover selected modules. For the complete source tree, see the
`stdlib directory <https://github.com/rl-language/rlc/tree/master/stdlib>`_.

.. toctree::
   :maxdepth: 1
   :caption: Contents:
   :glob:

   ./*/index
   ./*
