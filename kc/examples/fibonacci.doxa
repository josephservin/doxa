-- Fibonacci numbers: functions in K.
--
-- A function is declared with func and defined by equations
--   f(Args) = Result [:- Body].
-- A call is evaluated wherever it occurs in a term. Each function is compiled
-- to a relation with one more argument (the result), so the same definitions
-- could be written as clauses; compare fib_rel below.
module fibonacci.
accumulate lists.

-- The definition, case by case (pattern matching on the argument)
func fib  int -> int.
fib(0) = 0.
fib(1) = 1.
fib(N) = fib(N - 1) + fib(N - 2) :- N > 1.

-- Linear time: an accumulating helper function
func fast_fib  int -> int.
fast_fib(N) = fib_acc(N, 0, 1).

func fib_acc  int -> int -> int -> int.
fib_acc(N, A, B) = (if (N = 0) then A else fib_acc(N - 1, B, A + B)).

-- The same definition as a relation (clauses), for comparison
type fib_rel  int -> int -> o.
fib_rel(0, 0).
fib_rel(1, 1).
fib_rel(N, F) :- N > 1, fib_rel(N - 1, F1), fib_rel(N - 2, F2), F is F1 + F2.

-- Functions that build lists
func range  int -> int -> list int.          -- range(A, B) = [A, A+1, ..., B]
range(A, B) = (if (A > B) then [] else [A | range(A + 1, B)]).

func fibs  int -> list int.                  -- the first N Fibonacci numbers
fibs(N) = Fs :- map(I\ F\ F = fast_fib(I), range(0, N - 1), Fs).

-- A higher-order function: apply F to every element
func apply_all  (int -> int) -> list int -> list int.
apply_all(_, []) = [].
apply_all(F, [X | Xs]) = [F(X) | apply_all(F, Xs)].

-- The ratio of consecutive numbers tends to the golden ratio
func ratio  int -> real.
ratio(N) = int_to_real(fast_fib(N + 1)) / int_to_real(fast_fib(N)).

type main o.
main :-
    printf("fib(10) = %d\n", [i(fib(10))]),
    printf("fast_fib(90) = %d\n", [i(fast_fib(90))]),
    fib_rel(10, F10), printf("fib_rel(10, F) gives F = %d\n", [i(F10)]),
    print("first 15: "), print(fibs(15)), nl,
    print("fib of 1..10: "), print(apply_all(fib, range(1, 10))), nl,
    print("even ones: "), filter(X\ X mod 2 = 0, fibs(20), Even), print(Even), nl,
    forall(member(N, [5, 10, 20, 40]),
           printf("fib(%d + 1) / fib(%d) = %.10f\n", [i(N), i(N), r(ratio(N))])),
    printf("golden ratio        = %.10f\n", [r((1.0 + sqrt(5.0)) / 2.0)]),
    (fib(20) = fast_fib(20) -> print("fib and fast_fib agree\n") ; print("they differ!\n")).
