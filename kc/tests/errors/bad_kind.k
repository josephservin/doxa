-- The optional kind annotation must agree with the parameters.
module bad_kind.
kind tree A : type ::= leaf | node (tree A) A (tree A).
type main o.
main :- print leaf.
