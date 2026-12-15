-- The symbol @ for nominals: @five is the nominal five, @five(F) is F at the
-- moment five names (hybrid logic's satisfaction operator). In an agent
-- block, @five : beliefs declares the moment; in a model block, @a and @a(F)
-- are a nominal and satisfaction at the world a names.
module nominals_test.
accumulate lists.

kind fact ::= holding_cup | cup_on_table.

agent robot : fact {
    believe cup_on_table, not holding_cup.
    action pick_up  pre cup_on_table  post holding_cup, not cup_on_table.
    action put_down pre holding_cup   post cup_on_table, not holding_cup.

    @four.
    @five : holding_cup, not cup_on_table.
    @six  : cup_on_table, not holding_cup.
}

model trial {
    state s0 knows a, b.
    state s1 extends s0.
    a sees b in s0.
    holds possession at a in s1.
    nominal actual = a.

    formula here_actual   : @actual.
    formula at_actual     : @actual(possession).
    formula not_actual    : @actual(not possession).
    formula sees_other    : dia not @actual.
}

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-52s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func holding  kf fact.
holding = obj(lit(holding_cup, 1.0)).

type check  string -> string -> string -> o.
check(F, S, D) :-
    trial(M), once(trial_formula(F, A)),
    yes_no(F ^ " at " ^ S ^ ", " ^ D, isat(M, S, D, A)).

type main o.
main :-
    robot_timeline(H),
    print("Moments declared with @ (robot_timeline):\n"),
    map(X\ N\ sigma K\ X = moment(N, K), H, Ns), printf("  %s\n", [s(join(", ", Ns))]),
    print("@a(F) over the timeline:\n"),
    yes_no("@five(holding)", hsat(H, 1, @five(here(holding)))),
    yes_no("@six(holding)", hsat(H, 1, @six(here(holding)))),
    yes_no("the same as at_moment(H, \"five\", holding)", at_moment(H, "five", here(holding))),
    yes_no("at six: @six", hsat(H, 3, @six)),
    yes_no("at six: @five", hsat(H, 3, @five)),
    yes_no("@four(future @six)", hsat(H, 1, @four(future(@six)))),
    yes_no("@four(future (@five and holding))", hsat(H, 1, @four(future(hand(@five, here(holding)))))),
    print("@a and @a(F) in a model block:\n"),
    check("here_actual", "s0", "a"), check("here_actual", "s0", "b"),
    check("at_actual", "s0", "b"), check("at_actual", "s1", "b"),
    check("not_actual", "s0", "a"), check("not_actual", "s1", "a"),
    check("sees_other", "s0", "a").
