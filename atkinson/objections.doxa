-- The objections 2c, 3b, 11b and 11c, each on a small example.
--
-- Ann believes that act brings about p, which realises her goal "goal" and
-- promotes the value v.  Two other agents look at her position:
--
--   bob   believes that act only brings about q.  He has a second goal, "other",
--         which promotes the value w but needs r, and he believes not r.
--         After act no goal of his can be assumed: 2c.  There is a goal
--         promoting another value that is not derivable: 11b.  And none of the
--         goals promoting another value is derivable: 11c.
--   carol believes that act brings about q, and she has a goal "third" that
--         needs q.  The result of act does not realise "goal", but it realises
--         another goal: 3b.
module objections.
accumulate atkinson.

kind fact ::= p | q | r.

agent ann : fact {
    believe not p, not q, not r.
    action act post p.
    desire goal when p.
    goal promotes v.
}

agent bob : fact {
    believe not p, not q, not r.
    action act post q.
    desire goal when p.
    desire other when r.
    goal  promotes v.
    other promotes w.
}

agent carol : fact {
    believe not p, not q, not r.
    action act post q.
    desire goal when p.
    desire third when q.
    goal  promotes v.
    third promotes v.
}

type print_arg  argument fact -> o.
print_arg(X) :- printf("  %s\n", [s(describe(X))]).

type show  string -> agent fact -> list (argument fact) -> o.
show(Name, K, Positions) :-
    solutions(Y\ sigma X\ (member(X, Positions), objection_to(K, ["act"], X, Y)), Ys),
    printf("%s's objections:\n", [s(Name)]),
    forall(member(Y, Ys), print_arg(Y)).

type main o.
main :-
    ann(Ann), bob(Bob), carol(Carol),
    solutions(X\ as1(Ann, "", X), Positions),
    print("Ann's positions:\n"),
    forall(member(P, Positions), print_arg(P)),
    show("bob", Bob, Positions),
    show("carol", Carol, Positions).
