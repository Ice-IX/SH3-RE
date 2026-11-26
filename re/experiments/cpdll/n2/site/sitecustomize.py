"""N2: with this directory on PYTHONPATH and N2CP set (n2cp.py's config, JSON text or a file), every process
that imports emucheck gets n2cp.apply() right after the import (the subprocess harnesses p8sim / p10sim ec.py).
Without N2CP nothing is changed.  If another sitecustomize (kbool's branch recorder) is needed as well, this
one loads it after itself when N2CP_CHAIN names its directory."""
import os
import sys

if os.environ.get('N2CP'):
    import importlib.abc
    import importlib.machinery

    _HERE = os.path.dirname(os.path.abspath(__file__))

    class _Finder(importlib.abc.MetaPathFinder):
        def find_spec(self, name, path, target=None):
            if name != 'emucheck':
                return None
            spec = importlib.machinery.PathFinder.find_spec(name, path)
            if spec is None:
                for p in sys.path:      # (emucheck is imported from re/tools put on sys.path by the harness)
                    spec = importlib.machinery.PathFinder.find_spec(name, [p])
                    if spec:
                        break
            if spec is None:
                return None
            real = spec.loader

            class _Loader(importlib.abc.Loader):
                def create_module(self, s):
                    return real.create_module(s)

                def exec_module(self, module):
                    real.exec_module(module)
                    sys.path.insert(0, os.path.dirname(_HERE))
                    import n2cp
                    n2cp.apply(module, n2cp.from_env())
                    if os.environ.get('N2CP_COV'):     # the executed cave / helper addresses, appended at exit
                        import atexit
                        import json
                        n2cp.CUR['cov'] = {}

                        def _dump():
                            with open(os.environ['N2CP_COV'], 'a') as fh:
                                fh.write(json.dumps({k: sorted(v) for k, v in n2cp.CUR['cov'].items()}) + '\n')
                        atexit.register(_dump)
            spec.loader = _Loader()
            return spec

    sys.meta_path.insert(0, _Finder())

if os.environ.get('N2CP_CHAIN'):
    import importlib.util
    _s = importlib.util.spec_from_file_location('_chained_site', os.path.join(os.environ['N2CP_CHAIN'],
                                                                              'sitecustomize.py'))
    _m = importlib.util.module_from_spec(_s)
    _s.loader.exec_module(_m)
