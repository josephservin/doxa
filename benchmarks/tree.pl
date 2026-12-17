ins(K, V, leaf, node(leaf, K, V, leaf)).
ins(K, V, node(L, K1, V1, R), T) :- ( K < K1 -> ins(K, V, L, L1), T = node(L1, K1, V1, R) ; K > K1 -> ins(K, V, R, R1), T = node(L, K1, V1, R1) ; T = node(L, K, V, R) ).
get(K, node(L, K1, V1, R), V) :- ( K < K1 -> get(K, L, V) ; K > K1 -> get(K, R, V) ; V = V1 ).
fill(N, X, T, R) :- ( N =< 0 -> R = T ; Y is (X * 1103515245 + 12345) mod 2147483648, ins(Y, N, T, T1), M is N - 1, fill(M, Y, T1, R) ).
look(N, X, T, A, S) :- ( N =< 0 -> S = A ; Y is (X * 1103515245 + 12345) mod 2147483648, get(Y, T, V), B is A + V, M is N - 1, look(M, Y, T, B, S) ).
rep(N, T, A, S) :- ( N =< 0 -> S = A ; C is 100000 - N, look(C, 42, T, 0, X), B is A + X, M is N - 1, rep(M, T, B, S) ).
main :- fill(100000, 42, leaf, T), rep(30, T, 0, S), print(S), nl.
