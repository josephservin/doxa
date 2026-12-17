:- module fib_m.
:- interface.
:- import_module io.
:- pred main(io::di, io::uo) is det.
:- implementation.
:- import_module int.
:- pred fib(int::in, int::out) is det.
fib(N, R) :- ( if N < 2 then R = N else A = N - 1, B = N - 2, fib(A, X), fib(B, Y), R = X + Y ).
main(!IO) :- fib(36, R), write_int(R, !IO), nl(!IO).
