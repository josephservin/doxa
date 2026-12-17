part0([], _, [], []).
part0([X|L], P, A, B) :- ( X < P -> A = [X|A1], part0(L, P, A1, B) ; B = [X|B1], part0(L, P, A, B1) ).
qs([], R, R).
qs([X|L], R, A) :- part0(L, X, S, B), qs(B, T, A), qs(S, R, [X|T]).
rnd(N, X, L) :- ( N =< 0 -> L = [] ; Y is (X * 1103515245 + 12345) mod 2147483648, M is N - 1, L = [Y|K], rnd(M, Y, K) ).
sum([], _, S, S).
sum([X|L], I, A, S) :- B is (A * 31 + X) mod 1000003, J is I + 1, sum(L, J, B, S).
rep(N, L, A, S) :- ( N =< 0 -> S = A ; qs([N|L], R, []), sum(R, 0, 0, X), B is A + X, M is N - 1, rep(M, L, B, S) ).
main :- rnd(100000, 42, L), rep(10, L, 0, S), print(S), nl.
