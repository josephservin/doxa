-- Logic programming in K: kinds, constructors, clauses, backtracking,
-- abstractions as arguments, all-solutions, negation, the lists library.
module logic.
accumulate lists.

kind nat  type.
type z    nat.
type s    nat -> nat.

kind item  type.
type a, b, c, d, x  item.

type plus  nat -> nat -> nat -> o.
plus z N N.
plus (s M) N (s K) :- plus M N K.

type nat_int  nat -> int -> o.
nat_int z 0.
nat_int (s N) I :- nat_int N J, I is J + 1.

type mapl  (A -> B -> o) -> list A -> list B -> o.
mapl _ nil nil.
mapl P (X :: Xs) (Y :: Ys) :- P X Y, mapl P Xs Ys.

type main o.
main :-
    append [1, 2] [3] L, print L, nl,
    solutions (P\ sigma X\ sigma Y\ (append X Y [a, b, c], P = pr X Y)) Ps, print Ps, nl,
    mapl (X\ Y\ Y is X * X) [1, 2, 3] Sq, print Sq, nl,
    plus (s (s z)) (s z) N, print N, nl,
    solutions (Q\ sigma R\ plus Q R (s (s z))) Splits, print Splits, nl,
    nat_int (s (s (s z))) Three, print Three, nl,
    length [a, b, c, d] K, printf "length %d\n" [i K],
    (if (K > 3) then print "long" else print "short"), nl,
    (not (append _ _ [x]) -> print "no" ; print "yes"), nl,
    X2 is 2.5 * 4.0, print X2, nl,
    print ("abc" ^ "def"), nl,
    length [1, 2, 3] N3, print N3, nl,
    rev [1,2,3] R, print R, nl,
    nth 2 [a, b] X, print X, nl, solutions (I\ sigma Y\ nth I [a, b, c] Y) Is, print Is, nl,
    filter (X\ X > 1) [1,2,3] F, print F, nl,
    exclude (X\ X > 1) [1,2,3] E, print E, nl,
    foldl (X\ A\ B\ B is A + X) [1,2,3] 0 S, print S, nl,
    remove_dups [1,2,1,3,2] D, print D, nl,
    condense [[1],[2,3]] C, print C, nl,
    sum [4,5] Su, print Su, nl,
    (all (X\ X > 0) [1,2] -> print "all positive" ; print "not all positive"), nl,
    solutions (S1\ sublist [1,2,3] S1) Ss, print Ss, nl,
    delete 2 [1,2,3,2] Dl, print Dl, nl,
    map (X\ Y\ Y = pr X X) [1,2] M, print M, nl.
