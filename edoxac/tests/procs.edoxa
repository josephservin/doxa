-- Processes (the pi-calculus layer): nu, send, receive, parallel composition,
-- choice, spawn, replication; and the logic of pi and =>.
module procs.

kind person type.
type ann, bob, cid person.
type parent person -> person -> o.
type anc person -> person -> o.
parent ann bob.
parent bob cid.
anc X Y :- parent X Y.
anc X Z :- parent X Y, anc Y Z.

type knows person -> o.
type test_pi o.
test_pi :- pi c\ (knows c => (knows c, print "hypothetical: ok", nl)).

type producer channel int -> int -> o.
producer C 0 :- C ! 0.
producer C N :- N > 0, C ! N, M is N - 1, producer C M.

type consumer channel int -> int -> o.
consumer C Acc :- C ? X, (X = 0 -> printf "sum %d\n" [i Acc] ; A is Acc + X, consumer C A).

type main o.
main :-
    solutions (X\ anc ann X) L, print L, nl,
    test_pi,
    (knows ann => knows ann), print "assumed", nl,
    (knows bob -> print "leaked" ; print "scoped"), nl,
    nu c\ (producer c 5 | consumer c 0),
    nu d\ nu e\ (spawn (d ! "ping"), (d ? M, print M, nl ; e ? _, print "other", nl) ),
    nu q\ ( spawn (q ! 7),
           ( (q ? V, printf "got %d\n" [i V]) + (tau, print "tau", nl) ) ),
    nu srv\ nu reply\ (
        bang (srv ? R, R ! "served"),
        srv ! reply, reply ? Ans, print Ans, nl ),
    print "done", nl.
