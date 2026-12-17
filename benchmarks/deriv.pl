d(x, num(1)).
d(num(_), num(0)).
d(plus(A, B), plus(A1, B1)) :- d(A, A1), d(B, B1).
d(times(A, B), plus(times(A, B1), times(B, A1))) :- d(A, A1), d(B, B1).
d(power(A, N), times(times(num(N), power(A, M)), A1)) :- M is N - 1, d(A, A1).
size_e(x, 1).
size_e(num(_), 1).
size_e(plus(A, B), N) :- size_e(A, K), size_e(B, M), N is K + M + 1.
size_e(times(A, B), N) :- size_e(A, K), size_e(B, M), N is K + M + 1.
size_e(power(A, _), N) :- size_e(A, K), N is K + 1.
rep(N, E, A, S) :- ( N =< 0 -> S = A ; d(plus(E, num(N)), E1), d(E1, E2), size_e(E2, K), B is A + K, M is N - 1, rep(M, E, B, S) ).
main :- E = times(plus(x, num(3)), times(power(x, 5), plus(power(plus(x, num(1)), 3), times(x, x)))), rep(1000000, E, 0, S), print(S), nl.
