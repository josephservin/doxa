sel(X, [X|L], L).
sel(X, [Y|L], [Y|M]) :- sel(X, L, M).
safe(_, _, []).
safe(Q, D, [X|L]) :- A is X + D, Q =\= A, B is X - D, Q =\= B, E is D + 1, safe(Q, E, L).
place([], R, R).
place([U|V], Q, R) :- sel(X, [U|V], W), safe(X, 1, Q), place(W, [X|Q], R).
main :- L = [1,2,3,4,5,6,7,8,9,10,11], findall(R, place(L, [], R), Ss), length(Ss, K), print(K), nl.
