-- A Kelsenian normative system as a model of intuitionistic hybrid logic
-- (Vidal-Lopez et al. 2023, p. 82): K = <(N, <), {D, emptyset, R^n_{a,g}, nu}>
-- is an IHL model whose states of knowledge are the norms. The system and
-- agent blocks define name_model; kelsen_model builds any other.
module kmodel_test.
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

-- A village custom that permits what the norm it derives from forbids
system village : fact {
    norm village_custom permits pierson does interfere under no_interference.
}

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-58s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func own  ihf.
own = iprop("ownership").
func not_own  ihf.
not_own = iprop("not_ownership").

type main o.
main :-
    print("The court's legal order as an IHL model (court_model)\n"),
    court_model(cumulative, M1),
    ihl_states(M1, Ss), printf("  states (norms): %s\n", [s(join(", ", Ss))]),
    worlds_at(M1, "occupancy", Ws), printf("  worlds D: %s\n", [s(join(", ", Ws))]),
    ihl_problems(M1, P1), length(P1, N1), printf("  problems with the model: %d\n", [i(N1)]),
    yes_no("occupancy: dia ownership", isat(M1, "occupancy", "court:now", idia(own))),
    yes_no("occupancy: dia not_ownership", isat(M1, "occupancy", "court:now", idia(not_own))),
    yes_no("reception: dia ownership", isat(M1, "reception", "court:now", idia(own))),
    yes_no("constitution: dia ownership", isat(M1, "constitution", "court:now", idia(own))),
    yes_no("occupancy: box not_ownership (also at higher norms)",
           isat(M1, "occupancy", "court:now", ibox(not_own))),
    yes_no("valid: @court (dia not_ownership)", ihl_valid(M1, iat("court", idia(not_own)))),
    yes_no("persistent: dia ownership", persistent(M1, idia(own))),

    print("Livingston obeys the custom as well (livingston_model)\n"),
    livingston_model(cumulative, M2),
    yes_no("hunters_custom: dia ownership", isat(M2, "hunters_custom", "livingston:now", idia(own))),
    yes_no("hunters_custom: dia not_ownership", isat(M2, "hunters_custom", "livingston:now", idia(not_own))),

    print("A system block on its own (new_york_model)\n"),
    court(C), pierson(Pi),
    new_york_model([C, Pi], cumulative, M3),
    worlds_at(M3, "reception", W3), printf("  worlds D: %s\n", [s(join(", ", W3))]),
    yes_no("no_interference: @pierson (dia pursuit)", isat(M3, "no_interference", "court:now", iat("pierson", idia(iprop("pursuit"))))),
    yes_no("no_interference: @pierson (dia not_possession)",
           isat(M3, "no_interference", "court:now", iat("pierson", idia(iprop("not_possession"))))),

    print("The village custom, each norm on its own (separate)\n"),
    pierson_order(O3), village(Vg), merge_orders([O3, Vg], O4),
    kelsen_model(O4, [Pi], separate, M4),
    ihl_problems(M4, P4), forall(member(X, P4), printf("  %s\n", [s(X)])),
    yes_no("village_custom: dia not_possession (interfere)",
           isat(M4, "village_custom", "pierson:now", idia(iprop("not_possession")))),
    print("... and with the frame of the higher norms (cumulative)\n"),
    kelsen_model(O4, [Pi], cumulative, M5),
    ihl_problems(M5, P5), length(P5, N5), printf("  problems with the model: %d\n", [i(N5)]),
    yes_no("village_custom: dia not_possession", isat(M5, "village_custom", "pierson:now", idia(iprop("not_possession")))),
    yes_no("village_custom: dia pursuit (hunt)", isat(M5, "village_custom", "pierson:now", idia(iprop("pursuit")))).
