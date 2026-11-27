"""re/tests: the byte-level relink tests (test_relink_*.py, test_icf_want_from_image.py) compile the game sources and compare the result
with the original binaries.  Since stage 2 drops the byte-identical builds (2026-11-27,
docs/stability/WRITING_FIXES.md), the sources on SH3-Premodernization change on purpose, so those tests run
only where the sources are still the reconstruction's: tag v1.3 and the branch
SH3-Premodernization-Precrashfix.  Set SH3_REFERENCE_TESTS=1 to run them anyway (e.g. in a checkout of v1.3).
"""
import os

import pytest

# the tests that relink the byte-level layouts and compare with the original images
REFERENCE_PREFIX = ('test_relink_', 'test_icf_want_from_image')


def pytest_collection_modifyitems(config, items):
    if os.environ.get('SH3_REFERENCE_TESTS') == '1':
        return
    skip = pytest.mark.skip(reason='byte-level reference test: runs on tag v1.3 / SH3-Premodernization-Precrashfix '
                                   '(SH3_REFERENCE_TESTS=1 to force)')
    for item in items:
        if os.path.basename(str(item.fspath)).startswith(REFERENCE_PREFIX):
            item.add_marker(skip)
