:- module queens_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is cc_multi.
:- implementation.
:- import_module int, list, solutions.
:- pred sel(int::out, list(int)::in, list(int)::out) is nondet.
sel(X, [X | L], L).
sel(X, [Y | L], [Y | M]) :- sel(X, L, M).
:- pred safe(int::in, int::in, list(int)::in) is semidet.
safe(_, _, []).
safe(Q, D, [X | L]) :- Q \= X + D, Q \= X - D, safe(Q, D + 1, L).
:- pred place(list(int)::in, list(int)::in, list(int)::out) is nondet.
place([], R, R).
place([U | V], Q, R) :- sel(X, [U | V], W), safe(X, 1, Q), place(W, [X | Q], R).
main(!IO) :- unsorted_aggregate(place([1,2,3,4,5,6,7,8,9,10,11], []), (pred(R::in, A::in, [R | A]::out) is det), [], Ss),
    write_int(length(Ss), !IO), nl(!IO).
