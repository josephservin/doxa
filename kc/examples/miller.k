-- The finite pi-calculus as specified by D. Miller and G. Nadathur,
-- "Programming with Higher-Order Logic" (2012), chapter 11, written in K.
--
-- Figure 11.1: process syntax with lambda-tree syntax. The binders of x(y).P
-- and (y)P are K abstractions from names to processes (X\ P).
-- Figure 11.2: the one-step transition relation, free (one) and bound (onep).
-- Figures 11.3, 11.4: traces and complete traces.
--
-- K applies abstractions but does not unify them (no higher-order pattern
-- unification yet), so lambdaProlog's  pi y\ G  over an abstraction is
-- realised with generic names: at binder depth D the generic name is gen(D),
-- which occurs nowhere else in the derivation, and abstract(N, P) is the
-- abstraction of P over N.
module miller.
accumulate lists.

kind name ::= a | b | c | gen int.

kind proc ::= null                          -- 0
            | par proc proc                 -- P | Q
            | plus proc proc                -- P + Q
            | in name (name -> proc)        -- x(y).P
            | out name name proc            -- x<y>.P
            | match name name proc          -- [x = y].P
            | taup proc                     -- tau.P
            | nu (name -> proc).            -- (y)P

-- Free actions, and bound actions (whose name is abstracted)
kind action ::= silent | up name name | dn name name.
kind baction ::= bdn name | bup name.

-- ---------------------------------------------------------------------------
-- Substitution of a generic name, and abstraction over it

func sn  name -> name -> name -> name.
sn(N, Y, X) = (if (X = N) then Y else X).

-- subst(P, N, Y): P with N replaced by Y
func subst  proc -> name -> name -> proc.
subst(null, _, _) = null.
subst(par(P, Q), N, Y) = par(subst(P, N, Y), subst(Q, N, Y)).
subst(plus(P, Q), N, Y) = plus(subst(P, N, Y), subst(Q, N, Y)).
subst(in(X, F), N, Y) = in(sn(N, Y, X), Z\ subst(F(Z), N, Y)).
subst(out(X, Z, P), N, Y) = out(sn(N, Y, X), sn(N, Y, Z), subst(P, N, Y)).
subst(match(X, Z, P), N, Y) = match(sn(N, Y, X), sn(N, Y, Z), subst(P, N, Y)).
subst(taup(P), N, Y) = taup(subst(P, N, Y)).
subst(nu(F), N, Y) = nu(Z\ subst(F(Z), N, Y)).

-- abstract(N, P, Y) = P with N replaced by Y; the partial application
-- abstract(N, P) is the abstraction of P over N (a value of type name -> proc)
func abstract  name -> proc -> name -> proc.
abstract(N, P, Y) = subst(P, N, Y).

type mentions   action -> name -> o.
type bmentions  baction -> name -> o.
mentions(up(X, Y), N) :- X = N ; Y = N.
mentions(dn(X, Y), N) :- X = N ; Y = N.
bmentions(bdn(X), X).
bmentions(bup(X), X).

-- ---------------------------------------------------------------------------
-- Figure 11.2: the operational semantics of the finite pi-calculus
-- (results that apply or build abstractions are computed in the body, once
-- the abstractions they use are known)

type one   int -> proc -> action -> proc -> o.
type onep  int -> proc -> baction -> (name -> proc) -> o.

one(_, taup(P), silent, P).
one(_, out(X, Y, P), up(X, Y), P).
one(D, match(X, X, P), A, Q) :- one(D, P, A, Q).
one(D, plus(P, Q), A, R) :- one(D, P, A, R) ; one(D, Q, A, R).
one(D, par(P, Q), A, par(P1, Q)) :- one(D, P, A, P1).
one(D, par(Q, P), A, par(Q, P1)) :- one(D, P, A, P1).
-- res: (y)P --a--> (y)P' if y is not in a
one(D, nu(F), A, R) :-
    one(D + 1, F(gen(D)), A, Q), not(mentions(A, gen(D))), R = nu(abstract(gen(D), Q)).
-- close: a bound output meets a bound input; the scope is closed
one(D, par(P, Q), silent, R) :-
    onep(D, P, bup(X), P1), onep(D, Q, bdn(X), Q1), R = nu(Y\ par(P1(Y), Q1(Y))).
one(D, par(Q, P), silent, R) :-
    onep(D, P, bup(X), P1), onep(D, Q, bdn(X), Q1), R = nu(Y\ par(Q1(Y), P1(Y))).
-- comm: a free output meets an input
one(D, par(P, Q), silent, R) :- one(D, P, up(X, Y), S), onep(D, Q, bdn(X), T), R = par(S, T(Y)).
one(D, par(P, Q), silent, R) :- onep(D, P, bdn(X), S), one(D, Q, up(X, Y), T), R = par(S(Y), T).

onep(_, in(X, M), bdn(X), M).
onep(D, match(X, X, P), A, M) :- onep(D, P, A, M).
onep(D, plus(P, Q), A, M) :- onep(D, P, A, M) ; onep(D, Q, A, M).
onep(D, par(P, Q), A, R) :- onep(D, P, A, M), R = (Y\ par(M(Y), Q)).
onep(D, par(Q, P), A, R) :- onep(D, P, A, M), R = (Y\ par(Q, M(Y))).
onep(D, nu(F), A, R) :-
    onep(D + 1, F(gen(D)), A, M), not(bmentions(A, gen(D))),
    R = (X\ nu(abstract(gen(D), M(X)))).
-- open: a free output of a restricted name becomes a bound output
onep(D, nu(F), bup(X), R) :-
    one(D + 1, F(gen(D)), up(X, gen(D)), Q), not(X = gen(D)), R = abstract(gen(D), Q).

-- ---------------------------------------------------------------------------
-- Figures 11.3 and 11.4: traces and complete traces. A bound action is
-- continued with a generic name.

func show_name  name -> string.
show_name(a) = "a".
show_name(b) = "b".
show_name(c) = "c".
show_name(gen(N)) = "w" ^ int_to_string(N).

func show_action  action -> string.
show_action(silent) = "tau".
show_action(up(X, Y)) = show_name(X) ^ "<" ^ show_name(Y) ^ ">".
show_action(dn(X, Y)) = show_name(X) ^ "(" ^ show_name(Y) ^ ")".

type step  int -> proc -> string -> proc -> o.
step(D, P, S, Q) :- one(D, P, A, Q), S = show_action(A).
-- an input may receive a free name or a new one (Miller instantiates it with
-- a logic variable)
step(D, P, S, Q) :-
    onep(D, P, bdn(X), M), member(Y, [a, b, gen(D)]),
    S = show_name(X) ^ "(" ^ show_name(Y) ^ ")", Q = M(Y).
step(D, P, S, Q) :-
    onep(D, P, bup(X), M),
    S = show_name(X) ^ "<(" ^ show_name(gen(D)) ^ ")>", Q = M(gen(D)).

-- A complete trace cannot be extended (negation as failure, Fig. 11.4)
type comptrace  int -> proc -> list string -> o.
comptrace(D, P, Tr) :-
    if (not(step(D, P, _, _))) then Tr = []
    else (step(D, P, A, Q), comptrace(D + 1, Q, Tr0), Tr = [A | Tr0]).

-- ---------------------------------------------------------------------------
-- Figure 11.1: the example processes

func example  int -> proc.
example(1) = par(in(b, _\ null), out(b, a, null)).
example(2) = plus(in(b, _\ out(b, a, null)), out(b, a, in(b, _\ null))).
example(3) = nu(X\ par(in(X, _\ null), out(X, a, null))).
example(4) = nu(X\ out(a, X, null)).
example(5) = in(a, Y\ par(in(Y, _\ null), out(b, b, null))).
example(6) = in(a, Y\ plus(in(Y, _\ out(b, b, null)), out(b, b, in(Y, _\ null)))).
example(7) = nu(Y\ out(a, Y, par(in(Y, _\ null), out(b, b, null)))).
example(8) = nu(Y\ out(a, Y, plus(in(Y, _\ out(b, b, null)), out(b, b, in(Y, _\ null))))).

func traces  int -> list (list string).
traces(N) = Ts :- solutions(comptrace(0, example(N)), Ts).

type show_trace  list string -> o.
show_trace(T) :- printf("    %s\n", [s(join(" . ", T))]).

type show_example  int -> o.
show_example(N) :-
    Ts = traces(N), length(Ts, L),
    printf("example %d: %d complete traces\n", [i(N), i(L)]),
    forall(member(T, Ts), show_trace(T)).

type main o.
main :-
    forall(member(N, [1, 2, 3, 4, 5, 6, 7, 8]), show_example(N)),
    print("Example 5 has a trace that example 6 lacks (Section 11.4):\n"),
    T6 = traces(6),
    filter(T\ not(member(T, T6)), traces(5), Separating),
    forall(member(S, Separating), show_trace(S)).
