What starts a game
==================

The compiler loads these files by itself, for the options with their names:
``--interpret=show`` uses :doc:`show`, ``--fuzz-mode=legal`` uses :doc:`fuzz_legal` and
``--entry=learn`` uses :doc:`learn`. See :doc:`the options of rlc <../../rlc>`.

To write a fuzz mode of your own, start with :doc:`fuzz_legal` and :doc:`fuzzer_choices`.

.. toctree::
   :maxdepth: 1

   fuzz_legal
   fuzzer_choices
   fuzz_bytes
   fuzz_ui
   show
   play_ui
   pygame
   canvas
   learn
