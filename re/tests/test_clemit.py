"""Check tools/clemit.py (cl 13.10 function emission order) against the real compiler.

Run: python -m unittest E:/SH3/re/tests/test_clemit.py -v
Every case is a small synthetic TU.  Each test compiles it with the real flags and asserts
(1) the observed order of the code COMDATs (the rule the case documents) and
(2) that clemit's model (IL compile + simulation) predicts exactly that order.
Skipped when cl.exe is missing.  Takes a minute or two (4 cl runs per case).
"""
import os
import random
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(HERE), 'tools'))

import clemit  # noqa: E402
from clemit import short  # noqa: E402

HAVE_CL = os.path.exists(clemit.CL)
PRE = 'extern int g; int ext(int);\n'
O2 = '/nologo /c /O2 /MD /W3'


def run(src, flags=O2, pch_header=None, files=None):
    """Returns (real order as short names, predicted order as short names)."""
    fs = dict(files or {})
    pch = None
    if pch_header is not None:
        fs['StdAfx.h'] = PRE + pch_header
        fs['StdAfx.cpp'] = '#include "StdAfx.h"\n'
        fs['t.cpp'] = '#include "StdAfx.h"\n' + src
        pch = ('StdAfx.h', 'StdAfx.cpp')
    else:
        fs['t.cpp'] = PRE + src
    real, pred, il, info = clemit.case_model(fs, 't.cpp', flags, pch)
    shared = set(pred)
    return [short(n, 200) for n in real], [short(n, 200) for n in real if n in shared], \
        [short(n, 200) for n in pred]


@unittest.skipUnless(HAVE_CL, 'cl.exe not found')
class EmissionOrder(unittest.TestCase):
    maxDiff = None

    def check(self, src, expected=None, **kw):
        real, real_shared, pred = run(src, **kw)
        if expected is not None:
            self.assertEqual(real, expected, 'compiler behaviour changed')
        self.assertEqual(pred, real_shared, 'model differs from cl')
        return real

    # ---------------------------------------------------------------- deferral basics
    def test_forward_call_is_deferred(self):
        self.check('int c(int);\nint a() { return c(1)+1; }\nint b() { return 2; }\n'
                   'int c(int x) { return x*g + ext(x); }\nint d() { return 4; }\n',
                   ['b', 'c', 'd', 'a'])

    def test_declared_but_not_defined_is_not_waited_for(self):
        self.check('int a() { return ext(1); }\nint b() { return 2; }\n', ['a', 'b'])

    def test_address_taken_counts(self):
        self.check('int e(int);\nint (*a())(int) { return &e; }\nint b() { return 2; }\n'
                   'int e(int x) { return x*g+ext(x); }\n', ['b', 'e', 'a'])

    def test_end_phase_is_not_event_driven(self):
        # a becomes compilable right after e, but waits for the end of the TU
        self.check('int e(int);\nint a() { return e(1)+1; }\nint b() { return 2; }\n'
                   'int e(int x) { return x*g+ext(x); }\nint h() { return 5; }\n',
                   ['b', 'e', 'h', 'a'])

    def test_chain_and_sweeps(self):
        # deferred: a(x) b(y) x(z); y, z in place; sweep 1 emits b and x, sweep 2 emits a
        self.check('int x(int); int y(int); int z(int);\nint a() { return x(1)+1; }\n'
                   'int b() { return y(2)+2; }\nint x(int v) { return z(v)*g; }\n'
                   'int y(int v) { return v*g+ext(v); }\nint z(int v) { return v*g+ext(v+3); }\n',
                   ['y', 'z', 'b', 'x', 'a'])

    def test_sweep_is_gauss_seidel(self):
        # deferred list d, f, h: f waits for d, which the same sweep emits first
        self.check('int z(int); int d();\nint d() { return z(1); }\nint f() { return d()+1; }\n'
                   'int h() { return z(2)+2; }\nint z(int v) { return v*g+ext(v); }\n',
                   ['z', 'd', 'f', 'h'])

    def test_deep_chain(self):
        self.check('int x(int); int y(int); int z(int);\nint a() { return x(1)+y(1); }\n'
                   'int b() { return z(2)+2; }\nint x(int v) { return y(v)*g; }\n'
                   'int y(int v) { return z(v)*g+1; }\nint z(int v) { return v*g+ext(v+3); }\n',
                   ['z', 'b', 'y', 'x', 'a'])

    def test_recursion_is_not_deferred(self):
        self.check('int a(int x) { return x ? a(x-1)+ext(x) : 0; }\nint b() { return 2; }\n', ['a', 'b'])

    def test_mutual_recursion_back_edge(self):
        self.check('int q(int);\nint p(int x) { return x ? q(x-1)+1 : 0; }\nint b() { return 2; }\n'
                   'int q(int x) { return x ? p(x-1)+ext(2) : 0; }\nint d() { return 4; }\n',
                   ['p', 'b', 'q', 'd'])

    def test_cycle_with_outside_callee(self):
        self.check('int q(int); int r(int);\nint p(int x) { return x ? q(x-1)+r(x) : 0; }\n'
                   'int b() { return 2; }\nint q(int x) { return x ? p(x-1)+ext(2) : 0; }\n'
                   'int r(int x) { return x*g+ext(3); }\n', ['b', 'r', 'p', 'q'])

    def test_random_call_graphs(self):
        # random graphs with cycles and a permuted declaration order (DFS child order)
        for seed in range(6):
            rng = random.Random(seed)
            names = ['f%d' % i for i in range(9)]
            calls = {f: rng.sample(names, rng.randint(0, 3)) for f in names}
            decl = names[:]
            rng.shuffle(decl)
            src = ''.join('int %s(int);\n' % f for f in decl)
            for f in names:
                body = '+'.join(['ext(v+%d)' % names.index(f)] + ['%s(v+%d)' % (c, j) for j, c in enumerate(calls[f])])
                src += 'int %s(int v) { return g*(%s); }\n' % (f, body)
            # the model needs the declaration order for cycles
            real, real_shared, pred = run(src)
            il_order = names
            refs = {f: ['?%s@@YAHH@Z' % c for c in calls[f]] for f in names}
            order, _ = clemit.simulate(['?%s@@YAHH@Z' % f for f in il_order], {('?%s@@YAHH@Z' % k): v for k, v in refs.items()},
                                       decl=['?%s@@YAHH@Z' % f for f in decl])
            self.assertEqual([short(n) for n in order], real, 'seed %d' % seed)

    # ---------------------------------------------------------------- flags
    def test_flags_without_og_keep_source_order(self):
        src = 'int c(int);\nint a() { return c(1)+1; }\nint b() { return 2; }\nint c(int x) { return x*g+ext(x); }\n'
        real, _, _ = run(src, flags=O2 + ' /Og-')
        self.assertEqual(real, ['a', 'b', 'c'])
        real, _, _ = run(src, flags='/nologo /c /Od /MD')
        self.assertEqual(real, ['a', 'b', 'c'])

    def test_ob0_ob1_ob2_same_deferral(self):
        src = 'int c(int);\nint a() { return c(1)+1; }\nint b() { return 2; }\nint c(int x) { return x*g+ext(x); }\n'
        for ob in (' /Ob0', ' /Ob1', ' /Ob2'):
            self.check(src, ['b', 'c', 'a'], flags=O2 + ob)

    def test_noinline_and_forceinline(self):
        self.check('__declspec(noinline) int e(int);\nint a() { return e(1)+1; }\nint b() { return 2; }\n'
                   '__declspec(noinline) int e(int x) { return x*g+ext(x); }\n', ['b', 'e', 'a'])
        self.check('__forceinline int e(int);\nint a() { return e(1)+1; }\nint b() { return 2; }\n'
                   '__forceinline int e(int x) { return x*g+ext(x); }\n', ['b', 'e', 'a'])

    # ---------------------------------------------------------------- inline / static / templates
    def test_later_inline_defers_caller(self):
        self.check('inline int e(int);\nint a() { return e(1)+1; }\nint b() { return 2; }\n'
                   'inline int e(int x) { return x*g+ext(x); }\nint d() { return e(3); }\n',
                   ['b', 'e', 'd', 'a'])

    def test_inline_compiled_at_definition(self):
        self.check('inline int h(int x) { return ext(x)*g+ext(x+1); }\nint b() { return 2; }\n'
                   'int a() { return h(1)+1; }\n', ['h', 'b', 'a'])

    def test_inclass_inline_members_in_declaration_order(self):
        self.check('struct S { int k; int m(int x) { return ext(x)*g+k; } int n(int x) { return ext(x)*k; } };\n'
                   'int b() { return 2; }\nint a() { S s; return s.n(1)+s.m(2); }\n', ['S::m', 'S::n', 'b', 'a'])

    def test_static_function_later(self):
        self.check('static int e(int);\nint a() { return e(1)+1; }\nint b() { return 2; }\n'
                   'static int e(int x) { return x*g+ext(x); }\n', ['b', 'e', 'a'])

    def test_template_instances_at_end_in_first_use_order(self):
        self.check('template<class T> T tf(T x) { return (T)ext((int)x)*g; }\n'
                   'int a() { return (int)tf(1L)+1; }\nint b() { return tf((short)2); }\n'
                   'int c() { return tf(3); }\nint d() { return 5; }\n',
                   ['d', 'template tf', 'template tf', 'template tf', 'a', 'b', 'c'])

    def test_member_instances_follow_class_instantiation_order(self):
        # the member functions of class template instances come in the order the *classes*
        # were instantiated (here V<long> by struct S), not in the order of their first call
        # (StateMachine.dll: the engine classes defined before the action registry globals)
        t = ('template<class T> struct V { T v; int m(int x) { return (int)ext(x)*g + (int)v; } };\n')
        uses = 'int a(V<int>& p) { return p.m(1); }\nint b(V<long>& p) { return p.m(2); }\n'
        real, _, _ = run(t + uses)
        self.assertEqual([n for n in real if n == 'm'], ['m', 'm'])
        obj_a = clemit.compile_src(PRE + t + uses, flags=O2)
        obj_b = clemit.compile_src(PRE + t + 'struct S { V<long> x; };\n' + uses, flags=O2)
        self.assertEqual([n for n in clemit.obj_order(obj_a) if n.startswith('?m@')][0], '?m@?$V@H@@QAEHH@Z')
        self.assertEqual([n for n in clemit.obj_order(obj_b) if n.startswith('?m@')][0], '?m@?$V@J@@QAEHH@Z')

    def test_template_calling_template(self):
        self.check('template<class T> T t2(T x) { return (T)ext((int)x)*g; }\n'
                   'template<class T> T t1(T x) { return t2(x)*g+1; }\n'
                   'int a() { return t1(1); }\nint b() { return t2(2L); }\n',
                   ['template t2', 'template t2', 'b', 'template t1', 'a'])

    # ---------------------------------------------------------------- PCH
    def test_pch_inline_goes_to_end_of_tu(self):
        hdr = 'inline int h(int x) { return ext(x)*g+ext(x+1); }\n'
        src = 'int a() { return h(1)+1; }\nint b() { return 2; }\nint c() { return h(3)+ext(3); }\nint d() { return 4; }\n'
        # /Yu: h is compiled after the TU's own functions; a and c wait for it
        self.check(src, ['b', 'd', 'h', 'a', 'c'], pch_header=hdr)

    def test_same_inline_without_pch(self):
        hdr = 'inline int h(int x) { return ext(x)*g+ext(x+1); }\n'
        src = 'int a() { return h(1)+1; }\nint b() { return 2; }\nint c() { return h(3)+ext(3); }\n'
        real = self.check(hdr + src, ['h', 'a', 'b', 'c'])
        self.assertTrue(real)

    def test_pch_inlines_in_definition_order(self):
        hdr = ('inline int h1(int x) { return ext(x)*g+ext(x+1); }\n'
               'inline int h2(int x) { return ext(x)*g+ext(x+2); }\n')
        self.check('int a() { return h2(1)+1; }\nint b() { return h1(2); }\nint d() { return 4; }\n',
                   ['d', 'h1', 'h2', 'a', 'b'], pch_header=hdr)

    def test_pch_inline_member_and_template(self):
        self.check('int a() { S s; return s.m(1)+1; }\nint b() { return 2; }\n', ['b', 'S::m', 'a'],
                   pch_header='struct S { int k; int m(int x) { return ext(x)*g+k; } };\n')
        self.check('int a() { return tf(1)+1; }\nint b() { return 2; }\n', ['b', 'template tf', 'a'],
                   pch_header='template<class T> T tf(T x) { return (T)ext((int)x)*g; }\n')

    def test_yc_object_holds_exported_inline_members(self):
        # dllexport classes defined in the PCH: their inline and implicit members are emitted
        # only in the /Yc object, class by class in definition order; the /Yu TU has none
        hdr = PRE + ('struct __declspec(dllexport) E1 { int f() { return ext(5); } virtual ~E1() {} int x; };\n'
                     'struct __declspec(dllexport) E2 { E2(); int f() { return ext(6); } int y; };\n')
        files = {'StdAfx.h': hdr, 'StdAfx.cpp': '#include "StdAfx.h"\n',
                 't.cpp': '#include "StdAfx.h"\nint b() { return 2; }\nE2::E2() { y = 1; }\n'}
        obj = clemit.compile_case(files, 't.cpp', O2, ('StdAfx.h', 'StdAfx.cpp'))
        self.assertEqual([short(n) for n in clemit.obj_order(obj)], ['b', 'ctor E2'])
        yc = [short(n) for n in clemit.obj_order(obj.replace('t.obj', 'StdAfx.obj'))]
        self.assertEqual(yc, ['E1::f', 'dtor E1', 'ctor E1', 'ctor E1', '?4E1', '??_GE1',
                              '??_I@YGXPAXIHP6EX0@Z@Z', 'E2::f', '?4E2', '??_EE1'])

    # ---------------------------------------------------------------- compiler-generated
    def test_scalar_deleting_dtor_after_out_of_line_dtor(self):
        self.check('struct A { A(); virtual ~A(); virtual int f(); int x; };\nA::~A() { ext(3); }\n'
                   'int b() { return 2; }\nint A::f() { return ext(1); }\nA::A() { x = 1; }\nint c() { return 3; }\n',
                   ['dtor A', '??_GA', 'b', 'A::f', 'ctor A', 'c'])

    def test_scalar_deleting_dtor_after_ctor_waits_for_dtor(self):
        self.check('struct A { A() { g = 7; } virtual ~A(); int x; };\nint b() { return 2; }\n'
                   'A::~A() { ext(3); }\nint c() { return 3; }\nA* mk() { return new A; }\n',
                   ['ctor A', 'b', 'dtor A', 'c', 'mk', '??_GA'])

    def test_scalar_deleting_dtor_after_inclass_members(self):
        self.check('struct A { A() { g = 1; } virtual ~A() { ext(2); } virtual int f() { return ext(3); } };\n'
                   'A* mk() { return new A; }\nint b() { return 2; }\n', ['ctor A', 'A::f', '??_GA', 'mk', 'b'])

    # ??_G and callees whose IL comes after the class (cl-emission-order.md "??_G and late callees";
    # probes re/experiments/gemit; sh3.exe pages: PageNetFinal compiled /Yu)
    GCLS = ('struct I { I(int); virtual ~I(); virtual void A(); virtual void B(); virtual void C(); int m; };\n'
            'struct P : I { P(int); virtual ~P() {} virtual void A(); virtual void B(); virtual void C(); int x; };\n')
    GDEL = 'inline void __cdecl operator delete(void *p) { ext((int)p); }\n'
    GHLP = 'inline int helper(int a) { return ext(a) + g; }\n'
    GBODY = ('P::P(int a) : I(a) { x = a; }\nvoid P::A() { ext(1); ext(x); }\n'
             'void P::B() { ext(2); ext(x + 1); }\nvoid P::C() { ext(helper(x)); }\n')

    def test_scalar_deleting_dtor_operator_delete_before_class(self):
        self.check(self.GDEL + self.GCLS + self.GHLP + self.GBODY,
                   ['??3@YAXPAX@Z', 'helper', 'ctor P', '??_GP', 'P::A', 'P::B', 'P::C'])

    def test_scalar_deleting_dtor_operator_delete_after_class_is_deferred(self):
        # operator delete defined after the class (even before the ctor): ??_G waits, end phase
        self.check(self.GCLS + self.GDEL + self.GHLP + self.GBODY,
                   ['??3@YAXPAX@Z', 'helper', 'ctor P', 'P::A', 'P::B', 'P::C', '??_GP'])

    def test_scalar_deleting_dtor_of_pch_class(self):
        # /Yu: ??_GP with the PCH inlines, in PCH definition order (??3, class P, helper); C waits
        # for the PCH inline helper and follows it
        self.check(self.GBODY, ['ctor P', 'P::A', 'P::B', '??3@YAXPAX@Z', '??_GP', 'helper', 'P::C'],
                   pch_header=self.GDEL + self.GCLS + self.GHLP)

    def test_vector_new_iterators(self):
        self.check('void* operator new(unsigned int);\nvoid operator delete(void*);\n'
                   'struct A { A(); ~A(); int x; };\nA::A() { x = ext(1); }\nA::~A() { ext(3); }\n'
                   'A* mk() { return new A[4]; }\nint b() { return 2; }\n',
                   ['ctor A', 'dtor A', '??_H@YGXPAXIHP6EPAX0@Z@Z', '??_I@YGXPAXIHP6EX0@Z@Z', 'b', 'mk', '??_EA'])

    def test_dllexport_class_members_at_definition(self):
        self.check('struct __declspec(dllexport) E { E(); virtual ~E(); int f() { return ext(5); } int x; };\n'
                   'int b() { return 2; }\nE::E() { x = 0; }\nE::~E() { ext(2); }\nint c() { return 3; }\n',
                   ['E::f', 'ctor E', '?4E', '??_I@YGXPAXIHP6EX0@Z@Z', 'b', 'ctor E', 'dtor E', 'c', '??_GE', '??_EE'])

    def test_ctor_waits_for_member_dtor(self):
        # even without /EHsc a constructor waits for its members' and bases' destructors
        self.check('int late(int);\nstruct TT { int x; TT(); ~TT(); };\nstruct M { TT t; M(); };\n'
                   'M::M() { g = 1; }\nint b() { return 2; }\nTT::~TT() { late(x); }\n'
                   'int late(int v) { return ext(v)+g; }\n', ['b', 'late', 'dtor TT', 'ctor M'])
        self.check('int late(int);\nstruct TT { int x; TT(); ~TT(); };\nstruct M : TT { M(); };\n'
                   'M::M() { g = 1; }\nint b() { return 2; }\nTT::~TT() { late(x); }\n'
                   'int late(int v) { return ext(v)+g; }\n', ['b', 'late', 'dtor TT', 'ctor M'])

    def test_new_expression_does_not_wait_for_dtor(self):
        self.check('struct TT { int x; TT(); ~TT(); };\nTT* a() { return new TT; }\nint b() { return 2; }\n'
                   'TT::TT() { x = ext(2); }\n', ['b', 'ctor TT', 'a'])

    def test_dynamic_initializers_after_end_phase(self):
        self.check('template<class T> T tf(T x) { return (T)ext((int)x)*g; }\nstruct D { D(); ~D(); };\n'
                   'int k1 = ext(1);\nD d1;\nint a() { return tf(1); }\nint k2 = ext(2);\nint b() { return 2; }\n',
                   ['b', 'template tf', 'a', '_$E1', '_$E3', '_$E6', '_$E4'])


LIST_TU = ('#include <list>\nstruct L;\n'
           'class C { public: std::list<L*> m; C(); ~C(); void add(L*); void rem(L*); };\n'
           'C::C() {}\nC::~C() { m.clear(); }\nvoid C::add(L *p) { m.push_back(p); }\n'
           'void C::rem(L *p) { m.remove(p); }\nstatic C s;\n')
PLNEW = '??2@YAPAXIPAX@Z'


def list_case(pch, fill=0):
    """std::list member: (real, predicted, info, head _Buynode, value _Buynode, remove)."""
    body = LIST_TU + ''.join('int f%d(int x) { return x + %d; }\n' % (k, k) for k in range(fill))
    if pch:
        fs = {'pl.h': '#include <list>\n', 'pl.cpp': '#include "pl.h"\n', 't.cpp': '#include "pl.h"\n' + body}
        real, pred, il, info = clemit.case_model(fs, 't.cpp', O2, ('pl.h', 'pl.cpp'))
    else:
        real, pred, il, info = clemit.case_model({'t.cpp': body}, 't.cpp', O2)
    head = [n for n in real if clemit.is_head_buynode(n)][0]
    val = [n for n in real if n.startswith('?_Buynode@') and n != head][0]
    rem = [n for n in real if n.startswith('?remove@')][0]
    return real, pred, info, head, val, rem


@unittest.skipUnless(HAVE_CL, 'cl.exe not found')
class HeadBuynode(unittest.TestCase):
    """The head-node _Buynode() (cl-emission-order.md "Head-node _Buynode()")."""

    def test_without_pch_head_is_early(self):
        # placement new (<new>, in the TU) has its IL before every template instance:
        # _Construct is in place, construct sweep 1, head sweep 2 (before the value _Buynode)
        real, pred, info, head, val, rem = list_case(False)
        self.assertLess(real.index(head), real.index(val))
        self.assertLess(real.index(head), real.index(rem))
        self.assertEqual(info[head].sweep, 2)
        self.assertLess(real.index(PLNEW), real.index(head))
        self.assertLess(pred.index(head), pred.index(rem))

    def test_pch_small_tu_head_is_late(self):
        # placement new is a PCH inline merged in after the template instances: _Construct
        # waits for it (sweep 1), construct sweep 2, head sweep 3 (after remove), while the
        # value _Buynode (placement new directly, allocate) stays in sweep 2
        real, pred, info, head, val, rem = list_case(True)
        self.assertGreater(real.index(head), real.index(rem))
        self.assertGreater(real.index(head), real.index(val))
        self.assertEqual(info[head].sweep, 3)
        self.assertEqual(info[val].sweep, 2)
        self.assertGreater(pred.index(head), pred.index(rem))

    def test_pch_large_tu_head_is_early_again(self):
        # the same PCH with 80 more small functions in the TU: c1xx now merges the PCH inlines
        # in front of the template instances (memory-use dependent, not source order); the
        # model reads the leaf's slot from the real compile (anchor_pch_leaves)
        real, pred, info, head, val, rem = list_case(True, fill=80)
        self.assertLess(real.index(head), real.index(val))
        self.assertEqual(info[head].sweep, 2)
        self.assertLess(pred.index(head), pred.index(rem))


@unittest.skipUnless(HAVE_CL, 'cl.exe not found')
class VftableOrder(unittest.TestCase):
    """The vftables of an object come in the order in which c2 *compiles* the first function
    that references each one: a deferred constructor puts its vftable after those of later
    in-place functions, and an inline function that is only ever inlined still emits the
    vftable where it is compiled (StateMachine.dll, re/docs/cl-emission-order.md)."""

    BASE = ('struct A { A(); virtual int f(); };\nstruct D : A { D(); virtual int f(); };\n'
            'struct C { C(); virtual int f(); };\nint A::f() { return 1; }\nint C::f() { return 2; }\n'
            'int D::f() { return 4; }\nint later(int);\n')
    LATER = 'int later(int x) { return ext(x); }\n'

    def vftables(self, src):
        from coff import CoffObject
        obj = clemit.compile_src(PRE + src, flags=O2)
        o = CoffObject.load(obj)
        out = []
        for sec in o.sections:
            for s in o.symbols:
                if s.secnum == sec.index and s.name.startswith('??_7'):
                    out.append(s.name[4:].split('@')[0])
        return out

    def test_in_place_ctors_in_source_order(self):
        self.assertEqual(self.vftables(self.BASE + 'A::A() { g = 2; }\nC::C() { g = 3; }\n' + self.LATER),
                         ['A', 'C'])

    def test_deferred_ctor_emits_its_vftable_late(self):
        self.assertEqual(self.vftables(self.BASE + 'A::A() { g = later(2); }\nC::C() { g = 3; }\n' + self.LATER),
                         ['C', 'A'])

    def test_inline_only_ctor_emits_vftable_at_its_definition(self):
        d = 'D::D() { g = later(4); }\n'
        self.assertEqual(self.vftables(self.BASE + 'inline A::A() { g = 2; }\nC::C() { g = 3; }\n' + d + self.LATER),
                         ['A', 'C', 'D'])
        self.assertEqual(self.vftables(self.BASE + 'C::C() { g = 3; }\ninline A::A() { g = 2; }\n' + d + self.LATER),
                         ['C', 'A', 'D'])


@unittest.skipUnless(HAVE_CL, 'cl.exe not found')
class ThrowInfo(unittest.TestCase):
    def test_throw_info_members_on_demand(self):
        src = ('#include <stdexcept>\n' + PRE +
               'int a(int x) { if (x) throw std::out_of_range("x"); return ext(x); }\nint b() { return 2; }\n')
        real, pred, il, info = clemit.case_model({'t.cpp': src}, 't.cpp', O2)
        names = [short(n) for n in real]
        # dtor out_of_range and logic_error's copy ctor right after a; out_of_range's copy
        # ctor waits for logic_error's and is deferred to the end
        self.assertEqual(names[-5:], ['a', 'dtor out_of_range', 'ctor logic_error', 'b', 'ctor out_of_range'])
        self.assertEqual(pred, real)

    def test_stl_map_tu(self):
        src = ('#include <map>\n#include <list>\n' + PRE +
               'struct M { std::map<unsigned short, std::list<int*> > m; M(); ~M(); void Add(unsigned short t, int* p); };\n'
               'void M::Add(unsigned short t, int* p) { m[t].push_back(p); }\nM::~M() { m.clear(); }\n'
               'M::M() { g = 1; }\nM* mk() { return new M; }\n')
        real, pred, il, info = clemit.case_model({'t.cpp': src}, 't.cpp', O2)
        self.assertEqual(pred, real)
        real, pred, il, info = clemit.case_model({'t.cpp': src}, 't.cpp', O2 + ' /EHsc')
        self.assertEqual(pred, real)


PUMP_HDR = (PRE + 'struct __declspec(dllexport) T { long m; virtual long G(); virtual ~T(); };\n'
            'struct __declspec(dllexport) M { long id; virtual ~M(); };\n'
            'struct __declspec(dllexport) A : T, M { char *n; virtual ~A(); virtual long G(); };\n'
            'struct __declspec(dllexport) B : T { char *n; virtual ~B(); virtual long G(); };\n'
            'struct __declspec(dllexport) C : T, M { char *n; virtual ~C(); virtual long G(); };\n')


def pump_case(lead, late, n_fill=60, flags=O2):
    """/Yu TU: dtor + G of the classes in `lead`, n_fill filler functions, then those of `late`,
    then `last`.  Returns the real emission order (decorated names)."""
    def cls(x, k):
        return '%s::~%s() { if (n) ext((int)n); }\nlong %s::G() { return %d; }\n' % (x, x, x, k)
    fill = ''.join('int f%d() { return ext(%d) + g * %d + ext(g + %d); }\n' % (i, i, i, i) for i in range(n_fill))
    src = ('#include "StdAfx.h"\n' + ''.join(cls(x, i) for i, x in enumerate(lead)) + fill +
           ''.join(cls(x, 9) for x in late) + 'int last() { return 1; }\n')
    files = {'StdAfx.h': PUMP_HDR, 'StdAfx.cpp': '#include "StdAfx.h"\n', 't.cpp': src}
    return clemit.obj_order(clemit.compile_case(files, 't.cpp', flags, ('StdAfx.h', 'StdAfx.cpp')))


@unittest.skipUnless(HAVE_CL, 'cl.exe not found')
class PchPump(unittest.TestCase):
    """??_E and adjustor thunks of dllexport classes defined in the PCH, in a /Yu TU
    (cl-emission-order.md "??_E and adjustor thunks of PCH classes"; SimData MissionObjects.obj)."""
    E = staticmethod(lambda x: '??_E%s@@UAEPAXI@Z' % x)
    W = staticmethod(lambda x: '??_E%s@@W7AEPAXI@Z' % x)

    def test_in_place_in_pch_definition_order(self):
        # dtors defined C, B, A: the ??_E come in definition order A, B, C, between the fillers
        # (one class per IL-volume step), the thunks of A and C after them
        r = pump_case('CBA', '')
        e = [r.index(self.E(x)) for x in 'ABC']
        self.assertEqual(e, sorted(e))
        self.assertLess(e[-1], r.index('?f59@@YAHXZ'))
        self.assertGreater(min(r.index(self.W('A')), r.index(self.W('C'))), e[-1])

    def test_class_needed_after_its_step_goes_to_the_end(self):
        # A's vftable is first referenced after the generator passed A: ??_EA after the last
        # source function, while C (needed from the start) is in place
        r = pump_case('C', 'A')
        self.assertLess(r.index(self.E('C')), r.index('?f59@@YAHXZ'))
        self.assertGreater(r.index(self.E('A')), r.index('?last@@YAHXZ'))

    def test_small_tu_and_od_put_them_at_the_end(self):
        for r in (pump_case('CBA', '', n_fill=2), pump_case('CBA', '', flags='/nologo /c /Od /MD /W3')):
            last = r.index('?last@@YAHXZ')
            self.assertTrue(all(r.index(self.E(x)) > last for x in 'ABC'))

    def test_explain_flags_them(self):
        self.assertTrue(clemit.is_pch_pump('??_ECTrigger@@UAEPAXI@Z'))
        self.assertTrue(clemit.is_pch_pump('??_ECTrigger@@W7AEPAXI@Z'))
        self.assertTrue(clemit.is_pch_pump('?Load@CSub@@W7AEXPAXPAD@Z'))
        self.assertFalse(clemit.is_pch_pump('??_GCTrigger@@UAEPAXI@Z'))
        self.assertFalse(clemit.is_pch_pump('?Load@CSub@@UAEXPAXPAD@Z'))
        self.assertEqual(clemit.kind('??_ECTrigger@@W7AEPAXI@Z'), 'vector deleting dtor adjustor thunk')


if __name__ == '__main__':
    unittest.main()
