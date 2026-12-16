-- Standard (Prolog/Mercury) notation: name(args) heads and calls, function
-- equations, DCG rules. It can be mixed with K's notation.
module standard.
accumulate lists.

kind person ::= ada | bob | dan | ema | fay | joe.

type parent, father, mother, grandparent  person -> person -> o.
type male, female  person -> o.

parent(ada, bob).  parent(bob, dan).  parent(bob, ema).  parent(fay, ada).
male(bob).  male(dan).  male(joe).
female(ada).  female(ema).  female(fay).

father(P, C) :-
    parent(P, C),
    male(P).

mother(P, C) :-
    parent(P, C),
    female(P).

grandparent(PP, C) :-
    parent(PP, P),
    parent(P, C).

-- Functions: declared with func, defined by equations
func square  int -> int.
square(X) = X * X.

func fact  int -> int.
fact(N) = if (N =< 0) then 1 else N * fact(N - 1).

func age  person -> int.
age(ada) = 36.
age(bob) = 12.
age(dan) = 1.
age(ema) = 3.
age(fay) = 60.
age(joe) = 30.

func children  person -> list person.
children(P) = Cs :- solutions(C\ parent(P, C), Cs).

func oldest  list person -> person.
oldest(L) = P :- member(P, L), forall(member(Q, L), age(Q) =< age(P)).

func twice  (int -> int) -> int -> int.
twice(F, X) = F(F(X)).

-- DCG rules: a tiny grammar of sentences
kind word ::= the | a | dog | cat | sees | chases.

type sentence, noun_phrase, verb_phrase, det, noun, verb  list word -> list word -> o.
sentence --> noun_phrase, verb_phrase.
noun_phrase --> det, noun.
verb_phrase --> verb, noun_phrase.
det --> [the].
det --> [a].
noun --> [dog].
noun --> [cat].
verb --> [sees] ; [chases].

type count_nouns  int -> list word -> list word -> o.
count_nouns(N) --> [W], { memb(W, [dog, cat]) }, count_nouns(M), { N is M + 1 }.
count_nouns(N) --> [W], { not (memb(W, [dog, cat])) }, count_nouns(N).
count_nouns(0) --> [].

type main o.
main :-
    solutions(C\ father(bob, C), Fs), print(Fs), nl,
    solutions(C\ mother(ada, C), Ms), print(Ms), nl,
    solutions(G\ grandparent(fay, G), Gs), print(Gs), nl,
    print(square(7)), nl,
    print(fact(10)), nl,
    print(children(bob)), nl,
    print(oldest([ada, bob, joe])), nl,
    print(twice(square, 3)), nl,
    X is square(3) + age(joe), print(X), nl,
    print (age ada + 1), nl,
    (phrase(sentence, [the, dog, chases, a, cat]) -> print("parsed") ; print("rejected")), nl,
    (phrase(sentence, [dog, the, chases]) -> print("parsed") ; print("rejected")), nl,
    phrase(count_nouns(K), [the, dog, sees, a, cat]), print(K), nl.
