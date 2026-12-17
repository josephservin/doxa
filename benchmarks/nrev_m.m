:- module nrev_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is det.
:- implementation.
:- import_module int, list.
:- pred app(list(int)::in, list(int)::in, list(int)::out) is det.
app([], L, L).
app([X | L], K, [X | M]) :- app(L, K, M).
:- pred nrev(list(int)::in, list(int)::out) is det.
nrev([], []).
nrev([X | L], R) :- nrev(L, M), app(M, [X], R).
:- pred range(int::in, int::in, list(int)::out) is det.
range(I, N, L) :- ( if I > N then L = [] else range(I + 1, N, M), L = [I | M] ).
:- pred bench(int::in, list(int)::in, int::in, int::out) is det.
bench(N, L, A, S) :- ( if N =< 0 then S = A else nrev([N | L], R), ( R = [X | _] ; R = [], X = 0 ), bench(N - 1, L, A + X, S) ).
main(!IO) :- range(1, 30, L), bench(500000, L, 0, S), write_int(S, !IO), nl(!IO).
