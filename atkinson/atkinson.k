-- atkinson: practical reasoning as presumptive argumentation, in K.
--
--   * Agents <W, A, D, V> (the agents module, built by agent blocks) and the
--     argument scheme AS1 with its objections: K. Atkinson, T. Bench-Capon &
--     P. McBurney, "Attacks on a presumptive argument scheme in multi-agent
--     systems: pre-conditions in terms of beliefs and desires"; K. Atkinson &
--     T. Bench-Capon, "Legal case-based reasoning as practical reasoning",
--     AI and Law 13 (2005) 93-131.
--   * Value-based argumentation frameworks (Bench-Capon 2003), evaluated for
--     an audience (an ordering of values).
--   * Action-based alternating transition systems with values, scheme AS2 and
--     critical questions CQ1-CQ17: K. Atkinson & T. Bench-Capon, "Practical
--     reasoning as presumptive argumentation using action based alternating
--     transition systems", Artificial Intelligence 171 (2007) 855-874.
--
-- The logic of the theory (AS1, the objections and their pre-conditions, AS2, the
-- critical questions) is written as relations; what computes a value (texts,
-- evaluations, choices) is written as functions.
module atkinson.
accumulate agents, lists.

kind bool ::= yes | no.

-- ---------------------------------------------------------------------------
-- Arguments over propositions of type P
--
--   position A D V Pre Post   AS1: in circumstances Pre perform A, resulting
--                             in Post, which realises D, which promotes V
--   objection T X B E W       an objection of type T to X; B, E, W: alternative
--                             action, desire, value ("" when not used)
--   reason I Q J A Q2 V Sign  AS2 in an AATS: in Q agent I should (Sign 1) or
--                             should not (-1) do A, as part of J, reaching Q2
--   cq T X A V Pro Text       a critical question on the AS2 argument X

kind argument P ::= position string string string (list (cond P)) (list (effect P))
                  | objection string (argument P) string string string
                  | reason string string string string string string int
                  | cq string (argument P) string string bool string.

kind stance ::= pro string | con string | neutral.

-- ---------------------------------------------------------------------------
-- AS1: J's presumptive arguments for the action A ("" for every action)

type as1  agent P -> string -> argument P -> o.
as1(J, Name, position(A, D, V, Pre, Post)) :-
    actions(J, As), world(J, W), desires(J, Ds), values(J, Vs),
    member(action(A, Pre, Post), As),
    (Name = "" ; A = Name),
    sat_a(W, Pre),
    member(desire(D, C, active), Ds),
    brings_about(W, action(A, Pre, Post), C),
    member(vlink(V, D, X), Vs),
    X > 0.0.

-- ---------------------------------------------------------------------------
-- The objections (Atkinson, Bench-Capon & McBurney, section 3).
-- objection_type(Type, Parameters, ValueKind, Stance):
--   Parameters  b alternative action, e alternative desire, w alternative value
--   ValueKind   "v" the target's value, "w" the alternative value, "" none (factual)
--   Stance      c against the action, a for the action, b for the alternative

type objection_type  string -> list string -> string -> string -> o.
objection_type("1a",  [], "", "c").
objection_type("1b",  [], "", "c").
objection_type("2a",  [], "", "c").
objection_type("2b",  [], "", "c").
objection_type("2c",  [], "", "c").
objection_type("2d",  [], "v", "c").
objection_type("2e",  [], "v", "c").
objection_type("2f",  ["w"], "w", "c").
objection_type("2g",  ["w"], "w", "c").
objection_type("3a",  [], "", "c").
objection_type("3b",  [], "", "c").
objection_type("3c",  ["e"], "v", "a").
objection_type("3d",  ["e"], "v", "c").
objection_type("3e",  ["e", "w"], "w", "a").
objection_type("3f",  ["e", "w"], "w", "c").
objection_type("4a",  [], "v", "c").
objection_type("4b",  [], "v", "c").
objection_type("4c",  ["w"], "w", "a").
objection_type("4d",  ["w"], "w", "c").
objection_type("5",   ["b"], "v", "b").
objection_type("6",   ["b"], "v", "b").
objection_type("7a",  ["b", "e"], "v", "b").
objection_type("7b",  ["e"], "v", "a").
objection_type("8",   ["e"], "v", "c").
objection_type("9",   ["e", "w"], "w", "c").
objection_type("10",  ["e", "w"], "w", "a").
objection_type("11a", ["b", "e", "w"], "w", "b").
objection_type("11b", ["e", "w"], "w", "c").
objection_type("11c", [], "", "c").
objection_type("12",  [], "", "c").
objection_type("13",  [], "", "c").
objection_type("14",  [], "", "c").
objection_type("15",  [], "", "c").
objection_type("16",  [], "", "c").

type param  string -> list string -> list string -> string -> o.
param(P, Params, Cands, X) :- if (memb(P, Params)) then member(X, Cands) else X = "".

-- objection_to(K, Debated, X, Y): Y is an objection K can make to the position X; the
-- alternative actions are drawn from Debated (the actions under debate)
type objection_to  agent P -> list string -> argument P -> argument P -> o.
objection_to(K, Debated, X, objection(T, X, B, E, W)) :-
    X = position(_, _, _, _, _),
    objection_type(T, Params, _, _),
    filter(N\ sigma Act\ has_action(K, N, Act), Debated, Bs),
    findall(N\ sigma C\ sigma Ds\ (desires(K, Ds), member(desire(N, C, active), Ds)), Es),
    findall(V\ sigma D\ sigma Y\ sigma Vs\ (values(K, Vs), member(vlink(V, D, Y), Vs)), Ws0),
    sort_unique(Ws0, Ws),
    param("b", Params, Bs, B),
    param("e", Params, Es, E),
    param("w", Params, Ws, W),
    holds(T, K, X, B, E, W).

-- The effects that change something, read as conditions
func as_conds  list (effect P) -> list (cond P).
as_conds(Es) = Cs :-
    filter(E\ sigma P\ sigma X\ (E = effect(P, X), not(X = 0.0)), Es, Es1),
    map(E\ C\ sigma P\ sigma X\ (E = effect(P, X), C = cond(P, X)), Es1, Cs).

-- The consequences J claims for A cannot be assumed in K's view of A
type consequences_fail  agent P -> string -> list (effect P) -> list (belief P) -> o.
consequences_fail(K, A, PostJ, WKa) :-
    has_action(K, A, AK), world(K, W), after(W, AK, WKa),
    not(sat_a(WKa, as_conds(PostJ))).

-- A does not realise D for K, but realises another desire E
type realises_instead  agent P -> string -> string -> string -> o.
realises_instead(K, A, D, E) :-
    has_action(K, A, AK), has_desire(K, D, desire(_, DC, _)), world(K, W),
    after(W, AK, WKa), not(possible_in(WKa, DC)),
    not(E = D), has_desire(K, E, desire(_, EC, _)),
    brings_about(W, AK, EC).

-- A has the side effect of realising another desire E
type side_effect  agent P -> string -> string -> string -> o.
side_effect(K, A, D, E) :-
    has_action(K, A, AK), not(E = D),
    has_desire(K, E, desire(_, EC, _)), world(K, W), brings_about(W, AK, EC).

-- The helpers below enumerate K's desires and value links with member:
-- has_desire and prom (memb) return only the first match for an unbound name.

-- Some goal of K can be assumed in the state W
type goal_possible  agent P -> list (belief P) -> o.
goal_possible(K, W) :- desires(K, Ds), member(desire(_, C, active), Ds), possible_in(W, C).

-- K has a goal which promotes a value other than V
type other_value_goal  agent P -> string -> o.
other_value_goal(K, V) :-
    desires(K, Ds), values(K, Vs),
    member(desire(E, _, active), Ds), member(vlink(W, E, P), Vs), P > 0.0, not(W = V).

-- ... and it can be assumed in the state Wa
type other_value_goal_possible  agent P -> string -> list (belief P) -> o.
other_value_goal_possible(K, V, Wa) :-
    desires(K, Ds), values(K, Vs),
    member(desire(E, C, active), Ds), member(vlink(W, E, P), Vs), P > 0.0, not(W = V),
    possible_in(Wa, C).

-- A does not realise D for K, but realises some other desire
type realises_some_other  agent P -> string -> string -> o.
realises_some_other(K, A, D) :-
    has_action(K, A, AK), has_desire(K, D, desire(_, DC, _)), world(K, W),
    after(W, AK, WKa), not(possible_in(WKa, DC)),
    desires(K, Ds), member(desire(E, EC, active), Ds), not(E = D),
    brings_about(W, AK, EC).

-- holds(Type, K, X, B, E, W): the pre-condition of an objection by K to X
type holds  string -> agent P -> argument P -> string -> string -> string -> o.
-- CQ1: are the believed circumstances true?
holds("1a", K, position(A, _, _, _, _), _, _, _) :-
    has_action(K, A, action(_, Pre, _)), world(K, W), sat_a(W, Pre), not(sat_s(W, Pre)).
holds("1b", K, position(A, _, _, _, _), _, _, _) :-
    has_action(K, A, action(_, Pre, _)), world(K, W), not(sat_a(W, Pre)).
-- CQ2: does the action have the stated consequences?
holds("2a", K, position(A, _, _, _, PostJ), _, _, _) :-
    has_action(K, A, AK), world(K, W), after(W, AK, WKa),
    C = as_conds(PostJ), sat_a(WKa, C), not(sat_s(WKa, C)).
holds("2b", K, position(A, _, _, _, PostJ), _, _, _) :-
    consequences_fail(K, A, PostJ, _).
holds("2c", K, position(A, _, _, _, PostJ), _, _, _) :-
    consequences_fail(K, A, PostJ, WKa),
    not(goal_possible(K, WKa)).
holds("2d", K, position(A, D, V, _, PostJ), _, _, _) :-
    consequences_fail(K, A, PostJ, WKa), has_desire(K, D, desire(_, C, _)), possible_in(WKa, C),
    prom(K, V, D, P), P = 0.0.
holds("2e", K, position(A, D, V, _, PostJ), _, _, _) :-
    consequences_fail(K, A, PostJ, WKa), has_desire(K, D, desire(_, C, _)), possible_in(WKa, C),
    prom(K, V, D, P), P < 0.0.
holds("2f", K, position(A, D, V, _, PostJ), _, _, W) :-
    consequences_fail(K, A, PostJ, WKa), has_desire(K, D, desire(_, C, _)), possible_in(WKa, C),
    not(W = V), prom(K, W, D, P), P > 0.0.
holds("2g", K, position(A, D, V, _, PostJ), _, _, W) :-
    consequences_fail(K, A, PostJ, WKa), has_desire(K, D, desire(_, C, _)), possible_in(WKa, C),
    not(W = V), prom(K, W, D, P), P < 0.0.
-- CQ3: will the action bring about the desired goal?
holds("3a", K, position(A, D, _, _, _), _, _, _) :-
    has_action(K, A, AK), has_desire(K, D, desire(_, C, _)), world(K, W),
    after(W, AK, WKa), not(possible_in(WKa, C)).
holds("3b", K, position(A, D, _, _, _), _, _, _) :-
    once(realises_some_other(K, A, D)).
holds("3c", K, position(A, D, V, _, _), _, E, _) :-
    realises_instead(K, A, D, E), prom(K, V, E, P), P > 0.0.
holds("3d", K, position(A, D, V, _, _), _, E, _) :-
    realises_instead(K, A, D, E), prom(K, V, E, P), P < 0.0.
holds("3e", K, position(A, D, V, _, _), _, E, W) :-
    realises_instead(K, A, D, E), not(W = V), prom(K, W, E, P), P > 0.0.
holds("3f", K, position(A, D, V, _, _), _, E, W) :-
    realises_instead(K, A, D, E), not(W = V), prom(K, W, E, P), P < 0.0.
-- CQ4: does the goal realise the value stated?
holds("4a", K, position(_, D, V, _, _), _, _, _) :- prom(K, V, D, P), P = 0.0.
holds("4b", K, position(_, D, V, _, _), _, _, _) :- prom(K, V, D, P), P < 0.0.
holds("4c", K, position(_, D, V, _, _), _, _, W) :-
    prom(K, V, D, P), P =< 0.0, not(W = V), prom(K, W, D, Q), Q > 0.0.
holds("4d", K, position(_, D, V, _, _), _, _, W) :-
    prom(K, V, D, P), P =< 0.0, not(W = V), prom(K, W, D, Q), Q < 0.0.
-- CQ5: are there alternative ways of realising the same consequences?
holds("5", K, position(A, _, _, _, PostJ), B, _, _) :-
    not(B = A), has_action(K, B, BK), BK = action(_, BPre, _), world(K, W), sat_a(W, BPre),
    not(PostJ = []), realises(W, BK, as_conds(PostJ)).
-- CQ6: are there alternative ways of realising the same goal?
holds("6", K, position(A, D, _, _, _), B, _, _) :-
    not(B = A), has_action(K, B, BK), has_desire(K, D, desire(_, C, _)),
    BK = action(_, BPre, _), world(K, W), sat_a(W, BPre), brings_about(W, BK, C).
-- CQ7: are there alternative ways of promoting the same value?
holds("7a", K, position(A, D, V, _, _), B, E, _) :-
    not(B = A), not(E = D), has_action(K, B, BK), has_desire(K, E, desire(_, C, _)),
    BK = action(_, BPre, _), world(K, W), sat_a(W, BPre), brings_about(W, BK, C),
    prom(K, V, E, P), P > 0.0.
holds("7b", K, position(A, D, V, _, _), _, E, _) :-
    side_effect(K, A, D, E), prom(K, V, E, P), P > 0.0.
-- CQ8: does the action have a side effect which demotes the value?
holds("8", K, position(A, D, V, _, _), _, E, _) :-
    side_effect(K, A, D, E), prom(K, V, E, P), P < 0.0.
-- CQ9: does the action have a side effect which demotes some other value?
holds("9", K, position(A, D, V, _, _), _, E, W) :-
    side_effect(K, A, D, E), not(W = V), prom(K, W, E, P), P < 0.0.
-- CQ10: does the action promote some other value?
holds("10", K, position(A, D, V, _, _), _, E, W) :-
    side_effect(K, A, D, E), not(W = V), prom(K, W, E, P), P > 0.0.
-- CQ11: does the action preclude some other action which would promote some
-- other value?
holds("11a", K, position(A, D, V, _, _), B, E, W) :-
    not(B = A), not(E = D), not(W = V),
    has_action(K, A, AK), has_action(K, B, BK), has_desire(K, E, desire(_, C, _)),
    AK = action(_, APre, _), BK = action(_, BPre, _), world(K, Wd),
    sat_a(Wd, APre),
    brings_about(Wd, BK, C),
    prom(K, W, E, P), P > 0.0,
    after(Wd, BK, Wb), not(sat_a(Wb, APre)),
    after(Wd, AK, Wa), not(sat_a(Wa, BPre)).
-- 11b: some other goal promotes some other value, but it is not derivable after A
holds("11b", K, position(A, _, V, _, _), _, E, W) :-
    not(W = V), has_desire(K, E, desire(_, C, _)), prom(K, W, E, P), P > 0.0,
    has_action(K, A, AK), world(K, Wd), after(Wd, AK, Wa), not(possible_in(Wa, C)).
-- 11c: "if there is some other goal which promotes some other value, then it is not
-- derivable after A", read with the antecedent true: there is such a goal, and none
-- of them is derivable. Without that, the conditional holds vacuously and the
-- objection would be made to every position.
holds("11c", K, position(A, _, V, _, _), _, _, _) :-
    once(other_value_goal(K, V)),
    has_action(K, A, AK), world(K, Wd), after(Wd, AK, Wa),
    not(other_value_goal_possible(K, V, Wa)).
-- CQ12-CQ14: are the circumstances, the action, the consequences possible?
holds("12", K, position(A, _, _, _, _), _, _, _) :- not(has_action(K, A, _)).
holds("13", K, position(_, _, _, PreJ, _), _, _, _) :-
    once((member(cond(P, _), PreJ), not(has_belief(K, P)))).
holds("14", K, position(A, _, _, _, PostJ), _, _, _) :-
    world(K, W),
    (if (has_action(K, A, AK)) then after(W, AK, WKa) else WKa = W),
    once((member(effect(P, X), PostJ), not(X = 0.0), not(memb(belief(P, _), WKa)))).
-- CQ15, CQ16: is the goal possible? is the value legitimate?
holds("15", K, position(_, D, _, _, _), _, _, _) :- not(has_desire(K, D, _)).
holds("16", K, position(_, D, V, _, _), _, _, _) :- not(prom(K, V, D, _)).

-- The value an argument argues from ("" for a factual argument)
func value_of  argument P -> string.
value_of(position(_, _, V, _, _)) = V.
value_of(objection(T, X, _, _, W)) = R :-
    if (objection_type(T, _, Kind, _)) then
        (Kind = "v" -> R = value_of(X) ; Kind = "w" -> R = W ; R = "")
    else R = "".
value_of(reason(_, _, _, _, _, V, _)) = V.
value_of(cq(_, _, _, V, _, _)) = V.

-- The action an argument is for or against
func stance  argument P -> stance.
stance(position(A, _, _, _, _)) = pro(A).
stance(objection(T, X, B, _, _)) = S :-
    if (objection_type(T, _, _, St)) then
        (St = "c" -> X = position(A, _, _, _, _), S = con(A)
        ; St = "a" -> X = position(A, _, _, _, _), S = pro(A)
        ; S = pro(B))
    else S = neutral.
stance(reason(_, _, _, A, _, _, Sign)) = (if (Sign > 0) then pro(A) else con(A)).
stance(cq(_, _, A, _, Pro, _)) = (if (Pro = yes) then pro(A) else con(A)).

-- ---------------------------------------------------------------------------
-- Reading arguments in natural language

func cond_text  cond P -> string.
cond_text(cond(P, T)) = (if (T < 0.0) then "not " ^ term_to_string(P) else term_to_string(P)).

func conds_text  list (cond P) -> string.
conds_text(Cs) = "{" ^ join(", ", Ss) ^ "}" :- map(C\ S\ S = cond_text(C), Cs, Ss).

func effects_text  list (effect P) -> string.
effects_text(Es) = conds_text(as_conds(Es)).

func describe  argument P -> string.
describe(position(A, D, V, Pre, Post)) =
    "in circumstances " ^ conds_text(Pre) ^ " perform " ^ A ^ ", resulting in " ^
    effects_text(Post) ^ ", which realises " ^ D ^ ", which promotes " ^ V.
describe(objection(T, X, B, E, W)) = objection_text(T, X, B, E, W).
describe(reason(I, Q, J, A, Qy, V, Sign)) =
    (if (Sign > 0) then
        "in " ^ Q ^ ", " ^ I ^ " should " ^ A ^ " (" ^ J ^ "), reaching " ^ Qy ^
        ", which promotes " ^ V
    else
        "in " ^ Q ^ ", " ^ I ^ " should not " ^ A ^ " (" ^ J ^ "): it may reach " ^ Qy ^
        ", which demotes " ^ V).
describe(cq(T, _, _, _, _, Text)) = T ^ ": " ^ Text.

func objection_text  string -> argument P -> string -> string -> string -> string.
objection_text(T, position(A, D, V, Pre, Post), B, E, W) = S :-
    R = conds_text(Pre), C = effects_text(Post),
    ( T = "1a" -> S = "the circumstances " ^ R ^ " may not be true"
    ; T = "1b" -> S = "the circumstances " ^ R ^ " are not true"
    ; T = "2a" -> S = A ^ " may not have the consequences " ^ C
    ; T = "2b" -> S = A ^ " will not have the consequences " ^ C
    ; T = "2c" -> S = A ^ " will not have the consequences " ^ C ^ ", and realises no goal"
    ; T = "2d" -> S = A ^ " will not have the consequences " ^ C ^ "; " ^ D ^ " would not promote " ^ V
    ; T = "2e" -> S = A ^ " will not have the consequences " ^ C ^ "; " ^ D ^ " would demote " ^ V
    ; T = "2f" -> S = A ^ " will not have the consequences " ^ C ^ "; " ^ D ^ " promotes " ^ W ^ " instead"
    ; T = "2g" -> S = A ^ " will not have the consequences " ^ C ^ "; " ^ D ^ " demotes " ^ W
    ; T = "3a" -> S = "the result of " ^ A ^ " will not realise " ^ D
    ; T = "3b" -> S = "the result of " ^ A ^ " will not realise " ^ D ^ " but realises another goal"
    ; T = "3c" -> S = A ^ " will not realise " ^ D ^ " but " ^ E ^ ", which promotes " ^ V
    ; T = "3d" -> S = A ^ " will not realise " ^ D ^ " but " ^ E ^ ", which demotes " ^ V
    ; T = "3e" -> S = A ^ " will not realise " ^ D ^ " but " ^ E ^ ", which promotes " ^ W
    ; T = "3f" -> S = A ^ " will not realise " ^ D ^ " but " ^ E ^ ", which demotes " ^ W
    ; T = "4a" -> S = D ^ " may not promote " ^ V
    ; T = "4b" -> S = D ^ " will not promote " ^ V ^ ": it demotes it"
    ; T = "4c" -> S = D ^ " promotes " ^ W ^ " rather than " ^ V
    ; T = "4d" -> S = D ^ " does not promote " ^ V ^ " and demotes " ^ W
    ; T = "5" -> S = "alternative action " ^ B ^ " has the same consequences " ^ C
    ; T = "6" -> S = "alternative action " ^ B ^ " realises the same goal " ^ D
    ; T = "7a" -> S = "alternative action " ^ B ^ " realises " ^ E ^ ", which also promotes " ^ V
    ; T = "7b" -> S = A ^ " has side effect " ^ E ^ ", which promotes " ^ V
    ; T = "8" -> S = A ^ " has side effect " ^ E ^ ", which demotes " ^ V
    ; T = "9" -> S = A ^ " has side effect " ^ E ^ ", which demotes " ^ W
    ; T = "10" -> S = A ^ " has side effect " ^ E ^ ", which promotes " ^ W
    ; T = "11a" -> S = A ^ " precludes " ^ B ^ ", which would realise " ^ E ^ " promoting " ^ W
    ; T = "11b" -> S = A ^ " does not realise " ^ E ^ ", which promotes " ^ W
    ; T = "11c" -> S = A ^ " realises none of the goals that promote a value other than " ^ V
    ; T = "12" -> S = A ^ " is not a possible action"
    ; T = "13" -> S = "the circumstances " ^ R ^ " are not a possible state of affairs"
    ; T = "14" -> S = "the consequences " ^ C ^ " are not a possible state of affairs"
    ; T = "15" -> S = D ^ " is not a legitimate desire"
    ; T = "16" -> S = V ^ " is not a legitimate value (for " ^ D ^ ")"
    ; S = "objection " ^ T
    ).
objection_text(_, X, _, _, _) = "" :- not(X = position(_, _, _, _, _)).

-- ---------------------------------------------------------------------------
-- Value-based argumentation frameworks: each argument with who posted it

kind entry P ::= entry (argument P) (list string).
typeabbrev (framework P) (list (entry P)).

-- evaluation(Included, Accepted, Defeats, Extensions):
--   Included  the arguments the audience entertains
--   Accepted  those in every preferred extension
kind evaluation P ::= evaluation (list (argument P)) (list (argument P))
                                 (list (pair (argument P) (argument P))) int.

-- Positions are identified by their action, desire and value
type same_arg  argument P -> argument P -> o.
same_arg(X, Y) :-
    ( X = position(A, D, V, _, _) -> Y = position(A, D, V, _, _)
    ; X = objection(T, Tx, B, E, W) -> Y = objection(T, Ty, B, E, W), same_arg(Tx, Ty)
    ; X = Y ).

-- post(X, By, F): F with X posted by By
func post  argument P -> string -> framework P -> framework P.
post(X, By, []) = [entry(X, [By])].
post(X, By, [entry(Y, Bs) | Es]) = F :-
    if (same_arg(X, Y)) then (sort_unique([By | Bs], Bs1), F = [entry(Y, Bs1) | Es])
    else F = [entry(Y, Bs) | post(X, By, Es)].

-- prefers(Order, V1, V2): the audience strictly prefers V1 to V2
type prefers    list (list string) -> string -> string -> o.
type prefers_n  list (list string) -> string -> string -> int -> o.
prefers(Order, A, B) :- length(Order, L), prefers_n(Order, A, B, L * 8).
prefers_n(Order, A, B, N) :-
    N > 0,
    member(Chain, Order),
    append(_, [A | Below], Chain),
    (memb(B, Below) -> true ; member(C, Below), prefers_n(Order, C, B, N - 1)).

-- The number of values ranked below V
func rank  list (list string) -> string -> int.
rank(Order, V) = R :-
    if (V = "") then R = -1
    else (condense(Order, All0), sort_unique(All0, All),
          filter(W\ prefers(Order, V, W), All, Below), length(Below, R)).

type is_aats_arg  argument P -> o.
is_aats_arg(reason(_, _, _, _, _, _, _)).
is_aats_arg(cq(_, _, _, _, _, _)).

-- Two actions cannot both be done: some agent believes their consequences
-- contradict each other
type incompatible  list (agent P) -> string -> string -> o.
incompatible(Agents, A, B) :-
    member(K, Agents),
    has_action(K, A, action(_, _, PA)), has_action(K, B, action(_, _, PB)),
    member(effect(P, X), PA), member(effect(P, Y), PB),
    X * Y < 0.0.

type conflicts  list (agent P) -> argument P -> argument P -> o.
conflicts(Agents, X, Y) :-
    if (is_aats_arg(X)) then (
        is_aats_arg(Y),
        X = reason(I, Q, _, _, _, _, _),
        (Y = reason(I, Q, _, _, _, _, _) ; Y = cq(_, reason(I, Q, _, _, _, _, _), _, _, _, _)),
        SX = stance(X), SY = stance(Y),
        ( SX = pro(A), SY = pro(B), not(A = B)
        ; Y = reason(_, _, _, _, _, _, _), SX = pro(A), SY = con(A)
        ; Y = reason(_, _, _, _, _, _, _), SX = con(A), SY = pro(A) ))
    else (
        not(is_aats_arg(Y)),
        stance(X) = pro(A), stance(Y) = pro(B), not(A = B),
        incompatible(Agents, A, B)).

-- Objections that support the target's action (7b, 10, 3c, 3e, 4c) only
-- question its justification (Atkinson & Bench-Capon 2007, section 5): they
-- do not object to the target. Alternatives (5, 6, 7a, 11a) are arguments for
-- another action and conflict with it when the two cannot both be done.
type objects_to_target  argument P -> o.
objects_to_target(Y) :-
    (Y = objection(_, _, _, _, _) ; Y = cq(_, _, _, _, _, _)),
    not(stance(Y) = pro(_)).

-- Objections to performing the action itself rather than to one of its
-- justifications: they object to every argument for the action
type objects_to_action  argument P -> o.
objects_to_action(objection(T, _, _, _, _)) :- memb(T, ["1a", "1b", "12", "13", "3d", "3f", "8", "9"]).

type edge  list (agent P) -> argument P -> argument P -> o.
edge(Agents, Y, X) :-
    ( objects_to_target(Y), (Y = objection(_, T, _, _, _) ; Y = cq(_, T, _, _, _, _)), same_arg(T, X)
    ; conflicts(Agents, Y, X)
    ; objects_to_action(Y), stance(Y) = con(A), stance(X) = pro(A), not(is_aats_arg(X)) ).

-- An audience entertains an objection only if it could make it itself
type entertains  agent P -> argument P -> o.
entertains(Aud, X) :-
    if (X = objection(T, Target, B, E, W)) then
        (if ((actions(Aud, []), desires(Aud, []))) then true else holds(T, Aud, Target, B, E, W))
    else true.

type defeats  list (list string) -> argument P -> argument P -> o.
defeats(Order, Y, X) :-
    VY = value_of(Y), VX = value_of(X),
    not((not(VY = ""), not(VX = ""), prefers(Order, VX, VY))).

-- F evaluated by the agent Audience
func evaluate  list (agent P) -> framework P -> agent P -> evaluation P.
evaluate(Agents, F, Aud) = evaluation(Included, Accepted, Defeats, NExt) :-
    map(En\ X\ sigma By\ En = entry(X, By), F, All),
    filter(entertains(Aud), All, Included),
    audience(Aud, Order),
    solutions(D\ sigma Y\ sigma X\
        (member(Y, Included), member(X, Included), edge(Agents, Y, X), defeats(Order, Y, X), D = pr(Y, X)),
        Defeats),
    grounded(Included, Defeats, [], [], In, Out),
    filter(U\ (not(member(U, In)), not(member(U, Out))), Included, Undecided),
    ( Undecided = [] ->
        Accepted = In, NExt = 1
    ;
        solutions(S\ sigma Sub\ (sublist(Undecided, Sub), append(In, Sub, S), admissible(S, Defeats)),
            Admissible),
        filter(S\ not(sigma T\ (member(T, Admissible), length(T, LT), length(S, LS), LT > LS,
                                 all(Z\ member(Z, T), S))),
            Admissible, Preferred),
        length(Preferred, NExt),
        filter(Z\ all(Pr\ member(Z, Pr), Preferred), Included, Accepted)
    ).

-- The grounded labelling: in when every defeater is out, out when some
-- defeater is in
type grounded  list (argument P) -> list (pair (argument P) (argument P))
                 -> list (argument P) -> list (argument P)
                 -> list (argument P) -> list (argument P) -> o.
grounded(Args, Defeats, In0, Out0, In, Out) :-
    filter(X\ (not(member(X, In0)), not(member(X, Out0)),
               forall(sigma Y\ member(pr(Y, X), Defeats), sigma Y\ (member(pr(Y, X), Defeats), member(Y, Out0)))),
        Args, NewIn),
    filter(X\ (not(member(X, In0)), not(member(X, Out0)),
               once(sigma Y\ (member(pr(Y, X), Defeats), member(Y, In0)))),
        Args, NewOut),
    ( NewIn = [], NewOut = [] ->
        In = In0, Out = Out0
    ;
        append(In0, NewIn, In1), append(Out0, NewOut, Out1),
        grounded(Args, Defeats, In1, Out1, In, Out)
    ).

type admissible  list (argument P) -> list (pair (argument P) (argument P)) -> o.
admissible(S, Defeats) :-
    forall((member(X, S), member(pr(Y, X), Defeats)),
           (not(member(Y, S)), once((member(Z, S), member(pr(Z, Y), Defeats))))).

-- ---------------------------------------------------------------------------
-- Choosing an action

-- The action Audience chooses ("none" if no action is justified)
func choose  list (agent P) -> framework P -> agent P -> string.
choose(Agents, F, Aud) = choose_from(evaluate(Agents, F, Aud), Order, no, Opts) :-
    audience(Aud, Order),
    findall(A\ sigma X\ sigma By\ (member(entry(X, By), F), stance(X) = pro(A), not(is_aats_arg(X))), Opts0),
    remove_dups(Opts0, Opts).

-- The rank of the best accepted argument for A, and how many there are
func score  evaluation P -> list (list string) -> string -> pair int int.
score(evaluation(_, Acc, _, _), Order, A) = pr(Best, N) :-
    filter(X\ stance(X) = pro(A), Acc, Supports),
    length(Supports, N),
    foldl(X\ M0\ M\ M = max(M0, rank(Order, value_of(X))), Supports, -2, Best).

-- The same for the accepted AS2 arguments against A
func cons  evaluation P -> list (list string) -> string -> pair int int.
cons(evaluation(_, Acc, _, _), Order, A) = pr(Worst, N) :-
    filter(X\ (X = reason(_, _, _, _, _, _, _), stance(X) = con(A)), Acc, Against),
    length(Against, N),
    foldl(X\ M0\ M\ M = max(M0, rank(Order, value_of(X))), Against, -2, Worst).

func choose_from  evaluation P -> list (list string) -> bool -> list string -> string.
choose_from(E, Order, AATS, Options) = Choice :-
    filter(A\ (score(E, Order, A) = pr(_, N), N > 0, cons(E, Order, A) = pr(_, 0)), Options, Supported),
    ( Supported = [_ | _] -> Choice = best(Supported, E, Order)
    ; AATS = no -> Choice = "none"
    ; filter(A\ cons(E, Order, A) = pr(_, 0), Options, [A0 | _]) -> Choice = A0
    ; Options = [_ | _] -> Choice = least_bad(Options, E, Order)
    ; Choice = "none" ).

type better  pair int int -> pair int int -> o.
better(pr(R1, N1), pr(R2, N2)) :- R1 > R2 ; R1 = R2, N1 > N2.

-- The option with the highest-ranked support (then the most support)
func best  list string -> evaluation P -> list (list string) -> string.
best([O | Os], E, Order) = Choice :-
    foldl(A\ B\ C\ (if (better(score(E, Order, A), score(E, Order, B))) then C = A else C = B),
          [O | Os], O, Choice).

-- The option whose worst objection is ranked lowest
func least_bad  list string -> evaluation P -> list (list string) -> string.
least_bad([O | Os], E, Order) = Choice :-
    foldl(A\ B\ C\ (if (better(cons(E, Order, B), cons(E, Order, A))) then C = A else C = B),
          [O | Os], O, Choice).

-- ---------------------------------------------------------------------------
-- Explanation

-- The position of X in F, from 1
func index_of  framework P -> argument P -> int.
index_of(F, X) = index_from(F, X, 1).

func index_from  framework P -> argument P -> int -> int.
index_from([], _, _) = 0.
index_from([entry(Y, _) | Es], X, N) =
    (if (same_arg(X, Y)) then N else index_from(Es, X, N + 1)).

func heading  framework P -> entry P -> string.
heading(F, entry(X, By)) = H :-
    Who = join(",", By),
    ( X = position(_, _, _, _, _) -> H = "AS1 by " ^ Who
    ; X = objection(T, Target, _, _, _) ->
        H = "objection " ^ T ^ " on A" ^ int_to_string(index_of(F, Target)) ^ " by " ^ Who
    ; X = reason(I, _, _, _, _, _, Sign) -> (Sign > 0 -> H = "AS2+ " ^ I ; H = "AS2- " ^ I)
    ; X = cq(Q, Target2, _, _, _, _) -> H = Q ^ " on A" ^ int_to_string(index_of(F, Target2))
    ; H = "" ).

-- explain(Agents, Title, F, Audience): print F as evaluated by Audience
type explain  list (agent P) -> string -> framework P -> agent P -> o.
explain(Agents, Title, F, Aud) :- explain_with(Agents, Title, F, Aud, choose(Agents, F, Aud)).

type explain_with  list (agent P) -> string -> framework P -> agent P -> string -> o.
explain_with(Agents, Title, F, Aud, C) :-
    E = evaluate(Agents, F, Aud),
    audience(Aud, Order), agent_name(Aud, Name),
    ( Order = [] -> OT = "no preferences"
    ; map(Ch\ S\ S = join(" > ", Ch), Order, Chains), OT = join("; ", Chains) ),
    printf("%s for audience %s (%s):\n", [s(Title), s(Name), s(OT)]),
    forall(member(En, F), explain_entry(F, E, En)),
    E = evaluation(_, _, _, NExt),
    (NExt > 1 -> printf("  (%d preferred extensions; IN = sceptically accepted)\n", [i(NExt)]) ; true),
    (C = "none" -> print("  => no action is justified\n") ; printf("  => choose %s\n", [s(C)])).

type explain_entry  framework P -> evaluation P -> entry P -> o.
explain_entry(F, evaluation(Inc, Acc, Defs, _), entry(X, By)) :-
    ( not(member(X, Inc)) -> St = " -- "
    ; member(X, Acc) -> St = " IN "
    ; St = "OUT " ),
    V = value_of(X), DT = defeaters_text(F, X, Defs),
    (V = "" -> VS = "-" ; VS = V),
    (DT = "" -> DS = "" ; DS = "  <- " ^ DT),
    printf("  %s A%-3d %s [%s] %s%s\n",
           [s(St), i(index_of(F, X)), s(pad_right(heading(F, entry(X, By)), 28)), s(VS),
            s(describe(X)), s(DS)]).

func defeaters_text  framework P -> argument P -> list (pair (argument P) (argument P)) -> string.
defeaters_text(F, X, Ds) = join(",", Ss) :-
    findall(Y\ member(pr(Y, X), Ds), Ys),
    map(Y\ S\ S = "A" ^ int_to_string(index_of(F, Y)), Ys, Ss).

-- ---------------------------------------------------------------------------
-- Action-based alternating transition systems with values

kind delta ::= raise string | lower string.     -- the transition promotes / demotes a value
kind transition ::= trans string string string (list delta).   -- trans(From, Joint, To, Deltas)
kind forbid ::= forbid string string (list string).            -- forbid(Agent, Action, States)
typeabbrev (table A) (list (pair string (list A))).
-- aats(Agents, Actions, Values, Audiences, Joints, States, Initial, Transitions, Laws)
--   Actions   Ac_i, the actions of each agent
--   Values    Av_i, the values of each agent
--   Joints    J_Ag, the joint actions
--   States    pi(q), the propositions true in each state
kind aats ::= aats (list string) (table string) (table string) (table string) (table string)
                   (table string) string (list transition) (list forbid).

type joint  aats -> string -> list string -> o.
joint(aats(_, _, _, _, Js, _, _, _, _), J, Acts) :- member(pr(J, Acts), Js).

type agent_of  aats -> string -> string -> o.
agent_of(aats(_, Acs, _, _, _, _, _, _, _), A, I) :- member(pr(I, As), Acs), member(A, As).

type allowed  aats -> string -> list string -> o.
allowed(M, Q, Acts) :-
    M = aats(_, _, _, _, _, _, _, _, Fs),
    not((member(forbid(I, A, Qs), Fs), member(A, Acts), member(Q, Qs), agent_of(M, A, I))).

-- tau(M, Q, J, Q2): the joint action J takes the system from Q to Q2
type tau  aats -> string -> string -> string -> o.
tau(M, Q, J, Q2) :-
    joint(M, J, Acts), allowed(M, Q, Acts),
    M = aats(_, _, _, _, _, _, _, Ts, _),
    memb(trans(Q, J, Q2, _), Ts).

-- Whether the transition from Q to Q2 promotes (1), demotes (-1) or leaves (0) V
func delta  aats -> string -> string -> string -> int.
delta(aats(_, _, _, _, _, _, _, Ts, _), Q, Q2, V) = S :-
    ( member(trans(Q, _, Q2, Ds), Ts), memb(raise(V), Ds) -> S = 1
    ; member(trans(Q, _, Q2, Ds2), Ts), memb(lower(V), Ds2) -> S = -1
    ; S = 0 ).

type part  aats -> string -> list string -> string -> o.
part(M, I, Acts, A) :- member(A, Acts), agent_of(M, A, I).

func agent_values  aats -> string -> list string.
agent_values(aats(_, _, AVs, _, _, _, _, _, _), I) = (if (memb(pr(I, Vs), AVs)) then Vs else []).

-- AS2: agent I in state Q should (not) do A, whose result promotes (demotes) V
type as2  aats -> string -> string -> argument P -> o.
as2(M, I, Q, reason(I, Q, J, A, Qy, V, S)) :-
    joint(M, J, Acts),
    tau(M, Q, J, Qy),
    part(M, I, Acts, A),
    member(V, agent_values(M, I)),
    S = delta(M, Q, Qy, V),
    not(S = 0).

-- CQ5-CQ7, CQ9-CQ11, CQ17 within M (the choice-of-action stage)
type critical_question  aats -> argument P -> argument P -> o.
critical_question(M, X, cq(T, X, Act, Val, Pro, Text)) :-
    X = reason(I, Q, Jn, A, Qy, V, 1),
    Vs = agent_values(M, I),
    ( joint(M, Jm, Acts), not(Jm = Jn), tau(M, Q, Jm, Qz), part(M, I, Acts, Am),
      ( not(Am = A),
        ( Qz = Qy, T = "CQ5", Act = Am, Val = V, Pro = yes,
          Text = Am ^ " (" ^ Jm ^ ") also reaches " ^ Qy
        ; not(Qz = Qy), delta(M, Q, Qz, V) = 1, T = "CQ7", Act = Am, Val = V, Pro = yes,
          Text = Am ^ " (" ^ Jm ^ ") also promotes " ^ V
        ; member(W, Vs), not(W = V), delta(M, Q, Qz, W) = 1,
          T = "CQ11", Act = Am, Val = W, Pro = yes,
          Text = A ^ " precludes " ^ Am ^ " (" ^ Jm ^ "), which would promote " ^ W )
      ; Am = A, not(Qz = Qy),
        member(W, Vs), delta(M, Q, Qz, W) = -1,
        T = "CQ17", Act = A, Val = W, Pro = no,
        Text = "the other agents may not play their part: " ^ Jm ^ " reaches " ^ Qz ^
               ", which demotes " ^ W )
    ; member(W, Vs), not(W = V),
      S = delta(M, Q, Qy, W), not(S = 0),
      Act = A, Val = W,
      ( S < 0 -> T = "CQ9", Pro = no, Text = A ^ " has a side effect demoting " ^ W
      ; T = "CQ10", Pro = yes, Text = A ^ " also promotes " ^ W ) ).

-- CQ1-CQ4, CQ12-CQ16: the problem formulation, judged against M2
type formulation_question  aats -> aats -> argument P -> argument P -> o.
formulation_question(_, M2, X, cq(T, X, A, "", no, Text ^ " (in the other formulation)")) :-
    X = reason(I, Q, Jn, A, Qy, V, 1),
    M2 = aats(_, _, AVs, _, Js, Sts, _, _, _),
    ( not(memb(pr(Q, _), Sts)) -> T = "CQ12", Text = Q ^ " is not a possible state"
    ; not(memb(pr(Jn, _), Js)) -> T = "CQ13", Text = Jn ^ " is not a possible joint action"
    ; not(tau(M2, Q, Jn, _)) -> T = "CQ14", Text = "the result of " ^ Jn ^ " in " ^ Q ^ " is not a possible state"
    ; ( not((joint(M2, J, Acts), part(M2, I, Acts, A), tau(M2, Q, J, _))),
        T = "CQ1", Text = I ^ " cannot " ^ A ^ " in " ^ Q
      ; tau(M2, Q, Jn, Q2), not(Q2 = Qy),
        T = "CQ2", Text = Jn ^ " leads to " ^ Q2 ^ ", not " ^ Qy
      ; not((member(pr(_, Vs), AVs), member(V, Vs))),
        T = "CQ16", Text = V ^ " is not a value"
      ; delta(M2, Q, Qy, V) =< 0,
        T = "CQ4", Text = "the transition " ^ Q ^ " -> " ^ Qy ^ " does not promote " ^ V ) ).

-- The framework of agent I's AS2 arguments in state Q
func deliberate  aats -> string -> string -> framework P.
deliberate(M, I, Q) = F :-
    solutions(X\ as2(M, I, Q, X), Args),
    foldl(X\ F0\ F1\ F1 = post(X, I, F0), Args, [], F).

-- The agent I as an audience: its preference over its values
func aats_audience  aats -> string -> agent P.
aats_audience(aats(_, _, _, Ps, _, _, _, _, _), I) =
    agent(I, [], [], [], [], (if (memb(pr(I, Chain), Ps)) then [Chain] else []), []).

-- The actions available to I in Q, in the order of Ac_i
func available  aats -> string -> string -> list string.
available(M, I, Q) = As :-
    solutions(A\ sigma J\ sigma Acts\ sigma Q2\ (joint(M, J, Acts), tau(M, Q, J, Q2), part(M, I, Acts, A)), As0),
    M = aats(_, Acs, _, _, _, _, _, _, _),
    if (memb(pr(I, All), Acs)) then filter(A\ memb(A, As0), All, As) else As = As0.

func choose_aats  aats -> string -> string -> framework P -> string.
choose_aats(M, I, Q, F) = choose_from(evaluate([], F, Aud), Order, yes, available(M, I, Q)) :-
    Aud = aats_audience(M, I), audience(Aud, Order).

type next_state  aats -> string -> list string -> string -> o.
next_state(M, Q, Acts, Q2) :- joint(M, J, Acts), tau(M, Q, J, Q2).

-- M under the social laws Fs
func with_law  list forbid -> aats -> aats.
with_law(Fs, aats(Ag, Ac, Av, Pr, Js, Sts, Q0, Ts, Fs0)) = aats(Ag, Ac, Av, Pr, Js, Sts, Q0, Ts, Fs1) :-
    append(Fs0, Fs, Fs1).

-- explain_aats(M, I, Q): agent I's AS2 arguments in state Q, evaluated
type explain_aats  aats -> string -> string -> o.
explain_aats(M, I, Q) :-
    F = deliberate(M, I, Q),
    explain_with([], "arguments of " ^ I ^ " in " ^ Q, F, aats_audience(M, I), choose_aats(M, I, Q, F)).
