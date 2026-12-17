fib(N, R) :- ( N < 2 -> R = N ; A is N - 1, B is N - 2, fib(A, X), fib(B, Y), R is X + Y ).
main :- fib(36, R), print(R), nl.
