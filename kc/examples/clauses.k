-- Clauses in K, in the standard notation: name(Arg1, ..., ArgN).
--
-- A predicate is declared with a type ending in o and defined by clauses
--   head.              a fact
--   head :- body.      a rule: the head holds if the body holds
-- A query (a goal) is answered by trying the clauses in order, with
-- backtracking; solutions(X\ G, L) collects every answer.
module clauses.
accumulate lists.

-- ---------------------------------------------------------------------------
-- Facts

kind person ::= ada | bob | cid | dan | eve | fay | gus.
kind city ::= paris | lyon | nice | rome | milan.

type parent  person -> person -> o.
type male, female  person -> o.
type lives  person -> city -> o.

parent(fay, ada).    parent(fay, gus).
parent(ada, bob).    parent(ada, eve).
parent(bob, cid).    parent(bob, dan).

male(gus).  male(bob).  male(cid).  male(dan).
female(fay).  female(ada).  female(eve).

lives(ada, paris).  lives(bob, lyon).  lives(eve, rome).

-- ---------------------------------------------------------------------------
-- Rules

type father, mother, grandparent, sibling, ancestor  person -> person -> o.

father(F, C) :- parent(F, C), male(F).
mother(M, C) :- parent(M, C), female(M).

grandparent(G, C) :-
    parent(G, P),
    parent(P, C).

-- Negation as failure: two different people with a common parent
sibling(X, Y) :-
    parent(P, X),
    parent(P, Y),
    not(X = Y).

-- Recursion: two clauses, a base case and a recursive case
ancestor(A, D) :- parent(A, D).
ancestor(A, D) :- parent(A, P), ancestor(P, D).

-- Disjunction (;) and if-then-else
type relative  person -> person -> o.
relative(X, Y) :- ancestor(X, Y) ; ancestor(Y, X) ; sibling(X, Y).

type generation  person -> string -> o.
generation(P, G) :-
    if (not(parent(_, P))) then G = "founder"
    else if (parent(P, _)) then G = "parent"
    else G = "child".

-- A rule that uses another relation's answers: everyone without a known city
type homeless  person -> o.
homeless(P) :- (male(P) ; female(P)), not(lives(P, _)).

-- ---------------------------------------------------------------------------
-- Clauses over structured data: a road network and routes

type road  city -> city -> int -> o.
road(paris, lyon, 465).
road(lyon, nice, 470).
road(lyon, milan, 440).
road(milan, rome, 575).
road(nice, rome, 690).

-- Roads go both ways
type connected  city -> city -> int -> o.
connected(A, B, D) :- road(A, B, D) ; road(B, A, D).

-- route(From, To, Path, Km): a path without cycles; Visited avoids loops
type route  city -> city -> list city -> int -> o.
type route_from  city -> city -> list city -> list city -> int -> o.
route(From, To, Path, Km) :- route_from(From, To, [From], Path, Km).

route_from(To, To, Visited, Path, 0) :- rev(Visited, Path).
route_from(From, To, Visited, Path, Km) :-
    connected(From, Next, D),
    not(member(Next, Visited)),
    route_from(Next, To, [Next | Visited], Path, Km1),
    Km is D + Km1.

-- The shortest route: no other route is shorter
type shortest  city -> city -> list city -> int -> o.
shortest(From, To, Path, Km) :-
    route(From, To, Path, Km),
    not((route(From, To, _, Km2), Km2 < Km)).

-- ---------------------------------------------------------------------------
-- Higher-order clauses: a predicate as an argument

type count  (person -> o) -> int -> o.
count(P, N) :- solutions(X\ P(X), Xs), length(Xs, N).

-- ---------------------------------------------------------------------------
-- DCG rules (-->): clauses for grammars

kind word ::= w_the | w_mother | w_father | w_of | name person.

type phrase_of  person -> list word -> list word -> o.
phrase_of(P) --> [name(P)].
phrase_of(P) --> [w_the, w_mother, w_of], phrase_of(C), { mother(P, C) }.
phrase_of(P) --> [w_the, w_father, w_of], phrase_of(C), { father(P, C) }.

-- ---------------------------------------------------------------------------

type show  string -> list A -> o.
show(Title, Xs) :- printf("%-28s", [s(Title)]), print(Xs), nl.

type main o.
main :-
    solutions(C\ father(bob, C), Fs),        show("children of bob:", Fs),
    solutions(G\ grandparent(fay, G), Gs),    show("grandchildren of fay:", Gs),
    solutions(S\ sibling(cid, S), Ss),        show("siblings of cid:", Ss),
    solutions(A\ ancestor(A, dan), As),       show("ancestors of dan:", As),
    solutions(R\ relative(eve, R), Rs),       show("relatives of eve:", Rs),
    solutions(H\ homeless(H), Hs),            show("no known city:", Hs),
    forall(member(P, [fay, ada, dan]),
           (generation(P, G1), printf("%-28s%s\n", [s(term_to_string(P) ^ " is a"), s(G1)]))),
    count(male, NM), count(female, NF),
    printf("%-28s%d male, %d female\n", [s("people:"), i(NM), i(NF)]),
    solutions(R2\ sigma P2\ sigma K\ (route(paris, rome, P2, K), R2 = pr(K, P2)), Routes),
    print("routes from paris to rome:\n"),
    forall(member(pr(K3, P3), Routes), printf("    %5d km  %s\n", [i(K3), s(term_to_string(P3))])),
    shortest(paris, rome, Best, Km), printf("%-28s%s, %d km\n", [s("shortest:"), s(term_to_string(Best)), i(Km)]),
    (phrase_of(Who, [w_the, w_mother, w_of, w_the, w_father, w_of, name(cid)], [])
        -> printf("the mother of the father of cid: %s\n", [s(term_to_string(Who))])
        ;  print("no such person\n")).
