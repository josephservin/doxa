-- Kinds with their constructors in one declaration (BNF style):
--   kind name params [: kind] ::= c1 args | c2 args | ...
module kinds.
accumulate lists.

kind person ::= ada | bob | dan | ema | fay | joe.

kind tree A : type -> type ::= leaf
                            | node (tree A) A (tree A).

kind shape ::= circle real
             | rect real real
             | group (list shape).

kind pair2 A B ::= both A B.

-- the two-line form still works, and constants can be added later
kind colour  type.
type red, green  colour.
type blue  colour.

type parent  person -> person -> o.
parent ada bob.
parent bob ema.

type insert  int -> tree int -> tree int -> o.
insert X leaf (node leaf X leaf).
insert X (node L Y R) T :-
    if (X < Y) then (insert X L L1, T = node L1 Y R)
    else (insert X R R1, T = node L Y R1).

type inorder  tree A -> list A -> o.
inorder leaf nil.
inorder (node L X R) Xs :- inorder L As, inorder R Bs, append As (X :: Bs) Xs.

type area  shape -> real -> o.
area (circle R) (3.0 * R * R).
area (rect W H) (W * H).
area (group Ss) A :- foldl (S\ A0\ A1\ sigma X\ (area S X, A1 is A0 + X)) Ss 0.0 A.

type main o.
main :-
    solutions (X\ sigma Y\ parent X Y) Ps, print Ps, nl,
    foldl insert [5, 2, 8, 1, 9] leaf T, print T, nl,
    inorder T L, print L, nl,
    area (group [circle 1.0, rect 2.0 3.0]) A, print A, nl,
    print (both ada [red, blue]), nl.
