:- module qsort_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is det.
:- implementation.
:- import_module int, list.
:- pred part(int::in, list(int)::in, list(int)::out, list(int)::out) is det.
part(_, [], [], []).
part(P, [X | L], A, B) :- ( if X < P then part(P, L, A1, B), A = [X | A1] else part(P, L, A, B1), B = [X | B1] ).
:- pred qs(list(int)::in, list(int)::out, list(int)::in) is det.
qs([], R, R).
qs([X | L], R, A) :- part(X, L, S, B), qs(B, T, A), qs(S, R, [X | T]).
:- pred rnd(int::in, int::in, list(int)::out) is det.
rnd(N, X, L) :- ( if N =< 0 then L = [] else Y = (X * 1103515245 + 12345) mod 2147483648, rnd(N - 1, Y, K), L = [Y | K] ).
:- pred sum(list(int)::in, int::in, int::in, int::out) is det.
sum([], _, S, S).
sum([X | L], I, A, S) :- sum(L, I + 1, (A * 31 + X) mod 1000003, S).
:- pred rep(int::in, list(int)::in, int::in, int::out) is det.
rep(N, L, A, S) :- ( if N =< 0 then S = A else qs([N | L], R, []), sum(R, 0, 0, X), rep(N - 1, L, A + X, S) ).
main(!IO) :- rnd(100000, 42, L), rep(10, L, 0, S), write_int(S, !IO), nl(!IO).
