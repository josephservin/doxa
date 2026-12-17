:- module deriv_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is det.
:- implementation.
:- import_module int.
:- type e ---> x ; num(int) ; plus(e, e) ; times(e, e) ; power(e, int).
:- pred d(e::in, e::out) is det.
d(x, num(1)).
d(num(_), num(0)).
d(plus(A, B), plus(A1, B1)) :- d(A, A1), d(B, B1).
d(times(A, B), plus(times(A, B1), times(B, A1))) :- d(A, A1), d(B, B1).
d(power(A, N), times(times(num(N), power(A, N - 1)), A1)) :- d(A, A1).
:- pred size(e::in, int::out) is det.
size(x, 1).
size(num(_), 1).
size(plus(A, B), K + M + 1) :- size(A, K), size(B, M).
size(times(A, B), K + M + 1) :- size(A, K), size(B, M).
size(power(A, _), K + 1) :- size(A, K).
:- pred rep(int::in, e::in, int::in, int::out) is det.
rep(N, E, A, S) :- ( if N =< 0 then S = A else d(plus(E, num(N)), E1), d(E1, E2), size(E2, K), rep(N - 1, E, A + K, S) ).
main(!IO) :- E = times(plus(x, num(3)), times(power(x, 5), plus(power(plus(x, num(1)), 3), times(x, x)))),
    rep(1000000, E, 0, S), write_int(S, !IO), nl(!IO).
