-- Modes are inferred, not declared: a call with an unbound argument where a
-- value is needed is reported when it happens.
module instantiation.
type double  int -> int -> o.
double X Y :- Y is X * 2.
type main o.
main :- double Z 4, print Z.
