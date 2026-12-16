-- kelsen: Kelsenian normative systems and deontic operators.
--
-- After the chapter "Towards a Formal Language in Law" (Vidal-López et al.,
-- 2023, pp. 80-84), which takes three principles from Braga, Haeusler &
-- Santos (2017):
--   (I)   individuals are norms;
--   (II)  norms are ordered by a reflexive and transitive relation of
--         precedence;
--   (III) there are normative connections between norms of different
--         normative systems (or of organisations within one system);
-- and the deontic operators of the OS system: O (obligation), P
-- (permission), with (OS1) Op ≡ ¬P¬p, and F (forbidden) = O¬.
--
-- A legal order is
--
--   lorder(Norms, Precedence, Links, BasicNorms)
--
--   Norms       norm(Id, System, Addressees, Modality, Target, Condition)
--               ([] addressees: everyone); the target is an action
--               (to_do, ought-to-do) or a state of affairs (to_be,
--               ought-to-be); the norm applies when Condition holds
--   Precedence  pr(Higher, Lower)
--   Links       pr(Authorising, Authorised): the norm Authorised derives its
--               validity from Authorising (Kelsen's hierarchy of norms)
--   BasicNorms  pr(Id, System): the presupposed basic norms (Grundnormen)
--
-- A norm is valid when a chain of links leads to it from a basic norm. The
-- norms that apply to an agent are the valid ones addressed to it whose
-- condition holds in its beliefs; of two conflicting norms, the one that
-- strictly precedes the other prevails. The transitions a norm allows an
-- agent (the relations R^n_{a,g} of the chapter) are the actions that comply.
-- The whole model K, as a model of intuitionistic hybrid logic, is
-- kelsen_model, at the end of this module.
module kelsen.
accumulate agents, lists, ihl.

kind deontic ::= obliged | permitted | forbidden.
kind target P ::= to_do string | to_be (formula P).
kind norm P ::= norm string string (list string) deontic (target P) (formula P).
kind lorder P ::= lorder (list (norm P)) (list (pair string string)) (list (pair string string))
                         (list (pair string string)).

type norms_of  lorder P -> list (norm P) -> o.
norms_of(lorder(Ns, _, _, _), Ns).

-- The normative system of a norm (or of a basic norm)
type system_of  lorder P -> string -> string -> o.
system_of(lorder(Ns, _, _, Bs), N, S) :-
    once((member(norm(N, S, _, _, _, _), Ns) ; member(pr(N, S), Bs))).

-- ---------------------------------------------------------------------------
-- Validity (the hierarchy of norms)

type valid  lorder P -> string -> o.
valid(O, N) :- validity_chain(O, N, _).

-- validity_chain(O, N, C): C leads from a basic norm to N
type validity_chain  lorder P -> string -> list string -> o.
type chain_from      lorder P -> string -> list string -> list string -> o.
validity_chain(O, N, C) :- once(chain_from(O, N, [N], C)).
chain_from(lorder(_, _, _, Bs), N, Acc, Acc) :- memb(pr(N, _), Bs).
chain_from(O, N, Acc, C) :-
    O = lorder(_, _, Ls, _), member(pr(M, N), Ls), not(memb(M, Acc)),
    chain_from(O, M, [M | Acc], C).

-- (III) normative connections: links between norms of different systems
type connections  lorder P -> list (pair string string) -> o.
connections(O, Cs) :-
    O = lorder(_, _, Ls, _),
    filter(L\ sigma M\ sigma N\ sigma S\ sigma T\
               (L = pr(M, N), system_of(O, M, S), system_of(O, N, T), not(S = T)),
           Ls, Cs).

-- ---------------------------------------------------------------------------
-- (II) Precedence: the reflexive and transitive closure of the given pairs

type precedes  lorder P -> string -> string -> o.
type above     lorder P -> string -> string -> list string -> o.
precedes(O, A, B) :- once((A = B ; above(O, A, B, [A]))).
above(lorder(_, Ps, _, _), A, B, _) :- memb(pr(A, B), Ps).
above(O, A, B, Seen) :-
    O = lorder(_, Ps, _, _), member(pr(A, C), Ps), not(memb(C, Seen)),
    above(O, C, B, [C | Seen]).

type strictly_precedes  lorder P -> string -> string -> o.
strictly_precedes(O, A, B) :- precedes(O, A, B), not(precedes(O, B, A)).

-- ---------------------------------------------------------------------------
-- Applicable and prevailing norms

-- An obligation to be is a prohibition of its opposite: O φ = F ¬φ
type normal  deontic -> target P -> deontic -> target P -> o.
normal(M, T, M1, T1) :-
    if ((M = obliged, T = to_be(F))) then (M1 = forbidden, T1 = to_be(dual(F)))
    else (M1 = M, T1 = T).

-- applicable(O, Ag, W, X): the norm X is valid, addressed to the agent Ag,
-- and its condition holds in the beliefs W
type applicable  lorder P -> string -> list (belief P) -> norm P -> o.
applicable(O, Ag, W, X) :-
    norms_of(O, Ns), member(X, Ns), X = norm(Id, _, Addr, _, _, C),
    valid(O, Id), (Addr = [] ; memb(Ag, Addr)), true_in(W, C).

-- Two norms are opposed when one forbids what the other obliges or permits,
-- or when they forbid a state and its opposite
type opposed  norm P -> norm P -> o.
opposed(norm(_, _, _, M1, T1, _), norm(_, _, _, M2, T2, _)) :-
    normal(M1, T1, N1, U1), normal(M2, T2, N2, U2),
    ( N1 = forbidden, (N2 = obliged ; N2 = permitted), U1 = U2
    ; N2 = forbidden, (N1 = obliged ; N1 = permitted), U1 = U2
    ; N1 = forbidden, N2 = forbidden, U1 = to_be(F), U2 = to_be(G), G = dual(F) ).

-- prevailing(O, Ag, W, X): X applies and no opposed applicable norm strictly
-- precedes it (lex superior)
type prevailing  lorder P -> string -> list (belief P) -> norm P -> o.
prevailing(O, Ag, W, X) :-
    applicable(O, Ag, W, X), X = norm(Id, _, _, _, _, _),
    not(sigma Y\ sigma J\ (applicable(O, Ag, W, Y), Y = norm(J, _, _, _, _, _),
                           opposed(Y, X), strictly_precedes(O, J, Id))).

-- antinomy(O, Ag, W, I, J): the prevailing norms I and J are opposed: a
-- conflict precedence does not resolve
type antinomy  lorder P -> string -> list (belief P) -> string -> string -> o.
antinomy(O, Ag, W, I, J) :-
    prevailing(O, Ag, W, X), prevailing(O, Ag, W, Y), opposed(X, Y),
    X = norm(I, _, _, _, _, _), Y = norm(J, _, _, _, _, _), I < J.

-- ---------------------------------------------------------------------------
-- Deontic status, for the agent Ag in the beliefs W

type is_forbidden, is_obliged, is_permitted  lorder P -> string -> list (belief P) -> target P -> o.
is_forbidden(O, Ag, W, T) :-
    once((prevailing(O, Ag, W, norm(_, _, _, M, T0, _)), normal(M, T0, forbidden, T))).
is_obliged(O, Ag, W, to_do(A)) :-
    once(prevailing(O, Ag, W, norm(_, _, _, obliged, to_do(A), _))).
is_obliged(O, Ag, W, to_be(F)) :- is_forbidden(O, Ag, W, to_be(dual(F))).
-- (OS1) permission is the absence of a prohibition
is_permitted(O, Ag, W, T) :- not(is_forbidden(O, Ag, W, T)).

-- The states of affairs forbidden to Ag (enumerated)
type forbidden_state  lorder P -> string -> list (belief P) -> formula P -> o.
forbidden_state(O, Ag, W, F) :-
    prevailing(O, Ag, W, norm(_, _, _, M, T0, _)), normal(M, T0, forbidden, to_be(F)).

-- violations(O, Ag, W, Ids): the prevailing norms whose forbidden state holds
type violations  lorder P -> string -> list (belief P) -> list string -> o.
violations(O, Ag, W, Ids) :-
    solutions(I\ sigma M\ sigma T0\ sigma F\
                  (prevailing(O, Ag, W, norm(I, _, _, M, T0, _)),
                   normal(M, T0, forbidden, to_be(F)), true_in(W, F)),
              Ids).

-- ---------------------------------------------------------------------------
-- Norms and the agent's actions (R^n_{a,g})

-- complies(O, K, A): the agent K may do its action A: the action is not
-- forbidden to it, and does not bring about a forbidden state
type complies  lorder P -> agent P -> string -> o.
complies(O, K, A) :-
    agent_name(K, Ag), world(K, W), has_action(K, A, Act),
    not(is_forbidden(O, Ag, W, to_do(A))),
    not(sigma F\ (forbidden_state(O, Ag, W, F), brings_about(W, Act, F))).

-- fulfils(O, K, A): the action A brings about a state the agent is obliged to
type fulfils  lorder P -> agent P -> string -> o.
fulfils(O, K, A) :-
    agent_name(K, Ag), world(K, W), has_action(K, A, Act),
    once((forbidden_state(O, Ag, W, G), F = dual(G), brings_about(W, Act, F))).

-- The actions of K that comply with the legal order
type lawful_actions  lorder P -> agent P -> list string -> o.
lawful_actions(O, K, As) :-
    actions(K, Xs),
    solutions(A\ sigma Pre\ sigma Post\ (member(action(A, Pre, Post), Xs), complies(O, K, A)), As).

-- ---------------------------------------------------------------------------
-- Combining legal orders, and the model K = <(N, <), {D, R^n_{a,g}, ν}>

-- merge_orders(Os, O): the norms, precedence, links and basic norms of all
-- the orders Os (e.g. the system blocks an agent obeys)
type merge_orders  list (lorder P) -> lorder P -> o.
merge_orders([], lorder([], [], [], [])).
merge_orders([lorder(N, P, L, B) | Os], lorder(N1, P1, L1, B1)) :-
    merge_orders(Os, lorder(N2, P2, L2, B2)),
    append(N, N2, N1), append(P, P2, P1), append(L, L2, L1), append(B, B2, B1).

-- A transition of an agent: from its beliefs, by one of its actions, to its
-- beliefs afterwards (an element of D × a × D)
kind trans P ::= trans string (list (belief P)) string (list (belief P)).

-- allows(O, N, K, A): the norm N does not stand against the agent K doing A:
-- N does not apply to K, or it neither forbids A nor forbids a state A
-- brings about
type allows  lorder P -> string -> agent P -> string -> o.
allows(O, N, K, A) :-
    agent_name(K, Ag), world(K, W), has_action(K, A, Act),
    not(sigma X\ sigma M\ sigma T0\ sigma T\
            (norms_of(O, Ns), member(X, Ns), X = norm(N, _, _, M, T0, _),
             applicable(O, Ag, W, X), normal(M, T0, forbidden, T), against(T, A, W, Act))).

type against  target P -> string -> list (belief P) -> action P -> o.
against(to_do(A), A, _, _).
against(to_be(F), _, W, Act) :- brings_about(W, Act, F).

-- norm_relation(O, N, Ks, Ts): R^n_{a,g} for the norm N and the agents Ks:
-- the transitions of the agents, by the actions they have the opportunity
-- to do, that N allows
type norm_relation  lorder P -> string -> list (agent P) -> list (trans P) -> o.
norm_relation(O, N, Ks, Ts) :-
    solutions(T\ sigma K\ sigma As\ sigma A\ sigma Pre\ sigma Post\ sigma Ag\ sigma W\ sigma W1\
                  (member(K, Ks), actions(K, As), member(action(A, Pre, Post), As),
                   world(K, W), sat_s(W, Pre), allows(O, N, K, A),
                   after(W, action(A, Pre, Post), W1), agent_name(K, Ag), T = trans(Ag, W, A, W1)),
              Ts).

-- ---------------------------------------------------------------------------
-- K as a model of intuitionistic hybrid logic (module ihl)
--
-- The chapter defines a Kelsenian normative system as an IHL model
--   K = <(N, <), {D, emptyset, R^n_{a,g}, nu}>  with  R^n_{a,g} = U_i <_i,
-- and its components are those of an IHL model <(S, <=), {W_s, ~_s, <_s, nu_s}>,
-- position by position:
--   S, <=  the norms (and basic norms), a norm below the norm it derives its
--          validity from (the order grows towards the higher norms, which
--          allow at least as much: they set the frame the lower norms narrow)
--   W_s    D, the same at every norm: the agents' belief states now, and after
--          each action they have the opportunity to do
--   ~_s    emptyset: no worlds are identified
--   <_s    R^n_{a,g}: the transitions the norm n allows the agents
--   nu_s   nu: what the agents believe; a belief of certainty 1 in p makes p
--          true, a belief of certainty -1 makes not_p true
-- The names of the agents are nominals for their present worlds.

-- The transitions a norm allows: those it allows together with every norm its
-- validity derives from (cumulative: the model is monotone by construction),
-- or those it allows on its own (separate: ihl_problems then reports a lower
-- norm that permits what a higher one forbids)
kind kframe ::= cumulative | separate.

-- The name of an agent's world: "agent:now", or "agent:action" after the action
func world_name  agent P -> string -> string.
world_name(K, A) = N ^ ":" ^ A :- agent_name(K, N).

-- The agent K has the opportunity to do A; W1 are its beliefs afterwards
type kstep  agent P -> string -> list (belief P) -> o.
kstep(K, A, W1) :-
    actions(K, As), member(action(A, Pre, Post), As), world(K, W), sat_s(W, Pre),
    after(W, action(A, Pre, Post), W1).

-- allowed_at(O, F, N, K, A): at the norm N, in the frame F, K may do A
type allowed_at  lorder P -> kframe -> string -> agent P -> string -> o.
allowed_at(O, cumulative, N, K, A) :- validity_chain(O, N, C), all(M\ allows(O, M, K, A), C).
allowed_at(O, separate, N, K, A) :- allows(O, N, K, A).

-- kelsen_model(O, Ks, F, M): the legal order O, for the agents Ks, as the IHL
-- model M
type kelsen_model  lorder P -> list (agent P) -> kframe -> ihl_model -> o.
kelsen_model(O, Ks, F, ihl(Order, States, Noms)) :-
    O = lorder(Ns, _, Ls, Bs),
    map(X\ I\ sigma S\ sigma Ad\ sigma Mo\ sigma T\ sigma C\ X = norm(I, S, Ad, Mo, T, C), Ns, Ids0),
    map(B\ I\ sigma S\ B = pr(I, S), Bs, Bids), append(Bids, Ids0, Ids),
    solutions(Wn\ sigma K\ sigma A\ sigma W1\
        (member(K, Ks), (Wn = world_name(K, "now") ; (kstep(K, A, W1), Wn = world_name(K, A)))),
        Worlds),
    solutions(V\ sigma K\ sigma A\ sigma W\ sigma P\ sigma X\
        (member(K, Ks), ((world(K, W), A = "now") ; kstep(K, A, W)), member(belief(P, X), W),
         ( X >= 1.0, V = pr(term_to_string(P), world_name(K, A))
         ; X =< -1.0, V = pr("not_" ^ term_to_string(P), world_name(K, A)) )),
        Val),
    map(L\ Q\ sigma M\ sigma N\ (L = pr(M, N), Q = pr(N, M)), Ls, Order),
    map(N\ St\ sigma Acc\
            (solutions(E\ sigma K\ sigma A\ sigma W1\
                 (member(K, Ks), kstep(K, A, W1), allowed_at(O, F, N, K, A),
                  E = pr(world_name(K, "now"), world_name(K, A))),
                 Acc),
             St = kstate(N, Worlds, [], Acc, Val)),
        Ids, States),
    map(K\ G\ sigma Nm\ (agent_name(K, Nm), G = pr(Nm, world_name(K, "now"))), Ks, Noms).

-- ---------------------------------------------------------------------------
-- Coupled Multi-Agent Kelsenian IHL Model (`joint_kelsen_model`)
--
-- Unlike `kelsen_model` (which isolates each agent in private 1-step islands
-- `"ag:now" -> "ag:act"`), `joint_kelsen_model` places all agents `Ks` in a
-- single shared world domain `D` starting from `SharedW0` (`"now"`) and unrolls
-- multi-agent causal interaction up to `Horizon` steps:
--   1. Causal coupling: an action by `Ag1` mutates the shared world `W -> W1`,
--      enabling or disabling `Ag2`'s preconditions and triggering or defeating
--      norms addressed to `Ag2` at the resulting joint world.
--   2. Strategic/deontic coupling: transitions retain `iedge(D, Ag, Act, E)`
--      labels inside `mkstate`, supporting both global `idia`/`ibox` over
--      R^n_{a,g} = U_{Ag,Act} <_{n,Ag,Act} and indexed modalities `idia_ag`,
--      `ibox_ag`, `idia_act`, `ibox_act`.

kind jnode P ::= jnode string (list (belief P)).
kind jstep P ::= jstep string (list (belief P)) string string (action P) string.

type allows_in  lorder P -> string -> string -> list (belief P) -> string -> action P -> o.
allows_in(O, N, Ag, W, A, Act) :-
    not(sigma X\ sigma M\ sigma T0\ sigma T\
            (norms_of(O, Ns), member(X, Ns), X = norm(N, _, _, M, T0, _),
             applicable(O, Ag, W, X), normal(M, T0, forbidden, T), against(T, A, W, Act))).

type allowed_in  lorder P -> kframe -> string -> string -> list (belief P) -> string -> action P -> o.
allowed_in(O, cumulative, N, Ag, W, A, Act) :-
    validity_chain(O, N, C), all(M\ allows_in(O, M, Ag, W, A, Act), C).
allowed_in(O, separate, N, Ag, W, A, Act) :-
    allows_in(O, N, Ag, W, A, Act).

func joint_next_name  string -> string -> string -> string.
joint_next_name(WName, Ag, Act) =
    (if (WName = "now") then
        Ag ^ ":" ^ Act
    else
        WName ^ ">" ^ Ag ^ ":" ^ Act).

type expand_jnode  list (agent P) -> jnode P -> list (pair (jnode P) (jstep P)) -> o.
expand_jnode(Ks, jnode(WName, W), Pairs) :-
    findall(Pr\ sigma K\ sigma Ag\ sigma As\ sigma A\ sigma Pre\ sigma Post\ sigma Act\ sigma W1\ sigma Next\
        (member(K, Ks), agent_name(K, Ag), actions(K, As),
         member(Act, As), Act = action(A, Pre, Post),
         sat_s(W, Pre), after(W, Act, W1),
         Next = joint_next_name(WName, Ag, A),
         Pr = pr(jnode(Next, W1), jstep(WName, W, Ag, A, Act, Next))),
        Pairs).

type expand_jfrontier  list (agent P) -> list (jnode P) -> list (jnode P) -> list (jstep P) -> o.
expand_jfrontier(_, [], [], []).
expand_jfrontier(Ks, [Nd | Nds], NextNodes, Steps) :-
    expand_jnode(Ks, Nd, Pairs),
    map(P\ Jn\ sigma Js\ P = pr(Jn, Js), Pairs, NdChildren),
    map(P\ Js\ sigma Jn\ P = pr(Jn, Js), Pairs, NdSteps),
    expand_jfrontier(Ks, Nds, RestNodes, RestSteps),
    append(NdChildren, RestNodes, NextNodes),
    append(NdSteps, RestSteps, Steps).

type unroll_joint
    list (agent P) -> int -> list (jnode P) ->
    list (jnode P) -> list (jstep P) ->
    list (jnode P) -> list (jstep P) -> o.

unroll_joint(Ks, Depth, Frontier, AccNodes, AccSteps, AllNodes, AllSteps) :-
    (if (Depth =< 0 ; Frontier = []) then
        (AllNodes = AccNodes, AllSteps = AccSteps)
    else
        (expand_jfrontier(Ks, Frontier, NextFrontier, NewSteps),
         append(AccNodes, NextFrontier, AccNodes1),
         append(AccSteps, NewSteps, AccSteps1),
         D1 is Depth - 1,
         unroll_joint(Ks, D1, NextFrontier, AccNodes1, AccSteps1, AllNodes, AllSteps))).

type joint_kelsen_model
    lorder P -> list (agent P) -> list (belief P) -> kframe -> int -> ihl_model -> o.

joint_kelsen_model(O, Ks, SharedW0, F, Horizon, ihl(Order, States, Noms)) :-
    O = lorder(Ns, _, Ls, Bs),
    map(X\ I\ sigma S\ sigma Ad\ sigma Mo\ sigma T\ sigma C\ X = norm(I, S, Ad, Mo, T, C), Ns, Ids0),
    map(B\ I\ sigma S\ B = pr(I, S), Bs, Bids), append(Bids, Ids0, Ids),
    Root = jnode("now", SharedW0),
    unroll_joint(Ks, Horizon, [Root], [Root], [], AllNodes, AllSteps),
    map(Jn\ Wn\ sigma W\ Jn = jnode(Wn, W), AllNodes, Worlds),
    solutions(V\ sigma Wn\ sigma W\ sigma P\ sigma X\
        (member(jnode(Wn, W), AllNodes), member(belief(P, X), W),
         ( X >= 1.0, V = pr(term_to_string(P), Wn)
         ; X =< -1.0, V = pr("not_" ^ term_to_string(P), Wn) )),
        Val),
    map(L\ Q\ sigma M\ sigma N\ (L = pr(M, N), Q = pr(N, M)), Ls, Order),
    map(N\ St\ sigma Edges\
            (solutions(Ed\ sigma D\ sigma W\ sigma Ag\ sigma A\ sigma Act\ sigma E\
                 (member(jstep(D, W, Ag, A, Act, E), AllSteps),
                  allowed_in(O, F, N, Ag, W, A, Act),
                  Ed = iedge(D, Ag, A, E)),
                 Edges),
             St = mkstate(N, Worlds, [], Edges, [], Val)),
        Ids, States),
    map(K\ G\ sigma Nm\ (agent_name(K, Nm), G = pr(Nm, "now")), Ks, AgNoms),
    Noms = [pr("now", "now") | AgNoms].
