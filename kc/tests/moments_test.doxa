-- Moment syntax: nominals naming the moments of an agent's timeline, with
-- the beliefs that change at each one. The block defines robot_timeline
-- (module hybrid): "at five o'clock the robot is holding the cup".
module moments_test.
accumulate lists.

kind fact ::= holding_cup | cup_on_table.

agent robot : fact {
    believe cup_on_table, not holding_cup.
    action pick_up  pre cup_on_table  post holding_cup, not cup_on_table.
    action put_down pre holding_cup   post cup_on_table, not holding_cup.

    moment four.
    moment five : holding_cup, not cup_on_table.
    moment six  : cup_on_table, not holding_cup.
}

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-58s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func holding  kf fact.
holding = obj(lit(holding_cup, 1.0)).

type main o.
main :-
    robot_timeline(H),
    map(X\ N\ sigma K\ X = moment(N, K), H, Ns),
    printf("  moments: %s\n", [s(join(", ", Ns))]),
    yes_no("the timeline is well named", well_named(H)),
    yes_no("@five holding", at_moment(H, "five", here(holding))),
    yes_no("@six holding", at_moment(H, "six", here(holding))),
    yes_no("at four: future holding", hsat(H, 1, future(here(holding)))),
    yes_no("@four future (six and not holding)",
           at_moment(H, "four", future(hand(nom("six"), here(knot(holding)))))),
    yes_no("@five O put_down", at_moment(H, "five", here(opp(do("put_down"))))),
    yes_no("@four O put_down", at_moment(H, "four", here(opp(do("put_down"))))),
    yes_no("Bel_robot^five holding", bel_at([history("robot", H)], "robot", "five", holding)).
