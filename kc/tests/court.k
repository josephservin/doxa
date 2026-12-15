-- An agent block: knowledge, actions, desires (goal formulas), values, an
-- intention, and message handlers.
module court.
accumulate lists.

kind fact ::= pursuit | possession | ownership | plaintiff | defendant.

kind command ::= decide (channel string)        -- decide the case, reply with the finding
               | ask fact (channel real)        -- how certain is the agent of a fact?
               | act (channel event).           -- one step of the agent's intentions

agent tompkins : fact receives command {
    believe pursuit, not possession.
    unknown ownership.
    action find_for_defendant post defendant, not plaintiff.
    action find_for_plaintiff pre ownership post plaintiff, not defendant.
    desire clear_law when not ownership, defendant.
    desire settled when plaintiff ; defendant.
    clear_law promotes less_litigation.
    prefer less_litigation.
    intend settled.

    on(decide(Reply), K, K1) :-
        perform("find_for_defendant", K, K1),
        Reply ! "find_for_defendant".
    on(ask(P, Reply), K, K) :- world(K, W), cert(W, P, C), Reply ! C.
    on(act(Reply), K, K1) :- deliberate(K, K0), execute(K0, K1, E), Reply ! E.
}

type main o.
main :-
    tompkins(K), print(K), nl,
    nu inbox\ nu reply\ nu r2\ nu r3\ (
        tompkins_start(inbox),
        inbox ! decide(reply), reply ? Decision, print(Decision), nl,
        inbox ! ask(defendant, r2), r2 ? C, print(C), nl,
        inbox ! act(r3), r3 ? E, print(E), nl
    ).
