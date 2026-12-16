-- bratman: Bratman's theory of intention (Intention, Plans, and Practical
-- Reason, 1987), as summarised in J.-J. Ch. Meyer, J. Broersen & A. Herzig,
-- "BDI Logics" (2012), section 2:
--
--   * an intention is a high-level, partial plan: a tree of ends and means
--     whose open tasks are refined, step by step, into more precise plans;
--   * intentions are a filter of admissibility: an option is adopted, and a
--     means chosen, only if it is consistent with what the agent already
--     intends and believes ("it should be possible to do all that I intend
--     in a world in which my beliefs are true");
--   * intentions have inertia: they are not reconsidered because a better
--     option appears, and a refinement, once chosen, is kept;
--   * an intention is abandoned only when it is achieved, when it is believed
--     impossible, or when the end it is instrumental to is abandoned;
--   * an agent does not intend the side effects it expects (the dentist).
--
-- The mind of an agent is its knowledge (module agents), the methods that
-- refine abstract tasks, and its intentions:
--
--   mind(K, Methods, Intentions)
--
-- A method  method(Task, Name, Conditions, Steps)  refines the abstract task
-- Task into Steps (abstract tasks or actions of the agent) when the
-- Conditions are known. An intention is held for a desire; its root task is
-- the desire itself. A desire without methods is refined by a plan (plan,
-- module agents).
module bratman.
accumulate agents, lists.

kind method P ::= method string string (list (cond P)) (list string).

-- What is left to do of an intention
kind task ::= prim string                     -- an action of the agent
            | open string                     -- an abstract task, not yet refined
            | node string string (list task). -- a task refined by a method: what is left

kind bint ::= bint string task.               -- an intention for a desire

kind mind P ::= mind (agent P) (list (method P)) (list bint).

-- What the agent did in one step
kind bevent ::= adopted string                -- formed an intention for a desire
              | refined string string         -- chose a method for a task
              | did string                    -- did an action
              | reached string                -- an intention is achieved
              | reconsidered string string    -- intention, task whose means are given up
              | abandoned string              -- an intention is believed impossible
              | waiting.                      -- no intention, no admissible option

-- ---------------------------------------------------------------------------
-- The parts of a mind

type self        mind P -> agent P -> o.
type methods_of  mind P -> list (method P) -> o.
type plans_of    mind P -> list bint -> o.
self(mind(K, _, _), K).
methods_of(mind(_, Ms, _), Ms).
plans_of(mind(_, _, Bs), Bs).

type set_self   agent P -> mind P -> mind P -> o.
type set_plans  list bint -> mind P -> mind P -> o.
set_self(K, mind(_, Ms, Bs), mind(K, Ms, Bs)).
set_plans(Bs, mind(K, Ms, _), mind(K, Ms, Bs)).

-- A task is abstract when some method refines it
type abstract  mind P -> string -> o.
abstract(M, N) :- methods_of(M, Ms), memb(method(N, _, _, _), Ms).

func task_of  mind P -> string -> task.
task_of(M, N) = (if (abstract(M, N)) then open(N) else prim(N)).

type with_world  agent P -> list (belief P) -> agent P -> o.
with_world(agent(N, _, A, D, V, O, I), W, agent(N, W, A, D, V, O, I)).

-- ---------------------------------------------------------------------------
-- Looking ahead: can the tasks be carried out?

-- run(M, W, Ts, W1, D): the tasks Ts can be carried out from the beliefs W,
-- refining each open task by one of its methods (a desire without methods by
-- a plan), with the preconditions of every action known when it is done;
-- W1 are the beliefs afterwards. D bounds the depth of refinement.
type run   mind P -> list (belief P) -> list task -> list (belief P) -> int -> o.
type run1  mind P -> list (belief P) -> task -> list (belief P) -> int -> o.
run(_, W, [], W, _).
run(M, W, [T | Ts], W2, D) :- run1(M, W, T, W1, D), run(M, W1, Ts, W2, D).
run1(M, W, prim(A), W1, _) :-
    self(M, K), has_action(K, A, Act), Act = action(_, Pre, _), sat_s(W, Pre),
    after(W, Act, W1).
run1(M, W, node(_, _, Ts), W1, D) :- run(M, W, Ts, W1, D).
run1(M, W, open(N), W1, D) :-
    D > 0,
    ( abstract(M, N) ->
        methods_of(M, Ms), member(method(N, _, C, Subs), Ms), sat_s(W, C),
        map(S\ T\ T = task_of(M, S), Subs, Ts), run(M, W, Ts, W1, D - 1)
    ; self(M, K), goal_of(K, N, F), with_world(K, W, KW), plan(KW, F, P),
      map(S\ T\ T = prim(S), P, Ts), run(M, W, Ts, W1, D - 1) ).

-- consistent(M, Bs): the intentions Bs can all be carried out, one after the
-- other, from what the agent believes, and then all their goals hold
type consistent  mind P -> list bint -> o.
consistent(M, Bs) :-
    self(M, K), world(K, W),
    map(B\ T\ sigma D\ B = bint(D, T), Bs, Ts),
    once((run(M, W, Ts, W1, 6),
          all(B\ sigma D\ sigma T\ sigma F\ (B = bint(D, T), goal_of(K, D, F), true_in(W1, F)), Bs))).

-- admissible(M, D): an intention for the desire D would be consistent with
-- the agent's intentions and beliefs (the filter of admissibility)
type admissible  mind P -> string -> o.
admissible(M, D) :-
    plans_of(M, Bs), append(Bs, [bint(D, open(D))], Bs1), consistent(M, Bs1).

type intended  mind P -> string -> o.
intended(M, D) :- plans_of(M, Bs), memb(bint(D, _), Bs).

-- options(M, Os): the desires the agent could adopt as intentions: active,
-- not achieved, not intended and admissible; best first (by worth)
type bratman_options  mind P -> list string -> o.
bratman_options(M, Os) :-
    self(M, K), desires(K, Ds),
    findall(O\ sigma D\ sigma F\
        (member(desire(D, F, active), Ds), not(achieved(K, D)), not(intended(M, D)),
         admissible(M, D), O = pr(0 - worth(K, D), D)),
        Scored),
    sort(Scored, Sorted),
    map(X\ Y\ sigma S\ X = pr(S, Y), Sorted, Os).

-- ---------------------------------------------------------------------------
-- Task trees

-- The first thing left to do
type front  task -> task -> o.
front(prim(A), prim(A)).
front(open(N), open(N)).
front(node(_, _, [T | _]), L) :- front(T, L).

-- Replace the first thing left to do
type set_front  task -> task -> task -> o.
set_front(prim(_), New, New).
set_front(open(_), New, New).
set_front(node(N, Mn, [T | Ts]), New, node(N, Mn, [T1 | Ts])) :- set_front(T, New, T1).

-- Remove the first action (it is done) and the tasks it finishes
type pop_front  task -> task -> o.
pop_front(node(N, Mn, [T | Ts]), node(N, Mn, Ts1)) :-
    ( T = prim(_) -> Ts1 = Ts
    ; pop_front(T, T1), (T1 = node(_, _, []) -> Ts1 = Ts ; Ts1 = [T1 | Ts]) ).

-- A refinement of the task N in the current beliefs
type candidate  mind P -> string -> string -> task -> o.
candidate(M, N, Mn, node(N, Mn, Ts)) :-
    self(M, K), world(K, W),
    ( abstract(M, N) ->
        methods_of(M, Ms), member(method(N, Mn, C, Subs), Ms), sat_s(W, C),
        map(S\ T\ T = task_of(M, S), Subs, Ts)
    ; goal_of(K, N, F), plan(K, F, P), Mn = "plan", map(S\ T\ T = prim(S), P, Ts) ).

-- The paths (child positions from the root) to the refined tasks of a tree
type node_path  task -> list int -> list int -> o.
node_path(node(_, _, _), P, P).
node_path(node(_, _, Ts), P0, P) :- nth(I, Ts, C), append(P0, [I], P1), node_path(C, P1, P).

-- Give up the refinement of the task at a path: it is open again
type reset_at  task -> list int -> task -> string -> o.
reset_at(node(N, _, _), [], open(N), N).
reset_at(node(N, Mn, Ts), [I | P], node(N, Mn, Ts1), Name) :-
    nth(I, Ts, C), reset_at(C, P, C1, Name), replace_nth(Ts, I, C1, Ts1).

type replace_nth  list task -> int -> task -> list task -> o.
replace_nth([_ | Ts], 1, X, [X | Ts]).
replace_nth([T | Ts], I, X, [T | Ts1]) :- I > 1, replace_nth(Ts, I - 1, X, Ts1).

-- repair(M, D, T, T1, Name): give up the means of the deepest task whose
-- reconsideration makes the intentions consistent again; the higher-level
-- choices are kept, and the means instrumental to the task go with it
type repair  mind P -> string -> task -> task -> string -> o.
repair(M, D, T, T1, Name) :-
    plans_of(M, [_ | Rest]),
    solutions(X\ sigma P\ sigma L\ (node_path(T, [], P), length(P, L), X = pr(0 - L, P)), Cands),
    once((member(pr(_, P), Cands), reset_at(T, P, T1, Name),
          consistent(M, [bint(D, T1) | Rest]))).

-- ---------------------------------------------------------------------------
-- One step of practical reasoning

-- bratman_step(M, M1, E): work on the current (first) intention: drop it if
-- it is achieved; if it can no longer be carried out, reconsider its means or
-- abandon it; otherwise refine its first open task or do its first action.
-- With no intention, adopt the best admissible option.
type bratman_step  mind P -> mind P -> bevent -> o.
bratman_step(M, M1, E) :-
    self(M, K), plans_of(M, Bs),
    ( Bs = [] ->
        ( bratman_options(M, [D | _]) -> set_plans([bint(D, open(D))], M, M1), E = adopted(D)
        ; M1 = M, E = waiting )
    ; Bs = [bint(D, T) | Rest],
      ( achieved(K, D) -> set_plans(Rest, M, M1), E = reached(D)
      ; not(consistent(M, Bs)) ->
          ( repair(M, D, T, T1, Name) -> set_plans([bint(D, T1) | Rest], M, M1), E = reconsidered(D, Name)
          ; set_plans(Rest, M, M1), E = abandoned(D) )
      ; front(T, open(N)) ->
          once((candidate(M, N, Mn, Sub), set_front(T, Sub, T1),
                consistent(M, [bint(D, T1) | Rest]))),
          set_plans([bint(D, T1) | Rest], M, M1), E = refined(N, Mn)
      ; front(T, prim(A)),
        perform(A, K, K1), pop_front(T, T1),
        set_self(K1, M, M0), set_plans([bint(D, T1) | Rest], M0, M1), E = did(A) ) ).

-- bratman_run(N, M, M1, Es): at most N steps, until the agent is waiting
type bratman_run  int -> mind P -> mind P -> list bevent -> o.
bratman_run(N, M, M1, Es) :-
    ( N =< 0 -> M1 = M, Es = []
    ; bratman_step(M, M0, E),
      ( E = waiting -> M1 = M0, Es = [E]
      ; bratman_run(N - 1, M0, M1, Es1), Es = [E | Es1] ) ).

-- ---------------------------------------------------------------------------
-- What the agent intends and expects

-- intends_that(M, F): F is the goal of one of the agent's intentions
type intends_that  mind P -> formula P -> o.
intends_that(M, F) :-
    self(M, K), plans_of(M, Bs), once((member(bint(D, _), Bs), goal_of(K, D, F))).

-- intends_means(M, N): the task or action N is part of an intention
type intends_means  mind P -> string -> o.
intends_means(M, N) :- plans_of(M, Bs), once((member(bint(_, T), Bs), in_task(N, T))).

type in_task  string -> task -> o.
in_task(N, prim(N)).
in_task(N, open(N)).
in_task(N, node(N, _, _)).
in_task(N, node(_, _, Ts)) :- member(T, Ts), in_task(N, T).

-- expects(M, P): the agent believes P will hold once it has carried out its
-- intentions (a side effect it expects is not thereby intended)
type expects  mind P -> P -> o.
expects(M, P) :-
    self(M, K), world(K, W), plans_of(M, Bs),
    map(B\ T\ sigma D\ B = bint(D, T), Bs, Ts),
    once(run(M, W, Ts, W1, 6)), known(W1, cond(P, 1.0)).

-- The means chosen for a task, if it is refined
type means_of  mind P -> string -> string -> o.
means_of(M, N, Mn) :- plans_of(M, Bs), once((member(bint(_, T), Bs), node_in(N, Mn, T))).

type node_in  string -> string -> task -> o.
node_in(N, Mn, node(N, Mn, _)).
node_in(N, Mn, node(_, _, Ts)) :- member(T, Ts), node_in(N, Mn, T).

-- A task tree as text: refined tasks as name{method: ...}, open tasks as name?
func show_task  task -> string.
show_task(prim(A)) = A.
show_task(open(N)) = N ^ "?".
show_task(node(N, Mn, Ts)) = N ^ "{" ^ Mn ^ ": " ^ join(", ", Xs) ^ "}" :-
    map(T\ X\ X = show_task(T), Ts, Xs).
