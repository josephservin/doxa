-- Desires as goal formulas, and intentions (belief-desire-intention agents).
--
-- A household robot believes things about its world, has desires written as
-- goal formulas, and commits to some of them as intentions:
--
--   * a desire's condition is a formula: literals, not, ',' (and), ';' (or),
--     some X\ F (some instance holds), check G (any test of the beliefs);
--   * deliberate chooses what to intend: the reachable desire whose values
--     the agent ranks highest;
--   * plan finds a sequence of actions that achieves a goal (means-end
--     reasoning);
--   * execute performs the next action of the current intention, replans
--     when the plan no longer works, and drops an intention when its goal is
--     achieved or impossible (single-minded commitment).
module bdi.
accumulate lists.

kind room ::= office | kitchen.
kind fact ::= at room | door_open | coffee_made | holding_coffee | served
            | dirty room | lights_on.

-- Messages to the robot's process
kind order ::= step (channel event)     -- do one step, reply with what was done
             | close_door               -- the world changes: someone closes the door
             | status (channel (list intention)).

agent robot : fact receives order {
    believe at(office), door_open, dirty(kitchen), not served, not lights_on, not coffee_made.

    action open_door  post door_open.
    action switch_on  post lights_on.
    action to_kitchen pre door_open  post at(kitchen), not at(office).
    action to_office  pre door_open  post at(office), not at(kitchen).
    action brew       pre at(kitchen)  post coffee_made.
    action pick       pre coffee_made, at(kitchen)  post holding_coffee, not coffee_made.
    action serve      pre holding_coffee, at(office)  post served, not holding_coffee.
    action clean      pre at(kitchen)  post not dirty(kitchen).

    desire coffee    when served.                         -- a literal
    desire tidy      when not dirty(kitchen).             -- a negated literal
    desire see       when lights_on ; door_open.          -- a disjunction
    desire placed    when some R\ at(R).                  -- some instance holds
    desire teleport  when at(office), at(kitchen).        -- impossible: no plan reaches it

    coffee promotes service.
    tidy   promotes order.
    see    promotes comfort.
    prefer service > order > comfort.

    -- The robot starts committed to an impossible goal
    intend teleport.

    on(step(R), K, K1) :- deliberate(K, K0), execute(K0, K1, E), R ! E.
    on(close_door, K, K1) :-
        K = agent(N, W, A, D, V, O, I), set_belief(W, door_open, -1.0, W1),
        K1 = agent(N, W1, A, D, V, O, I).
    on(status(R), K, K) :- intentions(K, Is), R ! Is.
}

func event_text  event -> string.
event_text(acted(A)) = "did " ^ A.
event_text(succeeded(D)) = "achieved " ^ D.
event_text(failed(D)) = "gave up " ^ D ^ " (no plan reaches it)".
event_text(idle) = "nothing to do".

type main o.
main :-
    robot(K),
    world(K, W),

    print("Desires (goal formulas) in the initial beliefs:\n"),
    desires(K, Ds),
    forall(member(desire(D, F, _), Ds),
           printf("  %-9s %s\n", [s(D), s(if (true_in(W, F)) then "holds" else "does not hold")])),

    print("Options, best first (by the values they promote), with their plans:\n"),
    options(K, Os),
    forall(member(pr(D1, P1), Os),
           printf("  %-9s worth %d  plan %s\n", [s(D1), i(worth(K, D1)), s(term_to_string(P1))])),

    print("Pursuing its intentions:\n"),
    pursue(K, K1, Es),
    forall(member(E, Es), printf("  %s\n", [s(event_text(E))])),
    world(K1, W1),
    printf("  served: %s, kitchen clean: %s\n",
           [s(if (true_in(W1, lit(served, 1.0))) then "yes" else "no"),
            s(if (true_in(W1, neg(lit(dirty(kitchen), 1.0)))) then "yes" else "no")]),

    print("As a process, with the door closed behind it on the way:\n"),
    nu inbox\ (
        robot_start(inbox),
        forall(member(N, [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11]),
               ( (N = 5 -> inbox ! close_door, print("  (someone closes the door)\n") ; true),
                 nu r\ (inbox ! step(r), r ? Ev), printf("  %2d. %s\n", [i(N), s(event_text(Ev))]) )),
        nu q\ (inbox ! status(q), q ? Is), printf("  intentions left: %s\n", [s(term_to_string(Is))])).
