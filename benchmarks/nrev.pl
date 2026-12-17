app([], L, L).
app([X|L], K, [X|M]) :- app(L, K, M).
nrev([], []).
nrev([X|L], R) :- nrev(L, M), app(M, [X], R).
range(I, N, L) :- ( I > N -> L = [] ; J is I + 1, L = [I|M], range(J, N, M) ).
bench(N, L, A, S) :- ( N =< 0 -> S = A ; nrev([N|L], [X|_]), B is A + X, M is N - 1, bench(M, L, B, S) ).
main :- range(1, 30, L), bench(500000, L, 0, S), print(S), nl.
