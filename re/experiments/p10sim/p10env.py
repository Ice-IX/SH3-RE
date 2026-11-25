"""p10env.py: P10_PROGRESS=DIR points the report reader (progress.PROGRESS: emucheck's names and bindings of the
original) at a private copy of re/progress that ltcgmatch refreshes (SH3MATCH_PROGRESS=DIR), so the harness
sees the bindings of the current tree without writing the shared reports.  Imported by the p10sim tools."""
import os
import sys

sys.path.insert(0, os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools')))
import progress  # noqa: E402

if os.environ.get('P10_PROGRESS'):
    progress.PROGRESS = os.environ['P10_PROGRESS']
