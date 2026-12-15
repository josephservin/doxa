-- A tour of the syntax: if-then-else inside conjunctions, conditional terms,
-- forall, once, partial application, reals and strings, printf.
module syntax.
accumulate lists.

type classify  int -> string -> o.
classify N S :-
    if (N < 0) then S = "negative"
    else if (N = 0) then S = "zero"
    else S = "positive".

type even  int -> o.
even N :- N mod 2 = 0.

type first_even  list int -> int -> o.
first_even L X :- once (member X L, even X).

type abs_of  int -> int -> o.
abs_of X (if (X < 0) then (0 - X) else X).

type greet  string -> string -> o.
greet Greeting Name :- print (Greeting ^ ", " ^ Name ^ "\n").

type main o.
main :-
    forall (member N [-3, 0, 5]) (classify N S, printf "%d is %s\n" [i N, s S]),
    solutions (X\ (member X [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12], even X, X mod 3 = 0)) L, print L, nl,
    (forall (member Y L) (even Y) -> print "all even\n" ; print "not all even\n"),
    first_even [1, 3, 8, 10] E, printf "first even: %d\n" [i E],
    abs_of (-7) A, print A, nl,
    foldl (X\ Acc0\ Acc\ Acc is Acc0 + X) [1, 2, 3, 4, 5, 6, 7, 8, 9, 10] 0 Sum,
    printf "sum 1..10 = %d, mean = %.1f\n" [i Sum, r (int_to_real Sum / 10.0)],
    all (greet "hello") ["ann", "bob"],
    print (-2.5 * 2.0), nl,
    print (pad_right "ab" 5 ^ "|" ^ pad_left "cd" 5), nl,
    print (term_to_string (pr "x" [1.5, 2.0])), nl,
    (string_to_int "42" V -> printf "parsed %d\n" [i V] ; true),
    nu c\ ((c ? M, printf "received %d\n" [i M]) + (tau, print "nothing to receive: took the silent step\n")),
    print "done\n".
