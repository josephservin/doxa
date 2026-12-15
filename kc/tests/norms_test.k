-- Norm syntax: system blocks (Kelsenian normative systems) and the norm
-- items of agent blocks, on Pierson v. Post. The judges obey different
-- systems, so different verdicts are lawful for them.
module norms_test.
accumulate lists.

kind fact ::= pursuit | possession | ownership | malice | plaintiff | defendant.

-- The legal order of New York: its basic norm, and the norms derived from it
system new_york : fact {
    basic constitution.
    norm reception permits [court, livingston] does decide under constitution.
    norm no_interference forbids pierson does interfere when malice under reception.
    norm free_hunting permits anyone does hunt under reception.
}

-- Roman law, received by the courts (a normative connection between systems)
system roman : fact {
    norm occupancy obliges not ownership when not possession under reception.
}

-- The custom of hunters, recognised and ranked above Roman law
system custom : fact {
    norm hunters_custom obliges ownership when pursuit under reception.
    precedence hunters_custom > occupancy.
}

template judge : fact {
    believe pursuit, not possession, malice.
    unknown ownership, plaintiff, defendant.
    action find_for_plaintiff post ownership, plaintiff, not defendant.
    action find_for_defendant post not ownership, defendant, not plaintiff.
}

agent court : fact uses judge {
    obeys new_york, roman.
}

agent livingston : fact uses judge {
    obeys new_york, roman, custom.
}

-- Pierson has a norm of his own, which the law of New York overrides
agent pierson : fact {
    believe malice.
    action hunt post pursuit.
    action interfere post not possession.
    basic conscience.
    norm self_help permits pierson does interfere under conscience.
    precedence no_interference > self_help.
    obeys new_york.
}

type show  string -> list string -> o.
show(Q, Xs) :- printf("  %-58s [%s]\n", [s(Q), s(join(", ", Xs))]).

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-58s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

type actions_of  list (trans fact) -> list string -> o.
actions_of(Ts, As) :-
    map(T\ X\ sigma G\ sigma W\ sigma A\ sigma W1\ (T = trans(G, W, A, W1), X = G ^ ": " ^ A), Ts, As).

type main o.
main :-
    print("The court obeys new_york and roman\n"),
    court(C), court_order(O1), world(C, W),
    validity_chain(O1, "occupancy", Ch), show("chain of validity of occupancy", Ch),
    connections(O1, Cs),
    map(P\ X\ sigma M\ sigma N\ (P = pr(M, N), X = M ^ " -> " ^ N), Cs, Xs),
    show("normative connections", Xs),
    yes_no("O not ownership", is_obliged(O1, "court", W, to_be(lit(ownership, -1.0)))),
    yes_no("P decide", is_permitted(O1, "court", W, to_do("decide"))),
    lawful_actions(O1, C, L1), show("lawful verdicts", L1),

    print("Livingston obeys the custom as well\n"),
    livingston(Lv), livingston_order(O2),
    yes_no("hunters_custom precedes occupancy", strictly_precedes(O2, "hunters_custom", "occupancy")),
    lawful_actions(O2, Lv, L2), show("lawful verdicts", L2),

    print("Pierson: his own norm, and the law of New York\n"),
    pierson(Pi), pierson_order(O3), world(Pi, WP),
    yes_no("F interfere", is_forbidden(O3, "pierson", WP, to_do("interfere"))),
    solutions(X\ sigma I\ sigma J\ (antinomy(O3, "pierson", WP, I, J), X = I ^ " / " ^ J), An),
    show("antinomies", An),
    lawful_actions(O3, Pi, L3), show("lawful actions", L3),

    print("The relations R^n_{a,g} of the model K\n"),
    norm_relation(O1, "occupancy", [C, Lv], T1), actions_of(T1, A1),
    show("R^occupancy for {court, livingston}", A1),
    norm_relation(O3, "no_interference", [Pi], T2), actions_of(T2, A2),
    show("R^no_interference for {pierson}", A2),
    norm_relation(O3, "self_help", [Pi], T3), actions_of(T3, A3),
    show("R^self_help for {pierson}", A3).
