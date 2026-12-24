-- cl: Cohen and Levesque's logic of intention, over finite runs.
--
-- After Meyer, Broersen & Herzig, "BDI Logics" (2012), section 2.1, and the
-- chapter "Towards a Formal Language in Law" (2023, pp. 82-83). Cohen and
-- Levesque reduce intention to belief, realistic preference, time and action:
--
--   AGoal φ  = Pref F φ ∧ Bel ¬φ                     achievement goal
--   PGoal φ  = AGoal φ ∧ (AGoal φ) U (Bel φ ∨ Bel G ¬φ)  persistent goal
--   Intend φ = PGoal φ ∧ Bel F ∃α Happ α φ            intention
--
-- Their time is linear: a run is one history. Here a run is a finite list of
-- points, each a mind (module bratman) and what happened next: a step of the
-- agent (by E) or a change in its environment (env Text):
--
--   [tp(M0, by(adopted("paris"))), tp(M1, by(refined(...))), ...]
--
-- The operators are read as follows:
--   Bel φ         φ holds in the agent's beliefs
--   Happ a φ      the agent does a next, and then φ
--   Pref F φ      realistic preference: in the future the agent expects (its
--                 own steps, from its beliefs, with no outside change) φ
--                 holds at some point, now included (so Bel φ → Pref F φ)
--   Bel G ¬φ      φ is out of reach: not believed, and no plan reaches it
--   Bel F ∃α Happ α φ   some plan of the agent's own actions reaches φ
--   F, G, X, U    over the rest of the run; U is the weak until (it also
--                 holds if its first argument holds to the end of the run)
module cl.
accumulate bratman.

kind happening ::= by bevent | env string.
kind tpoint P ::= tp (mind P) happening.

kind clf P ::= cbel (formula P)                -- Bel φ
             | ctrue
             | cnot (clf P)
             | cand (clf P) (clf P)
             | cor (clf P) (clf P)
             | cimp (clf P) (clf P)
             | cnext (clf P)                   -- X
             | cev (clf P)                     -- F (now included)
             | calways (clf P)                 -- G (now included)
             | cuntil (clf P) (clf P)          -- U (weak)
             | chapp string (clf P)            -- Happ a φ
             | cpref_ev (formula P)            -- Pref F φ
             | cout_of_reach (formula P)       -- Bel G ¬φ
             | cachievable (formula P)         -- Bel F ∃α Happ α φ
             | cagoal (formula P)
             | cpgoal (formula P)
             | cintend (formula P).

-- clsat(T, I, F): F holds at the I-th point of the run T
type clsat  list (tpoint P) -> int -> clf P -> o.
clsat(T, I, cbel(F)) :- nth(I, T, tp(M, _)), self(M, K), world(K, W), true_in(W, F).
clsat(_, _, ctrue).
clsat(T, I, cnot(F)) :- not(clsat(T, I, F)).
clsat(T, I, cand(F, G)) :- clsat(T, I, F), clsat(T, I, G).
clsat(T, I, cor(F, G)) :- once((clsat(T, I, F) ; clsat(T, I, G))).
clsat(T, I, cimp(F, G)) :- if (clsat(T, I, F)) then clsat(T, I, G) else true.
clsat(T, I, cnext(F)) :- length(T, L), I < L, clsat(T, I + 1, F).
clsat(T, I, cev(F)) :- once((nth(J, T, _), J >= I, clsat(T, J, F))).
clsat(T, I, calways(F)) :- forall((nth(J, T, _), J >= I), clsat(T, J, F)).
clsat(T, I, cuntil(F, G)) :-
    once(( nth(J, T, _), J >= I, clsat(T, J, G),
           forall((nth(K, T, _), K >= I, K < J), clsat(T, K, F))
         ; forall((nth(J, T, _), J >= I), clsat(T, J, F)) )).
clsat(T, I, chapp(A, F)) :- nth(I, T, tp(_, by(did(A)))), clsat(T, I + 1, F).
clsat(T, I, cpref_ev(F)) :- nth(I, T, tp(M, _)), pref_ev(M, F).
clsat(T, I, cout_of_reach(F)) :- nth(I, T, tp(M, _)), out_of_reach(M, F).
clsat(T, I, cachievable(F)) :- nth(I, T, tp(M, _)), self(M, K), once(plan(K, F, _)).
clsat(T, I, cagoal(F)) :- clsat(T, I, cand(cpref_ev(F), cbel(dual(F)))).
clsat(T, I, cpgoal(F)) :-
    clsat(T, I, cand(cagoal(F), cuntil(cagoal(F), cor(cbel(F), cout_of_reach(F))))).
clsat(T, I, cintend(F)) :- clsat(T, I, cand(cpgoal(F), cachievable(F))).

-- The beliefs the agent expects to pass through: its own steps from its
-- beliefs (at most N), until it is waiting
type expected_future  mind P -> int -> list (list (belief P)) -> o.
expected_future(M, N, [W | Ws]) :-
    self(M, K), world(K, W),
    ( N =< 0 -> Ws = []
    ; bratman_step(M, M1, E), (E = waiting -> Ws = [] ; expected_future(M1, N - 1, Ws)) ).

-- Pref F φ: φ holds at some point of the expected future
type pref_ev  mind P -> formula P -> o.
pref_ev(M, F) :- expected_future(M, 30, Ws), once((member(W, Ws), true_in(W, F))).

-- Bel G ¬φ: φ is not believed and no plan reaches it
type out_of_reach  mind P -> formula P -> o.
out_of_reach(M, F) :- self(M, K), world(K, W), not(true_in(W, F)), not(plan(K, F, _)).

-- cl_record(N, M, Ps, M1): N steps of the agent from M; Ps are the points
-- passed (each with the step taken from it), M1 the mind reached
type cl_record  int -> mind P -> list (tpoint P) -> mind P -> o.
cl_record(N, M, Ps, M1) :-
    ( N =< 0 -> Ps = [], M1 = M
    ; bratman_step(M, M0, E), Ps = [tp(M, by(E)) | Ps1], cl_record(N - 1, M0, Ps1, M1) ).

-- cl_record_all(M, Ps): steps until the agent is waiting (at most 30)
type cl_record_all  mind P -> list (tpoint P) -> o.
type cl_until_waiting  int -> mind P -> list (tpoint P) -> o.
cl_record_all(M, Ps) :- cl_until_waiting(30, M, Ps).
cl_until_waiting(N, M, Ps) :-
    bratman_step(M, M0, E),
    ( (E = waiting ; N =< 1) -> Ps = [tp(M, by(E))]
    ; cl_until_waiting(N - 1, M0, Ps1), Ps = [tp(M, by(E)) | Ps1] ).
