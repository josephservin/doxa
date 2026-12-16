-- karo: the KARO logic of rational agents over the agents of module agents.
--
-- After J.-J. Ch. Meyer, J. Broersen & A. Herzig, "BDI Logics" (2012),
-- section 3, and the KARO papers cited there. KARO is a dynamic logic in
-- which actions transform the mental state of the agent; here the mental
-- state is the agent term agent(Name, W, A, D, V, Prefs, I) and every
-- formula is evaluated in it (from the agent's point of view):
--
--   karo(K, F)            K |= F
--   karo_step(K, X, K1)   K1 is a result of doing the action X in K (R_X)
--
-- Departures from the paper:
--   * Knowledge: an agent term has beliefs but no actual world, so know F is
--     read as belief (Kφ → φ holds only in that sense).
--   * not yet φ (in goal) is ¬Bφ (Herzig & Longin), not the objective ¬φ.
--   * des F holds when F is the goal formula of an active desire; D is not
--     closed under implication.
--   * The agenda holds plans (sequences of atomic actions), closed under
--     prefixes; doing the first action of a committed plan leaves the rest.
--   * An atomic action has an opportunity when its preconditions are known.
module karo.
accumulate agents, lists.

-- Action expressions (Def. 3.1) with the mental actions of Def. 3.6
kind act P ::= do string                      -- an atomic action of the agent
             | skip                           -- the empty action (true?)
             | test (kf P)                    -- φ?
             | seq (act P) (act P)            -- α1 ; α2
             | alt (act P) (act P)            -- α1 + α2
             | star (act P)                   -- α*
             | revise P real                  -- set the certainty of a proposition
             | commit (list string)           -- put a plan on the agenda
             | uncommit (list string).        -- take it off

-- KARO formulas
kind kf P ::= obj (formula P)                 -- a goal formula, read through B
            | ktrue
            | knot (kf P)
            | kand (kf P) (kf P)
            | kor (kf P) (kf P)
            | kimp (kf P) (kf P)
            | bel (kf P)                      -- B φ
            | know (kf P)                     -- K φ (see above)
            | des (formula P)                 -- D φ
            | box (act P) (kf P)              -- [α] φ
            | dia (act P) (kf P)              -- <α> φ
            | able (act P)                    -- A α
            | opp (act P)                     -- O α = <α> tt
            | pposs (act P) (kf P)            -- P(α, φ): practical possibility
            | can (act P) (kf P)              -- Can(α, φ) = K P(α, φ)
            | realis (formula P)              -- ♦ φ: realisable by a plan
            | goal (formula P)                -- G φ = not yet φ ∧ D φ ∧ ♦ φ
            | pint (act P) (formula P)        -- I(α, φ) = Can(α, φ) ∧ K G φ
            | com (list string).              -- Com(α)

-- A plan as an action expression: a1 ; a2 ; ... (skip when empty)
func plan_act  list string -> act P.
plan_act([]) = skip.
plan_act([A]) = do(A).
plan_act([A, B | As]) = seq(do(A), plan_act([B | As])).

-- ---------------------------------------------------------------------------
-- R_α: what doing an action does to the mental state

type karo_step  agent P -> act P -> agent P -> o.
karo_step(K, do(A), K2) :-
    has_action(K, A, action(_, Pre, _)), world(K, W), sat_s(W, Pre),
    perform(A, K, K1), advance(A, K1, K2).
karo_step(K, skip, K).
karo_step(K, test(F), K) :- karo(K, F).
karo_step(K, seq(X, Y), K2) :- karo_step(K, X, K1), karo_step(K1, Y, K2).
karo_step(K, alt(X, _), K1) :- karo_step(K, X, K1).
karo_step(K, alt(_, Y), K1) :- karo_step(K, Y, K1).
karo_step(K, star(X), K1) :- star_from(K, X, [K], K1).
karo_step(agent(N, W, A, D, V, O, I), revise(P, C), agent(N, W1, A, D, V, O, I)) :-
    set_belief(W, P, C, W1).
-- Def. 3.6.2: commit succeeds only when the plan is (possibly) intended for
-- one of the agent's goals
karo_step(K, commit(Plan), K1) :-
    once((goal_of(K, D, F), karo(K, pint(plan_act(Plan), F)))),
    intend(D, Plan, K, K1).
-- Def. 3.6.3: uncommit succeeds when the plan is committed to
karo_step(K, uncommit(Plan), K1) :-
    intentions(K, Is), memb(intention(D, Plan), Is),
    drop(D, K, K1).

-- α*: zero or more steps, never revisiting a mental state (the state space
-- of an agent is finite, so this terminates)
type star_from  agent P -> act P -> list (agent P) -> agent P -> o.
star_from(K, _, _, K).
star_from(K, X, Seen, K2) :-
    karo_step(K, X, K1), not(memb(K1, Seen)),
    star_from(K1, X, [K1 | Seen], K2).

-- Doing the first action of a committed plan leaves the rest on the agenda
type advance  string -> agent P -> agent P -> o.
advance(A, K, K1) :-
    intentions(K, Is),
    map(X\ Y\ sigma D\ sigma Rest\
            (if (X = intention(D, [A | Rest])) then Y = intention(D, Rest) else Y = X),
        Is, Is1),
    set_intentions(Is1, K, K1).

-- ---------------------------------------------------------------------------
-- K |= F (Def. 3.3 and the abbreviations of Def. 3.4)

type karo  agent P -> kf P -> o.
karo(K, obj(F)) :- world(K, W), true_in(W, F).
karo(_, ktrue).
karo(K, knot(F)) :- not(karo(K, F)).
karo(K, kand(F, G)) :- karo(K, F), karo(K, G).
karo(K, kor(F, G)) :- once((karo(K, F) ; karo(K, G))).
karo(K, kimp(F, G)) :- if (karo(K, F)) then karo(K, G) else true.
-- the agent's view of its own mental state: B and K are transparent
-- (introspection, Prop. 3.7.3-4)
karo(K, bel(F)) :- karo(K, F).
karo(K, know(F)) :- karo(K, F).
karo(K, des(F)) :- desires(K, Ds), memb(desire(_, F, active), Ds).
karo(K, box(X, F)) :- forall(karo_step(K, X, K1), karo(K1, F)).
karo(K, dia(X, F)) :- once((karo_step(K, X, K1), karo(K1, F))).
karo(K, able(X)) :- able(K, X).
karo(K, opp(X)) :- once(karo_step(K, X, _)).
karo(K, pposs(X, F)) :- karo(K, able(X)), karo(K, opp(X)), karo(K, dia(X, F)).
karo(K, can(X, F)) :- karo(K, know(pposs(X, F))).
karo(K, realis(F)) :- once(plan(K, F, _)).
karo(K, goal(F)) :- karo(K, knot(obj(F))), karo(K, des(F)), karo(K, realis(F)).
karo(K, pint(X, F)) :- karo(K, can(X, obj(F))), karo(K, know(goal(F))).
-- the agenda is closed under prefixes (footnote 6)
karo(K, com(Plan)) :-
    intentions(K, Is), once((member(intention(_, Full), Is), append(Plan, _, Full))).

-- A α: the agent's abilities. Atomic actions are those it has; uncommit is
-- possible only for a plan it no longer intends for any purpose (Def. 3.6.4)
type able  agent P -> act P -> o.
able(K, do(A)) :- has_action(K, A, _).
able(_, skip).
able(_, test(_)).
able(K, seq(X, Y)) :- able(K, X), able(K, Y).
able(K, alt(X, Y)) :- once((able(K, X) ; able(K, Y))).
able(K, star(X)) :- able(K, X).
able(_, revise(_, _)).
able(_, commit(_)).
able(K, uncommit(Plan)) :-
    not(sigma D\ sigma F\ (goal_of(K, D, F), karo(K, pint(plan_act(Plan), F)))).
