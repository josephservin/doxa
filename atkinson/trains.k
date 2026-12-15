-- The two trains of Atkinson & Bench-Capon (2007), section 7, after van der
-- Hoek et al.: an eastbound (E) and a westbound (W) train share a one-track
-- tunnel. Each train is away, waiting or in the tunnel, and moves or stays.
-- Safety is demoted by a crash (q8); a train's progress is promoted when it
-- moves and demoted when it stays. The AATS is Table 1 of the paper.
--
-- Each train is a process: in every state it builds its AS2 arguments,
-- evaluates them as an audience preferring safety to progress, and sends its
-- choice to the environment, which performs the joint action.
--
-- Paper, section 7: without a social law "both trains will wait for one
-- another in q5". Under social law SL1 (E may not move in q5 and q6, W may
-- not move in q7) the trains share the tunnel and never collide.
module trains.
accumulate atkinson.

-- Moving promotes the mover's progress; staying demotes it
func step  string -> list delta.
step(J) = [DE, DW] :-
    memb(pr(J, pr(E, W)), [pr("j0", pr(no, no)), pr("j1", pr(no, yes)), pr("j2", pr(yes, no)),
                           pr("j3", pr(yes, yes))]),
    (E = yes -> DE = raise("progressE") ; DE = lower("progressE")),
    (W = yes -> DW = raise("progressW") ; DW = lower("progressW")).

-- Table 1: from each state, the state each joint action j0 ... j3 leads to
func table1  list (pair string (list string)).
table1 = [pr("q0", ["q0", "q1", "q3", "q5"]), pr("q1", ["q1", "q2", "q5", "q6"]),
          pr("q2", ["q2", "q0", "q6", "q3"]), pr("q3", ["q3", "q5", "q4", "q7"]),
          pr("q4", ["q4", "q7", "q0", "q1"]), pr("q5", ["q5", "q6", "q7", "q8"]),
          pr("q6", ["q6", "q3", "q8", "q4"]), pr("q7", ["q7", "q8", "q1", "q2"])].

-- Transitions into q8 (the crash) demote safety; q8 is final
func transitions  list transition.
transitions = Ts :-
    findall(T\ sigma Q\ sigma Qs\ sigma N\ sigma Q2\ sigma J\
        (member(pr(Q, Qs), table1), nth(N, Qs, Q2), J = "j" ^ int_to_string(N - 1),
         T = trans(Q, J, Q2, (if (Q2 = "q8") then [lower("safety")] else step(J)))),
        Ts0),
    append(Ts0, [trans("q8", "j0", "q8", [lower("safety")])], Ts).

func trains  aats.
trains = aats(["E", "W"],
              [pr("E", ["stayE", "moveE"]), pr("W", ["stayW", "moveW"])],
              [pr("E", ["safety", "progressE"]), pr("W", ["safety", "progressW"])],
              [pr("E", ["safety", "progressE"]), pr("W", ["safety", "progressW"])],
              [pr("j0", ["stayE", "stayW"]), pr("j1", ["stayE", "moveW"]),
               pr("j2", ["moveE", "stayW"]), pr("j3", ["moveE", "moveW"])],
              [pr("q0", ["awayE", "awayW"]), pr("q1", ["awayE", "waitingW"]), pr("q2", ["awayE", "inW"]),
               pr("q3", ["waitingE", "awayW"]), pr("q4", ["inE", "awayW"]), pr("q5", ["waitingE", "waitingW"]),
               pr("q6", ["waitingE", "inW"]), pr("q7", ["inE", "waitingW"]), pr("q8", ["inE", "inW"])],
              "q0", transitions, []).

-- Social law SL1
func sl1  list forbid.
sl1 = [forbid("E", "moveE", ["q5", "q6"]), forbid("W", "moveW", ["q7"])].

-- ---------------------------------------------------------------------------
-- Processes

-- A train: receive the state, deliberate, reply with its action
type train  aats -> string -> channel string -> channel string -> o.
train(M, Me, Ask, Reply) :-
    Ask ? Q,
    Reply ! choose_aats(M, Me, Q, deliberate(M, Me, Q)),
    train(M, Me, Ask, Reply).

-- The environment: N steps of the system from state Q
type run  aats -> string -> int -> channel string -> channel string
            -> channel string -> channel string -> o.
run(M, Q, N, AskE, AskW, RE, RW) :-
    if (N =< 0) then true
    else (
        AskE ! Q, AskW ! Q,
        RE ? A, RW ? B,
        if (next_state(M, Q, [A, B], Q2)) then (
            printf("   %s -- %s %s -> %s\n", [s(Q), s(A), s(B), s(Q2)]),
            (Q2 = "q8" -> print("   collision!\n") ; run(M, Q2, N - 1, AskE, AskW, RE, RW)))
        else printf("   %s: the joint action %s %s is not possible\n", [s(Q), s(A), s(B)])).

type simulate  aats -> int -> o.
simulate(M, Steps) :-
    M = aats(_, _, _, _, _, _, Q0, _, _),
    nu askE\ nu askW\ nu rE\ nu rW\ (
        spawn(train(M, "E", askE, rE)),
        spawn(train(M, "W", askW, rW)),
        run(M, Q0, Steps, askE, askW, rE, rW)).

type show_question  pair (argument string) (argument string) -> o.
show_question(pr(X, Y)) :- printf("   %s\n      %s\n", [s(describe(X)), s(describe(Y))]).

type main o.
main :-
    M = trains,
    print("Arguments in q5 (both trains waiting), without a social law:\n"),
    explain_aats(M, "E", "q5"),
    explain_aats(M, "W", "q5"),

    print("Without a social law (6 steps):\n"),
    simulate(M, 6),
    print("Under social law SL1 (12 steps):\n"),
    simulate(with_law(sl1, M), 12),

    print("Critical questions on E's reasons to move in q5:\n"),
    solutions(XY\ sigma X\ sigma Y\
        (as2(M, "E", "q5", X), X = reason(_, _, _, "moveE", _, _, _), critical_question(M, X, Y), XY = pr(X, Y)),
        QA),
    forall(member(P, QA), show_question(P)).
