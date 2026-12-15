-- lists: relations on lists.
module lists.

type member      A -> list A -> o.          -- member X L: X is an element of L
type memb        A -> list A -> o.          -- memb X L: the first match only
type append      list A -> list A -> list A -> o.
type length      list A -> int -> o.
type rev         list A -> list A -> o.
type nth         int -> list A -> A -> o.   -- nth N L X: X is element N (from 1)
type last        list A -> A -> o.
type select      A -> list A -> list A -> o. -- select X L R: R is L without one X
type delete      A -> list A -> list A -> o. -- delete X L R: R is L without any X
type map         (A -> B -> o) -> list A -> list B -> o.
type filter      (A -> o) -> list A -> list A -> o.
type exclude     (A -> o) -> list A -> list A -> o.
type foldl       (A -> B -> B -> o) -> list A -> B -> B -> o.
type all         (A -> o) -> list A -> o.   -- every element satisfies P
type some        (A -> o) -> list A -> o.   -- some element satisfies P
type condense    list (list A) -> list A -> o.
type remove_dups list A -> list A -> o.     -- keeps the first occurrences
type sum         list int -> int -> o.
type sublist     list A -> list A -> o.     -- sublist L S: S keeps some elements of L, in order
type phrase      (list A -> list A -> o) -> list A -> o.  -- phrase G L: the DCG G accepts all of L

member X (X :: _).
member X (_ :: L) :- member X L.

memb X L :- once (member X L).

append nil L L.
append (X :: L1) L2 (X :: L3) :- append L1 L2 L3.

type length_acc list A -> int -> int -> o.
length L N :- length_acc L 0 N.
length_acc nil N N.
length_acc (_ :: L) N0 N :- N1 is N0 + 1, length_acc L N1 N.

type rev_acc list A -> list A -> list A -> o.
rev L R :- rev_acc L nil R.
rev_acc nil R R.
rev_acc (X :: L) A R :- rev_acc L (X :: A) R.

type nth_from    int -> list A -> int -> A -> o.
nth N L X :- nth_from 1 L N X.
nth_from I (X :: _) I X.
nth_from I (_ :: L) N X :- nth_from (I + 1) L N X.

last (X :: nil) X.
last (_ :: L) X :- last L X.

select X (X :: L) L.
select X (Y :: L) (Y :: R) :- select X L R.

delete _ nil nil.
delete X (Y :: L) R :- if (X = Y) then delete X L R else (delete X L R1, R = Y :: R1).

map _ nil nil.
map P (X :: Xs) (Y :: Ys) :- P X Y, map P Xs Ys.

filter _ nil nil.
filter P (X :: Xs) R :- if (P X) then (filter P Xs R1, R = X :: R1) else filter P Xs R.

exclude P L R :- filter (X\ not (P X)) L R.

foldl _ nil A A.
foldl P (X :: Xs) A0 A :- P X A0 A1, foldl P Xs A1 A.

all P L :- forall (member X L) (P X).
some P L :- once (member X L, P X).

condense nil nil.
condense (L :: Ls) R :- condense Ls R1, append L R1 R.

type rd list A -> list A -> list A -> o.
remove_dups L R :- rd L nil R.
rd nil _ nil.
rd (X :: L) Seen R :- if (memb X Seen) then rd L Seen R else (rd L (X :: Seen) R1, R = X :: R1).

sum L S :- foldl (X\ A\ B\ B is A + X) L 0 S.

sublist nil nil.
sublist (X :: L) (X :: S) :- sublist L S.
sublist (_ :: L) S :- sublist L S.

phrase G L :- G L nil.
