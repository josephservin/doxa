-- Nominals, @ and time (module hybrid): "at five o'clock the robot is holding
-- the cup" (Vidal-López et al. 2023, p. 84), and the beliefs of two agents at
-- the same moments (Bel_g^t, as in AGENT-0).
module hybrid_test.
accumulate hybrid.

kind fact ::= holding_cup | cup_on_table.

agent robot : fact {
    believe cup_on_table, not holding_cup.
    action pick_up  pre cup_on_table  post holding_cup, not cup_on_table.
    action put_down pre holding_cup   post cup_on_table, not holding_cup.
}

-- The watcher looks away and keeps its first beliefs
agent watcher : fact {
    believe cup_on_table, not holding_cup.
}

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-62s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func holding  kf fact.
holding = obj(lit(holding_cup, 1.0)).

type main o.
main :-
    robot(R), watcher(Wt),
    Names = ["four", "five", "six"],
    run_timeline(R, Names, [do("pick_up"), do("put_down")], H),
    run_timeline(Wt, Names, [skip, skip], HW),
    Hs = [history("robot", H), history("watcher", HW)],

    print("Nominals and @ (the robot's timeline: four, five, six):\n"),
    yes_no("@five holding", at_moment(H, "five", here(holding))),
    yes_no("@six holding", at_moment(H, "six", here(holding))),
    yes_no("at six: six", hsat(H, 3, nom("six"))),
    yes_no("at six: five", hsat(H, 3, nom("five"))),
    yes_no("@five O put_down  (opportunity, module karo)", at_moment(H, "five", here(opp(do("put_down"))))),
    yes_no("@four O put_down", at_moment(H, "four", here(opp(do("put_down"))))),

    print("Time:\n"),
    yes_no("at four: future holding", hsat(H, 1, future(here(holding)))),
    yes_no("at four: henceforth holding", hsat(H, 1, henceforth(here(holding)))),
    yes_no("at six: past five", hsat(H, 3, past(nom("five")))),
    yes_no("@four future (six and not holding)",
           at_moment(H, "four", future(hand(nom("six"), here(knot(holding)))))),
    yes_no("at six: so far A pick_up  (abilities are fixed)", hsat(H, 3, sofar(here(able(do("pick_up")))))),

    print("Beliefs at a time, Bel_g^t:\n"),
    yes_no("Bel_robot^five holding", bel_at(Hs, "robot", "five", holding)),
    yes_no("Bel_watcher^five holding", bel_at(Hs, "watcher", "five", holding)),
    yes_no("Bel_watcher^five cup_on_table", bel_at(Hs, "watcher", "five", obj(lit(cup_on_table, 1.0)))),

    print("Nominals name one moment only:\n"),
    yes_no("the timeline four, five, six is well named", well_named(H)),
    timeline(["four", "four"], [R, R], Bad),
    yes_no("a timeline four, four is well named", well_named(Bad)).
