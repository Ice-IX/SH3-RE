"""Relink directory for the analysis tools: never a silently stale one.

The ICF and residue tools used to default to E:\\SH3\\build\\relink\\<layout>, the --out directory
of whoever last ran relink.py there. That directory is not refreshed by edits to the sources, so a
tool run without an explicit build modelled old objects without saying so (2026-11-04: anim and
StateMachineCtl ICF searches on 2-day-old objects; docs/decomp-guide.md "Stale build directories").

build_dir(layout, given, envvar) returns, in this order:
  * `given` (an explicit --build / argument),
  * the directory named by the environment variable `envvar`, if set,
  * a fresh private relink of re/layouts/<layout>.py (icf_want_from_image.relink_private: under
    E:\\SH3\\build\\relink\\tmp, removed at exit), made once per process and announced on stderr.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
_cache = {}


def build_dir(layout, given=None, envvar=None):
    """The relink directory to analyse (order of precedence in the module doc)."""
    if given:
        return given
    if envvar and os.environ.get(envvar):
        return os.environ[envvar]
    if layout not in _cache:
        sys.path.insert(0, HERE)
        import icf_want_from_image as W
        sys.stderr.write('freshbuild: relinking layouts/%s.py into a private directory '
                         '(pass --build DIR to reuse one)\n' % layout)
        _cache[layout] = W.relink_private(layout)
    return _cache[layout]


class Lazy(os.PathLike):
    """A module-level default build directory resolved on first use (os.fspath / str): the tools'
    `BUILD = ...` constants.  Assigning a real path to the module constant still overrides it."""

    def __init__(self, layout, envvar=None):
        self.layout, self.envvar = layout, envvar

    def __fspath__(self):
        return build_dir(self.layout, None, self.envvar)

    def __str__(self):
        return self.__fspath__()

    def __repr__(self):
        return 'freshbuild.Lazy(%r)' % self.layout
