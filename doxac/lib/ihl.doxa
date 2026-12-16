-- ihl: a model checker for intuitionistic hybrid logic (IHL) on finite
-- single-agent and coupled multi-agent models.
--
-- After the chapter "Towards a Formal Language in Law" (Vidal-López et al.,
-- 2023, p. 82), which takes its models from Braüner & de Paiva (2006):
--
--   K = ((S, ≤), {W_s, ∼_s, ≺_s, ν_s} for s ∈ S)
--
-- S are states of knowledge, preordered by ≤; at each state s, W_s are the
-- possible worlds known, ∼_s identifies worlds, ≺_s is the accessibility
-- relation and ν_s the valuation. Everything ontic grows along ≤: s ≤ t implies
-- W_s ⊆ W_t, ∼_s ⊆ ∼_t, ≺_s ⊆ ≺_t and ν_s(p) ⊆ ν_t(p). An assignment g gives
-- each nominal a world.
--
-- Multi-agent semantic coupling (`mkstate`):
--   1. Labeled transitions `iedge(D, Ag, Act, E)` preserve agent and action
--      identity over a shared world domain W_s, with global accessibility
--      ≺_s = ⋃_{Ag, Act} ≺_{s, Ag, Act} plus indexed modalities [Ag], <Ag>,
--      [Ag:Act], <Ag:Act>.
--   2. Agent-indexed epistemic indistinguishability `ieq(Ag, D, E)` (≈_{s, Ag})
--      models multi-agent uncertainty and refines contravariantly along ≤
--      (s ≤ t implies ≈_{t, Ag} ⊆ ≈_{s, Ag} on W_s unless D ∼_t E) as agents
--      communicate (`comm_ihl_model`), making intuitionistic knowledge K_Ag φ
--      (`iknow`) persistent across growing states of information.
module ihl.
accumulate lists.

-- Labeled multi-agent transition: iedge(FromWorld, Agent, Action, ToWorld)
kind iedge ::= iedge string string string string.

-- Agent-indexed epistemic indistinguishability: ieq(Agent, World1, World2)
kind ieq   ::= ieq string string string.

-- Communicative refinement step: comm_step(NextState, Sender, Receiver, Prop)
kind comm_step ::= comm_step string string string string.

kind kstate ::=
    kstate  string (list string) (list (pair string string))
                   (list (pair string string)) (list (pair string string))
  | mkstate string (list string) (list (pair string string))
                   (list iedge) (list ieq) (list (pair string string)).

kind ihl_model ::= ihl (list (pair string string)) (list kstate) (list (pair string string)).

kind ihf ::= iprop string | inom string | itop | ibot
           | iand ihf ihf | ior ihf ihf | iimp ihf ihf | ineg ihf
           | ibox ihf | idia ihf | iat string ihf
           | isingle string                  -- Q p: p denotes a single world
           | ibox_ag string ihf              -- [Ag] A
           | idia_ag string ihf              -- <Ag> A
           | ibox_act string string ihf      -- [Ag:Act] A
           | idia_act string string ihf      -- <Ag:Act> A
           | iknow string ihf                -- K_Ag A (intuitionistic knowledge)
           | iep_dia string ihf.             -- E_Ag A (epistemic possibility at s)

-- ---------------------------------------------------------------------------
-- The parts of a model

func kstate_name  kstate -> string.
kstate_name(kstate(N, _, _, _, _))     = N.
kstate_name(mkstate(N, _, _, _, _, _)) = N.

type ihl_states  ihl_model -> list string -> o.
ihl_states(ihl(_, Ss, _), Ns) :-
    map(X\ N\ N = kstate_name(X), Ss, Ns).

type kst  ihl_model -> string -> kstate -> o.
kst(ihl(_, Ss, _), S, X) :- once((member(X, Ss), kstate_name(X) = S)).

type worlds_at  ihl_model -> string -> list string -> o.
worlds_at(M, S, Ws) :- kst(M, S, kstate(_, Ws, _, _, _)).
worlds_at(M, S, Ws) :- kst(M, S, mkstate(_, Ws, _, _, _, _)).

type ontic_sim  ihl_model -> string -> list (pair string string) -> o.
ontic_sim(M, S, Sim) :- kst(M, S, kstate(_, _, Sim, _, _)).
ontic_sim(M, S, Sim) :- kst(M, S, mkstate(_, _, Sim, _, _, _)).

-- s ≤ t
type ile      ihl_model -> string -> string -> o.
type le_path  ihl_model -> string -> string -> list string -> o.
ile(M, S, T) :- once((S = T ; le_path(M, S, T, [S]))).
le_path(ihl(O, _, _), S, T, _) :- memb(pr(S, T), O).
le_path(M, S, T, Seen) :-
    M = ihl(O, _, _), member(pr(S, U), O), not(memb(U, Seen)), le_path(M, U, T, [U | Seen]).

-- the states t with s ≤ t
type later  ihl_model -> string -> string -> o.
later(M, S, T) :- ihl_states(M, Ns), member(T, Ns), ile(M, S, T).

-- d ∼_s e (ontic world identification)
type same       ihl_model -> string -> string -> string -> o.
type same_path  list (pair string string) -> string -> string -> list string -> o.
same(M, S, D, E) :- ontic_sim(M, S, Sim), once((D = E ; same_path(Sim, D, E, [D]))).
same_path(Sim, D, E, _) :- once((memb(pr(D, E), Sim) ; memb(pr(E, D), Sim))).
same_path(Sim, D, E, Seen) :-
    (member(pr(D, F), Sim) ; member(pr(F, D), Sim)), not(memb(F, Seen)),
    same_path(Sim, F, E, [F | Seen]).

-- Global accessibility d ≺_s e (union over all agents and actions in mkstate)
type acc  ihl_model -> string -> string -> string -> o.
acc(M, S, D, E) :- kst(M, S, kstate(_, _, _, A, _)), member(pr(D, E), A).
acc(M, S, D, E) :- kst(M, S, mkstate(_, _, _, Es, _, _)), member(iedge(D, _, _, E), Es).

-- Agent- and action-indexed accessibility in coupled multi-agent models
type acc_ag   ihl_model -> string -> string -> string -> string -> o.
type acc_act  ihl_model -> string -> string -> string -> string -> string -> o.
acc_ag(M, S, Ag, D, E) :-
    kst(M, S, mkstate(_, _, _, Es, _, _)), member(iedge(D, Ag, _, E), Es).
acc_act(M, S, Ag, Act, D, E) :-
    kst(M, S, mkstate(_, _, _, Es, _, _)), member(iedge(D, Ag, Act, E), Es).

-- Epistemic indistinguishability d ≈_{s, Ag} e (closed with ∼_s to an equivalence)
type ep_links  ihl_model -> string -> string -> list (pair string string) -> o.
ep_links(M, S, Ag, Pairs) :-
    kst(M, S, kstate(_, _, Sim, _, _)), Pairs = Sim, _ = Ag.
ep_links(M, S, Ag, Pairs) :-
    kst(M, S, mkstate(_, _, Sim, _, Eqs, _)),
    findall(P\ sigma U\ sigma V\ (member(ieq(Ag, U, V), Eqs), P = pr(U, V)), AgPairs),
    append(Sim, AgPairs, Pairs).

type ep_same   ihl_model -> string -> string -> string -> string -> o.
ep_same(M, S, Ag, D, E) :-
    ep_links(M, S, Ag, Pairs),
    once((D = E ; same_path(Pairs, D, E, [D]))).

type ep_agents_at  ihl_model -> string -> list string -> o.
ep_agents_at(M, S, Ags) :-
    ( kst(M, S, mkstate(_, _, _, _, Eqs, _)) ->
        solutions(Ag\ sigma D\ sigma E\ member(ieq(Ag, D, E), Eqs), Ags)
    ; Ags = [] ).

type val  ihl_model -> string -> string -> string -> o.
val(M, S, P, D) :- kst(M, S, kstate(_, _, _, _, V)), memb(pr(P, D), V).
val(M, S, P, D) :- kst(M, S, mkstate(_, _, _, _, _, V)), memb(pr(P, D), V).

type assign  ihl_model -> string -> string -> o.
assign(ihl(_, _, G), A, D) :- memb(pr(A, D), G).

-- ---------------------------------------------------------------------------
-- Satisfaction

-- isat(M, S, D, A): A holds at the state S and the world D
type isat  ihl_model -> string -> string -> ihf -> o.
isat(M, S, D, iprop(P)) :- val(M, S, P, D).
isat(M, S, D, inom(A)) :- assign(M, A, E), same(M, S, D, E).
isat(_, _, _, itop).
isat(M, S, D, iand(A, B)) :- isat(M, S, D, A), isat(M, S, D, B).
isat(M, S, D, ior(A, B)) :- once((isat(M, S, D, A) ; isat(M, S, D, B))).
isat(M, S, D, iimp(A, B)) :-
    forall((later(M, S, T), worlds_at(M, T, Ws), memb(D, Ws), isat(M, T, D, A)), isat(M, T, D, B)).
isat(M, S, D, ineg(A)) :- isat(M, S, D, iimp(A, ibot)).
isat(M, S, D, ibox(A)) :- forall((later(M, S, T), acc(M, T, D, E)), isat(M, T, E, A)).
isat(M, S, D, idia(A)) :- once((acc(M, S, D, E), isat(M, S, E, A))).
isat(M, S, _, iat(A, B)) :- assign(M, A, E), isat(M, S, E, B).
isat(M, S, _, isingle(P)) :- forall(later(M, S, T), one_class(M, T, P)).

-- Multi-agent action/strategic modalities
isat(M, S, D, ibox_ag(Ag, A)) :-
    forall((later(M, S, T), acc_ag(M, T, Ag, D, E)), isat(M, T, E, A)).
isat(M, S, D, idia_ag(Ag, A)) :-
    once((acc_ag(M, S, Ag, D, E), isat(M, S, E, A))).
isat(M, S, D, ibox_act(Ag, Act, A)) :-
    forall((later(M, S, T), acc_act(M, T, Ag, Act, D, E)), isat(M, T, E, A)).
isat(M, S, D, idia_act(Ag, Act, A)) :-
    once((acc_act(M, S, Ag, Act, D, E), isat(M, S, E, A))).

-- Multi-agent intuitionistic epistemic modalities
isat(M, S, D, iknow(Ag, A)) :-
    forall((later(M, S, T), worlds_at(M, T, Wt), member(E, Wt), ep_same(M, T, Ag, D, E)),
           isat(M, T, E, A)).
isat(M, S, D, iep_dia(Ag, A)) :-
    once((worlds_at(M, S, Ws), member(E, Ws), ep_same(M, S, Ag, D, E), isat(M, S, E, A))).

-- At the state S, the worlds where P holds are one ∼-class (and not none)
type one_class  ihl_model -> string -> string -> o.
one_class(M, S, P) :-
    worlds_at(M, S, Ws), filter(D\ val(M, S, P, D), Ws, [D | Ds]),
    all(E\ same(M, S, D, E), Ds).

-- forces(M, S, A): A holds at every world of the state S
type forces  ihl_model -> string -> ihf -> o.
forces(M, S, A) :- worlds_at(M, S, Ws), forall(member(D, Ws), isat(M, S, D, A)).

-- ihl_valid(M, A): A holds at every state and world of M
type ihl_valid  ihl_model -> ihf -> o.
ihl_valid(M, A) :- ihl_states(M, Ns), forall(member(S, Ns), forces(M, S, A)).

-- persistent(M, A): what holds at a state still holds at every later one
type persistent  ihl_model -> ihf -> o.
persistent(M, A) :-
    ihl_states(M, Ns),
    forall((member(S, Ns), later(M, S, T), worlds_at(M, S, Ws), member(D, Ws), isat(M, S, D, A)),
           isat(M, T, D, A)).

-- ---------------------------------------------------------------------------
-- Communicative Epistemic Refinement Model Builder
--
-- Builds an IHL model where states s_0 <= s_1 <= ... represent progressive
-- inter-agent communication steps. Each agent Ag observes a subset of
-- propositions Obs(Ag); worlds D, E are epistemically indistinguishable to Ag
-- iff they agree on all propositions currently observed by Ag. When Sender
-- communicates Prop to Receiver (`comm_step(NextState, Sender, Receiver, Prop)`),
-- Prop enters Receiver's observed set, contravariantly refining ≈_{Next, Receiver}.

type agree_on_props  list (pair string string) -> list string -> string -> string -> o.
agree_on_props(_, [], _, _).
agree_on_props(Val, [P | Ps], D, E) :-
    ( (memb(pr(P, D), Val), memb(pr(P, E), Val))
    ; (not(memb(pr(P, D), Val)), not(memb(pr(P, E), Val))) ),
    agree_on_props(Val, Ps, D, E).

type build_ieqs  list string -> list (pair string string) -> list (pair string (list string)) -> list ieq -> o.
build_ieqs(Worlds, Val, ObsMap, Eqs) :-
    solutions(Eq\ sigma Ag\ sigma Props\ sigma D\ sigma E\
        (member(pr(Ag, Props), ObsMap),
         member(D, Worlds), member(E, Worlds), not(D = E),
         agree_on_props(Val, Props, D, E),
         Eq = ieq(Ag, D, E)),
        Eqs).

type add_obs_prop  string -> string -> list (pair string (list string)) -> list (pair string (list string)) -> o.
add_obs_prop(Ag, Prop, [], [pr(Ag, [Prop])]).
add_obs_prop(Ag, Prop, [pr(A, Ps) | Rest], Out) :-
    (if (A = Ag) then
        (if memb(Prop, Ps) then
            Out = [pr(A, Ps) | Rest]
        else
            Out = [pr(A, [Prop | Ps]) | Rest])
    else
        (add_obs_prop(Ag, Prop, Rest, Rest1),
         Out = [pr(A, Ps) | Rest1])).

type build_comm_states
    string -> list string -> list iedge -> list (pair string string) ->
    list (pair string (list string)) -> list comm_step ->
    list (pair string string) -> list kstate -> o.

build_comm_states(_, _, _, _, _, [], [], []).
build_comm_states(PrevS, Worlds, Edges, Val, Obs0,
                  [comm_step(NextS, _Sender, Receiver, Prop) | Steps],
                  [pr(PrevS, NextS) | RestOrder],
                  [mkstate(NextS, Worlds, [], Edges, Eqs1, Val) | RestStates]) :-
    add_obs_prop(Receiver, Prop, Obs0, Obs1),
    build_ieqs(Worlds, Val, Obs1, Eqs1),
    build_comm_states(NextS, Worlds, Edges, Val, Obs1, Steps, RestOrder, RestStates).

type comm_ihl_model
    string -> list string -> list iedge -> list (pair string string) ->
    list (pair string (list string)) -> list comm_step ->
    list (pair string string) -> ihl_model -> o.

comm_ihl_model(InitS, Worlds, Edges, Val, InitObs, Steps, Noms,
               ihl(Order, [InitKState | LaterStates], Noms)) :-
    build_ieqs(Worlds, Val, InitObs, Eqs0),
    InitKState = mkstate(InitS, Worlds, [], Edges, Eqs0, Val),
    build_comm_states(InitS, Worlds, Edges, Val, InitObs, Steps, Order, LaterStates).

-- ---------------------------------------------------------------------------
-- The conditions on models (Braüner & de Paiva + multi-agent coupling laws)

-- ihl_problems(M, Ps): the conditions M does not satisfy (none: a model)
type ihl_problems  ihl_model -> list string -> o.
ihl_problems(M, Ps) :- solutions(P\ problem(M, P), Ps).

type problem  ihl_model -> string -> o.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    worlds_at(M, S, Ws), worlds_at(M, T, Wt), member(D, Ws), not(memb(D, Wt)),
    P = "W_" ^ S ^ " is not included in W_" ^ T ^ " (" ^ D ^ ")".
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    acc(M, S, D, E), not(acc(M, T, D, E)),
    P = "the access " ^ D ^ " -> " ^ E ^ " at " ^ S ^ " is lost at " ^ T.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    acc_act(M, S, Ag, Act, D, E), not(acc_act(M, T, Ag, Act, D, E)),
    P = "the labeled access " ^ D ^ " -(" ^ Ag ^ ":" ^ Act ^ ")-> " ^ E ^ " at " ^ S ^ " is lost at " ^ T.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    val(M, S, Q, D), not(val(M, T, Q, D)),
    P = Q ^ " at " ^ D ^ " holds at " ^ S ^ " but not at " ^ T.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    worlds_at(M, S, Ws), member(D, Ws), member(E, Ws), not(D = E),
    same(M, S, D, E), not(same(M, T, D, E)),
    P = D ^ " ~ " ^ E ^ " at " ^ S ^ " but not at " ^ T.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), later(M, S, T), not(S = T),
    ep_agents_at(M, T, Ags), member(Ag, Ags),
    worlds_at(M, S, Ws), member(D, Ws), member(E, Ws), not(D = E),
    ep_same(M, T, Ag, D, E), not(same(M, T, D, E)), not(ep_same(M, S, Ag, D, E)),
    P = Ag ^ " confuses " ^ D ^ " and " ^ E ^ " at later state " ^ T ^ " after distinguishing them at " ^ S.
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), acc(M, S, D, E),
    worlds_at(M, S, Ws), member(D1, Ws), member(E1, Ws),
    same(M, S, D, D1), same(M, S, E, E1), not(acc(M, S, D1, E1)),
    P = "at " ^ S ^ ": " ^ D ^ " -> " ^ E ^ " but not " ^ D1 ^ " -> " ^ E1 ^ " (~ is not a congruence)".
problem(M, P) :-
    ihl_states(M, Ns), member(S, Ns), val(M, S, Q, D),
    worlds_at(M, S, Ws), member(D1, Ws), same(M, S, D, D1), not(val(M, S, Q, D1)),
    P = "at " ^ S ^ ": " ^ Q ^ " holds at " ^ D ^ " but not at " ^ D1 ^ " (~ is not a congruence)".
problem(M, P) :-
    M = ihl(_, _, G), member(pr(A, D), G), ihl_states(M, Ns), member(S, Ns),
    worlds_at(M, S, Ws), not(memb(D, Ws)),
    P = "the nominal " ^ A ^ " names " ^ D ^ ", which is not a world of " ^ S.
