MicroPython for a participant's script (HF150 companion)
=========================================================

micropython_embed/   MicroPython 1.26.1, the package its "embed" port generates
                     (make -f micropython_embed.mk, with MICROPYTHON_TOP at a v1.26.1 checkout
                     and this folder's mpconfigport.h). MIT licence: micropython_embed/LICENSE.
                     port/embed_util.c and port/mphalport.c were taken out: pyrun.c does their work.
mpconfigport.h       what is built in and what is left out (no files, no import, no sleep, no threads).
pyrun.c / pyrun.h    the only door between MicroPython and the companion: load a script, run one
                     turn of it, stop it from outside, and the words a script has (sees, left, ...).
library.json         tells PlatformIO which files to compile.

One change was made inside micropython_embed/ after generating it:
  py/objrange.c, range_it_iternext(): it looks at the "stop from outside" flag, so that a loop
  over a range that runs inside C (sum(range(1000000000))) can be stopped like any other.
Generating the package again removes that change: put it back, or tests/test_core.py
(t_python_never_returns) fails.

The same files are compiled for the tests on a computer by tests/build_py.sh.
