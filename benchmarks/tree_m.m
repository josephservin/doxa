:- module tree_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is det.
:- implementation.
:- import_module int.
:- type tree ---> leaf ; node(tree, int, int, tree).
:- pred ins(int::in, int::in, tree::in, tree::out) is det.
ins(K, V, leaf, node(leaf, K, V, leaf)).
ins(K, V, node(L, K1, V1, R), T) :-
    ( if K < K1 then ins(K, V, L, L1), T = node(L1, K1, V1, R)
      else if K > K1 then ins(K, V, R, R1), T = node(L, K1, V1, R1)
      else T = node(L, K, V, R) ).
:- pred get(int::in, tree::in, int::out) is det.
get(_, leaf, 0).
get(K, node(L, K1, V1, R), V) :- ( if K < K1 then get(K, L, V) else if K > K1 then get(K, R, V) else V = V1 ).
:- pred fill(int::in, int::in, tree::in, tree::out) is det.
fill(N, X, T, R) :- ( if N =< 0 then R = T else Y = (X * 1103515245 + 12345) mod 2147483648, ins(Y, N, T, T1), fill(N - 1, Y, T1, R) ).
:- pred look(int::in, int::in, tree::in, int::in, int::out) is det.
look(N, X, T, A, S) :- ( if N =< 0 then S = A else Y = (X * 1103515245 + 12345) mod 2147483648, get(Y, T, V), look(N - 1, Y, T, A + V, S) ).
:- pred rep(int::in, tree::in, int::in, int::out) is det.
rep(N, T, A, S) :- ( if N =< 0 then S = A else look(100000 - N, 42, T, 0, X), rep(N - 1, T, A + X, S) ).
main(!IO) :- fill(100000, 42, leaf, T), rep(30, T, 0, S), write_int(S, !IO), nl(!IO).
