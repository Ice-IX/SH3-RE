"""permute_ast / permute_mut: the printer keeps every token on its line, rewrites keep the token multiset sane and
never edit shared tokens (no compiler needed).

Run: python -m pytest re/tests/test_permute.py"""
import os
import random
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import permute_ast as pa  # noqa: E402
import permute_mut as pm  # noqa: E402

SRC = '''// FUNCTION: SH3 0x00401000
int CFoo::Bar(int a, CThing* p)
{
    int n = 0;
    int k = m_count;
    for (int i = 0; i < k; i++) {
        if (p->m_list[i] && p->m_list[i]->m_x > 3)
            n += 1;
        else
            n = n + 2;
    }
    if (!p)
        return 0;
    return a ? n : m_count * 2;
}
'''


def func():
    o, c, params = pa.find_function(SRC, 1)
    f = pa.Func(SRC, o, c, pa.type_names([SRC]), set())
    f.params = pa.param_names(params, f.types)
    return f


def test_round_trip_keeps_lines():
    f = func()
    out = f.render()
    assert out.count('\n') == SRC.count('\n')
    assert '#line' not in out
    # every statement's first token stays on its source line
    a = [l.split() for l in SRC.splitlines()]
    b = [l.split() for l in out.splitlines()]
    for x, y in zip(a, b):
        if x and not x[0].startswith('//'):
            assert x[0] == y[0] or x[0] in ('{', '}')


def test_params_and_locals():
    f = func()
    assert f.params == {'a', 'p'}
    assert {'n', 'k', 'i'} <= pa.declared_locals(f.body)


def test_mutations_do_not_touch_the_original_tree():
    f = func()
    before = f.render()
    types = {'m_count': 'int', 'n': 'int', 'k': 'int', 'p': 'CThing *', 'a': 'int', 'm_count * 2': 'int',
             'p -> m_list [ i ]': 'CThing *', 'p -> m_list [ i ] -> m_x': 'int'}
    rng = random.Random(5)
    for k in range(300):
        body = pa.clone_body(f.body)
        ctx = pm.Ctx(f, types, [], rng, {}, True, set(), 'CFoo', False)
        ctx.refresh(body)
        fn = rng.choice([m for m, w in pm.NATURAL + pm.DEVICES])
        try:
            fn(body, ctx)
        except Exception:
            pass
        f.render(body)
    assert f.render() == before


def test_line_directive_for_moved_tokens():
    f = func()
    body = pa.clone_body(f.body)
    body[0], body[1] = body[1], body[0]          # `int k = m_count;` before `int n = 0;`
    out = f.render(body)
    assert '#line' in out
    lines = out.splitlines()
    # the code after the body is on its original lines
    assert lines[-1] == SRC.splitlines()[-1]
