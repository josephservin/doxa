-- agents: the knowledge of an agent, its desires and intentions, and the
-- process that serves its inbox.
--
-- An agent block  agent a : P receives M { ... }  (kgrammar.md, §7)
-- stands for a value of kind agent P, where P is the type of the
-- propositions the agent reasons about (its ontology):
--
--   agent(Name, W, A, D, V, Prefs, I)
--     W      beliefs   <p, certainty>, certainty in [-1, 1]
--     A      actions   with their preconditions and effects
--     D      desires   with the goal formula that satisfies them
--     V      how satisfying a desire promotes (> 0) or demotes (< 0) a value
--     Prefs  chains of values v1 > v2 > ... (the agent as an audience)
--     I      intentions: the desires the agent is committed to, with plans
--
-- Every module that contains an agent block accumulates this module.
module agents.
accumulate lists.

kind belief P ::= belief P real.                -- <p, certainty>
kind cond P ::= cond P real.                    -- > 0: needs cert >= t;  < 0: needs cert =< t
kind effect P ::= effect P real.                -- the certainty p has after the action
kind action P ::= action string (list (cond P)) (list (effect P)).
kind status ::= active | derived.               -- a derived desire is held once adopted

-- A goal formula over the beliefs (the condition of a desire)
kind formula P ::= lit P real                   -- a literal: p, not p, p >= 0.5
                 | all_of (list (formula P))    -- conjunction
                 | any_of (list (formula P))    -- disjunction
                 | neg (formula P)              -- negation
                 | check (list (belief P) -> o).  -- any test of the beliefs (e.g. some X\ F)

kind desire P ::= desire string (formula P) status.
kind vlink ::= vlink string string real.        -- vlink(Value, Desire, Degree)
kind intention ::= intention string (list string).   -- intention(Desire, Plan)
kind agent P ::= agent string (list (belief P)) (list (action P)) (list (desire P))
                       (list vlink) (list (list string)) (list intention).

-- ---------------------------------------------------------------------------
-- The parts of an agent

type agent_name  agent P -> string -> o.
type world       agent P -> list (belief P) -> o.
type actions     agent P -> list (action P) -> o.
type desires     agent P -> list (desire P) -> o.
type values      agent P -> list vlink -> o.
type audience    agent P -> list (list string) -> o.
type intentions  agent P -> list intention -> o.

agent_name(agent(N, _, _, _, _, _, _), N).
world(agent(_, W, _, _, _, _, _), W).
actions(agent(_, _, A, _, _, _, _), A).
desires(agent(_, _, _, D, _, _, _), D).
values(agent(_, _, _, _, V, _, _), V).
audience(agent(_, _, _, _, _, O, _), O).
intentions(agent(_, _, _, _, _, _, I), I).

type has_action  agent P -> string -> action P -> o.   -- an action by name
type has_desire  agent P -> string -> desire P -> o.   -- an active desire by name
type has_belief  agent P -> P -> o.                    -- some opinion on p
type prom        agent P -> string -> string -> real -> o.  -- prom(K, Value, Desire, Degree)

has_action(K, N, A) :- actions(K, As), memb(action(N, Pre, Post), As), A = action(N, Pre, Post).
has_desire(K, N, D) :- desires(K, Ds), memb(desire(N, C, active), Ds), D = desire(N, C, active).
has_belief(K, P) :- world(K, W), memb(belief(P, _), W).
prom(K, V, D, X) :- values(K, Vs), memb(vlink(V, D, X), Vs).

-- ---------------------------------------------------------------------------
-- Definition 6 (Atkinson, Bench-Capon & McBurney): satisfaction

-- cert(W, P, C): the certainty of p in W (0 when W has no opinion)
type cert  list (belief P) -> P -> real -> o.
cert(W, P, C) :- if (memb(belief(P, C0), W)) then C = C0 else C = 0.0.

-- known: the condition is believed to hold; assumable: it may be assumed
type known, assumable  list (belief P) -> cond P -> o.
known(W, cond(P, T)) :- certainty(W, P, X), (if (T > 0.0) then X >= T else X =< T).
assumable(W, cond(P, T)) :- certainty(W, P, X), (if (T > 0.0) then X >= 0.0 else X =< 0.0).

-- certainty(W, P, C): as cert, but for a proposition with variables (as in
-- some X\ at(X)) it tries every belief that matches
type certainty  list (belief P) -> P -> real -> o.
certainty(W, P, C) :- member(belief(P, C), W).
certainty(W, P, 0.0) :- not(memb(belief(P, _), W)).

-- sat_s(W, C): the conditions C are known to hold; sat_a(W, C): they can
-- be assumed (C is a list of conditions: a conjunction)
type sat_s, sat_a  list (belief P) -> list (cond P) -> o.
sat_s(W, Cs) :- all(known(W), Cs).
sat_a(W, Cs) :- all(assumable(W), Cs).

-- true_in(W, F): the goal formula F is known to hold;
-- possible_in(W, F): it can be assumed
type true_in, possible_in  list (belief P) -> formula P -> o.
true_in(W, lit(P, T)) :- known(W, cond(P, T)).
true_in(W, all_of(Fs)) :- all(F\ true_in(W, F), Fs).
true_in(W, any_of(Fs)) :- some(F\ true_in(W, F), Fs).
true_in(W, neg(F)) :- true_in(W, dual(F)).
true_in(W, check(G)) :- G(W).
possible_in(W, lit(P, T)) :- assumable(W, cond(P, T)).
possible_in(W, all_of(Fs)) :- all(F\ possible_in(W, F), Fs).
possible_in(W, any_of(Fs)) :- some(F\ possible_in(W, F), Fs).
possible_in(W, neg(F)) :- possible_in(W, dual(F)).
possible_in(W, check(G)) :- G(W).

-- dual(F): the negation of F, pushed down to the literals (not p >= t is
-- p =< -t; De Morgan for all_of and any_of; a check is negated as failure)
func dual  formula P -> formula P.
dual(lit(P, T)) = lit(P, 0.0 - T).
dual(all_of(Fs)) = any_of(Gs) :- map(F\ G\ G = dual(F), Fs, Gs).
dual(any_of(Fs)) = all_of(Gs) :- map(F\ G\ G = dual(F), Fs, Gs).
dual(neg(F)) = F.
dual(check(G)) = check(W\ not(G(W))).

type set_belief  list (belief P) -> P -> real -> list (belief P) -> o.
set_belief([], P, X, [belief(P, X)]).
set_belief([belief(Q, Y) | Bs], P, X, R) :-
    if (Q = P) then R = [belief(P, X) | Bs]
    else (set_belief(Bs, P, X, R1), R = [belief(Q, Y) | R1]).

type apply_effect  effect P -> list (belief P) -> list (belief P) -> o.
apply_effect(effect(P, X), W0, W) :- set_belief(W0, P, X, W).

-- after(W, A, Wa): the beliefs Wa after the action A (W^a)
type after  list (belief P) -> action P -> list (belief P) -> o.
after(W, action(_, _, Post), Wa) :- foldl(apply_effect, Post, W, Wa).

-- realises(W, A, C): C holds after A and does not hold before
type realises  list (belief P) -> action P -> list (cond P) -> o.
realises(W, A, C) :- after(W, A, Wa), sat_s(Wa, C), not(sat_s(W, C)).
-- brings_about(W, A, F): the goal F holds after A and does not hold before
type brings_about  list (belief P) -> action P -> formula P -> o.
brings_about(W, A, F) :- after(W, A, Wa), true_in(Wa, F), not(true_in(W, F)).

-- perform(N, K, K1): K1 believes the consequences of the action N
type perform  string -> agent P -> agent P -> o.
perform(N, K, K1) :-
    if (has_action(K, N, A)) then
        (K = agent(Nm, W, As, Ds, Vs, O, I), after(W, A, W1), K1 = agent(Nm, W1, As, Ds, Vs, O, I))
    else K1 = K.

-- adopt(D, K, K1): K1 holds its derived desire D
type adopt  string -> agent P -> agent P -> o.
adopt(D, agent(Nm, W, As, Ds, Vs, O, I), agent(Nm, W, As, Ds1, Vs, O, I)) :-
    map(X\ Y\ sigma N\ sigma C\ sigma S\
            (X = desire(N, C, S), Y = desire(N, C, (if (N = D) then active else S))),
        Ds, Ds1).

-- ---------------------------------------------------------------------------
-- Intentions (Bratman; Rao & Georgeff): the desires the agent is committed
-- to, as a stack (the first is the current one), each with the plan it
-- follows. A commitment is single-minded: it is kept until its goal is
-- achieved or believed impossible (no plan reaches it).

-- The goal formula of a desire (active or not)
type goal_of  agent P -> string -> formula P -> o.
goal_of(K, D, F) :- desires(K, Ds), memb(desire(D, F, _), Ds).

-- achieved(K, D): the goal of the desire D is known to hold
type achieved  agent P -> string -> o.
achieved(K, D) :- goal_of(K, D, F), world(K, W), true_in(W, F).

type intends  agent P -> string -> o.
intends(K, D) :- intentions(K, Is), memb(intention(D, _), Is).

type set_intentions  list intention -> agent P -> agent P -> o.
set_intentions(I, agent(N, W, A, D, V, O, _), agent(N, W, A, D, V, O, I)).

-- intend(D, Plan, K, K1): commit to the desire D (on top of the stack)
type intend  string -> list string -> agent P -> agent P -> o.
intend(D, Plan, K, K1) :-
    intentions(K, Is),
    exclude(I\ sigma P\ I = intention(D, P), Is, Rest),
    set_intentions([intention(D, Plan) | Rest], K, K1).

-- drop(D, K, K1): give up the intention for D
type drop  string -> agent P -> agent P -> o.
drop(D, K, K1) :-
    intentions(K, Is),
    exclude(I\ sigma P\ I = intention(D, P), Is, Rest),
    set_intentions(Rest, K, K1).

-- Means-end reasoning: plan(K, F, Plan) finds a shortest sequence of the
-- agent's actions (at most 6) whose preconditions are known to hold when
-- they are done, after which the goal F is known to hold
type plan  agent P -> formula P -> list string -> o.
type plan_n  agent P -> list (belief P) -> formula P -> int -> list string -> o.
plan(K, F, Plan) :-
    world(K, W),
    once((member(N, [0, 1, 2, 3, 4, 5, 6]), plan_n(K, W, F, N, Plan))).
plan_n(_, W, F, 0, []) :- true_in(W, F).
plan_n(K, W, F, N, [A | Plan]) :-
    N > 0,
    actions(K, As), member(action(A, Pre, Post), As),
    sat_s(W, Pre),
    after(W, action(A, Pre, Post), W1),
    not(W1 = W),
    plan_n(K, W1, F, N - 1, Plan).

-- value_rank(Order, V): how many values V is preferred to (transitively)
func value_rank  list (list string) -> string -> int.
value_rank(Order, V) = N :-
    solutions(X\ below(Order, V, X, 8), Xs), length(Xs, N).
type below  list (list string) -> string -> string -> int -> o.
below(Order, V, X, D) :-
    D > 0, member(Ch, Order), append(_, [V | Lower], Ch), member(Y, Lower),
    (X = Y ; below(Order, Y, X, D - 1)).

-- worth(K, D): the rank of the best value the desire D promotes (-1 if none)
func worth  agent P -> string -> int.
worth(K, D) = W :-
    audience(K, Order), values(K, Vs),
    foldl(L\ M0\ M\ sigma V\ sigma X\
              (if ((L = vlink(V, D, X), X > 0.0)) then M = max(M0, value_rank(Order, V)) else M = M0),
          Vs, -1, W).

-- options(K, Os): the active desires the agent could pursue: not achieved,
-- not intended, and reachable by a plan; best first (by worth)
type options  agent P -> list (pair string (list string)) -> o.
options(K, Os) :-
    desires(K, Ds),
    findall(O\ sigma D\ sigma F\ sigma P\
        (member(desire(D, F, active), Ds), not(achieved(K, D)), not(intends(K, D)),
         plan(K, F, P), O = pr(pr(0 - worth(K, D), D), P)),
        Scored),
    sort(Scored, Sorted),
    map(X\ Y\ sigma S\ sigma D\ sigma P\ (X = pr(pr(S, D), P), Y = pr(D, P)), Sorted, Os).

-- deliberate(K, K1): if the agent has no intention, commit to its best
-- option. (Intentions are reconsidered by execute: it drops an intention
-- when its goal is achieved or impossible, and reports it.)
type deliberate  agent P -> agent P -> o.
deliberate(K, K1) :-
    ( intentions(K, []), options(K, [pr(D, P) | _]) -> intend(D, P, K, K1) ; K1 = K ).

-- What the agent did in one step
kind event ::= acted string        -- performed an action of its current plan
             | succeeded string    -- the goal of an intention is achieved
             | failed string       -- an intention is impossible and dropped
             | idle.               -- no intention

-- execute(K, K1, E): one step of the current (first) intention
type execute  agent P -> agent P -> event -> o.
execute(K, K1, E) :-
    intentions(K, Is),
    ( Is = [] -> K1 = K, E = idle
    ; Is = [intention(D, Plan) | Rest],
      ( achieved(K, D) -> set_intentions(Rest, K, K1), E = succeeded(D)
      ; Plan = [A | Steps], has_action(K, A, action(_, Pre, _)), world(K, W), sat_s(W, Pre) ->
            perform(A, K, K2), set_intentions([intention(D, Steps) | Rest], K2, K1), E = acted(A)
      ; goal_of(K, D, F), plan(K, F, [A | Steps]) ->       -- replan
            perform(A, K, K2), set_intentions([intention(D, Steps) | Rest], K2, K1), E = acted(A)
      ; set_intentions(Rest, K, K1), E = failed(D) ) ).

-- pursue(K, K1, Events): deliberate and execute until there is nothing left
-- to do (at most 50 steps)
type pursue  agent P -> agent P -> list event -> o.
type pursue_n  int -> agent P -> agent P -> list event -> o.
pursue(K, K1, Es) :- pursue_n(50, K, K1, Es).
pursue_n(N, K, K1, Es) :-
    deliberate(K, K0),
    execute(K0, K2, E),
    ( E = idle -> K1 = K2, Es = []
    ; N =< 1 -> K1 = K2, Es = [E]
    ; pursue_n(N - 1, K2, K1, Es1), Es = [E | Es1] ).

-- ---------------------------------------------------------------------------
-- The agent process: serve the inbox, one message at a time. A handler
-- (on(Msg, K, K1) :- G in the block) computes the new knowledge K1; a message
-- no handler accepts leaves the agent unchanged.

type serve_agent  (M -> agent P -> agent P -> o) -> agent P -> channel M -> o.
type agent_loop   (M -> agent P -> agent P -> o) -> agent P -> channel M -> o.
serve_agent(H, K, Inbox) :- spawn(agent_loop(H, K, Inbox)).
agent_loop(H, K, Inbox) :-
    Inbox ? Msg,
    (if (H(Msg, K, K1)) then agent_loop(H, K1, Inbox) else agent_loop(H, K, Inbox)).
