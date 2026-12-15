-- A tutorial example: the diet of Atkinson & Bench-Capon ("I may diet to lose
-- weight, with the goal of not being overweight, to promote the value of
-- health"), argued between two agents.
module diet.
accumulate atkinson.

-- The ontology: the propositions the agents reason about
kind fact ::= overweight | hungry.

-- Ann: overweight, values health above pleasure
agent ann : fact {
    believe overweight, not hungry.
    action diet     pre overweight  post not overweight, hungry.
    action exercise pre overweight  post not overweight.
    desire slim  when not overweight.
    desire sated when not hungry.
    slim  promotes health.
    sated promotes pleasure.
    prefer health > pleasure.
}

-- Bob: not sure Ann is overweight, values pleasure above health, and knows
-- that dieting makes one hungry
agent bob : fact {
    believe overweight = 0.5, not hungry.
    action diet     pre overweight >= 0.5  post not overweight, hungry.
    action exercise pre overweight >= 0.5  post not overweight.
    desire slim    when not overweight.
    desire sated   when not hungry.
    desire peckish when hungry.
    slim    promotes health.
    sated   promotes pleasure.
    peckish demotes  pleasure.
    prefer pleasure > health.
}

type print_arg  argument fact -> o.
print_arg(X) :- printf("  [%s] %s\n", [s(value_of(X)), s(describe(X))]).

type main o.
main :-
    ann(Ann), bob(Bob),
    agent_name(Ann, NA), agent_name(Bob, NB),

    -- AS1: Ann's presumptive arguments (positions)
    solutions(X\ as1(Ann, "", X), Positions),
    print("Ann's positions:\n"),
    forall(member(P, Positions), print_arg(P)),

    -- Every objection Bob can make to them (critical questions as logic programs)
    solutions(Y\ sigma X\ (member(X, Positions), objection_to(Bob, ["diet", "exercise"], X, Y)), Objections),
    print("Bob's objections:\n"),
    forall(member(A, Objections), print_arg(A)),

    -- A value-based argumentation framework, evaluated by each audience
    foldl(X\ G0\ G\ G = post(X, NA, G0), Positions, [], F0),
    foldl(X\ G0\ G\ G = post(X, NB, G0), Objections, F0, F),
    explain([Ann, Bob], "framework", F, Ann),
    explain([Ann, Bob], "framework", F, Bob).
