-- Pierson v. Post (Supreme Court of New York, 1805), as posed in
--   K. Atkinson and T. Bench-Capon, "Legal case-based reasoning as practical
--   reasoning", Artificial Intelligence and Law 13 (2005) 93-131,
-- solved with the multi-agent model of the chapter
--   "Towards a Formal Language in Law" (LanguageInLaw.pdf, pp. 80-84).
--
-- Part 1  The agents.  The four agents of the paper (section 3): Livingston
--         (L), Tompkins (T), Tony Banks (B) and Anthony Trollope (A), as agent
--         blocks, with the desires and values of Tables I and II and the
--         beliefs of Table III.  Each one runs as a pi-calculus process.
-- Part 2  The hearing (section 4).  At each of the three levels, every agent
--         puts forward those arguments of Figures 1-3 that its own beliefs,
--         desires and values support: instantiations of AS1, and objections
--         under the pre-conditions of section 2.1.  It then evaluates the
--         level's value-based argumentation framework as an audience and
--         decides.  The decision becomes a premise at the next level: the
--         agent performs it and believes its result.
-- Part 3  The legal order.  The law of New York in 1805 as a Kelsenian
--         normative system (principles I-III of the chapter): norms as
--         individuals, validity derived from a basic norm, precedence, and
--         normative connections to English law (Keeble v. Hickeringill) and
--         to the norm Livingston proposes.  The deontic operators O, P (with
--         OS1) are evaluated for each judge before its final decision.
-- Part 4  The chapter's model K = <(N, <), {D, emptyset, R^n_{a,g}, nu}>:
--         the states of knowledge are the norms; D holds the judges' belief
--         states through the hearing; R^n_{a,g} contains the decisions a of
--         the judges g that the norm n allows; nu is what each judge believes.
--         Cohen and Levesque's Poss_a and After_a are <g:a> and [g:a]; a
--         nominal names a judge's belief state after a level (Bel_g^t).
module pierson_post.
accumulate lists, kelsen, ihl.

-- ===========================================================================
-- The propositions (section 4, Tables I-III)

kind fact ::=
      f1        -- Post was in pursuit of the fox
    | f2        -- Post had neither captured nor wounded the fox (no possession)
    | f3        -- Pierson killed the fox to spoil Post's sport (malicious intent)
    | f4        -- Foxes kill livestock
    | f5        -- Encouraging hunting will reduce the number of foxes
    | f6        -- Reducing the number of foxes protects the livestock of farmers
    | f7        -- If hunting is discouraged, needless animal suffering is not inflicted
    | productive | fewerFoxes | farmersProtected | reducedSuffering
    | encouraged | discouraged      -- decided at level 1
    | ownership                     -- decided at level 2
    | plaintiff | defendant.        -- decided at level 3

-- ===========================================================================
-- Part 3, declared first (the agents obey it): the legal order
--
-- The authorities Tompkins relies on (T2, T4: Justinian, Puffendorf, Grotius):
-- a wild animal is owned only by occupancy.  The consequences of ownership
-- (Level 3, Lindahl's "b -> c", section 6 of the paper).  T7: without
-- ownership there is no remedy, because the loss of sport is not a legal
-- injury.

system new_york : fact {
    basic constitution.
    norm reception permits anyone does findDefendant under constitution.
    norm occupancy forbids ownership when f2 under reception.
    norm remedy obliges anyone does findPlaintiff when ownership under reception.
    norm no_remedy forbids anyone does findPlaintiff when not ownership under reception.
    norm no_title obliges anyone does findDefendant when not ownership under reception.
}

-- Keeble v. Hickeringill (1707), the one precedent cited (T5): malicious
-- interference with a productive activity gives a remedy.  A normative
-- connection (principle III): it derives its validity from the reception of
-- English law in New York.
system english : fact {
    norm keeble obliges anyone does findPlaintiff when f3, productive under reception.
}

-- The norm Livingston would have the court make (L4, L5): where there is
-- pursuit and hunting is to be encouraged, there ought to be ownership.  He
-- sets it above the authorities ("if men themselves change with the times,
-- why should not laws also undergo an alteration?").
system livingston_law : fact {
    norm pursuit_rule obliges ownership when f1, encouraged under reception.
    precedence pursuit_rule > occupancy.
}

-- ===========================================================================
-- Part 1.  The agents

-- The messages of the hearing
kind command ::= propose int (channel (list string))      -- which arguments can you make?
               | decide int (list string) (channel ruling).
                                    -- evaluate the level, having heard the
                                    -- arguments every agent put forward, and decide

-- A judge's ruling at a level: its name, the arguments it accepts (in),
-- rejects (out) and leaves undecided, its decision ("none" if no action is
-- justified), and its knowledge before and after deciding
kind ruling ::= ruling string (list string) (list string) (list string) string
                       (agent fact) (agent fact).

-- What every agent knows: the facts all agents agree on, the decisions open
-- at each level, desires 1-3 of Table I (all agents ascribe to them), and how
-- an agent takes part in the hearing
template judge : fact receives command {
    believe not productive.         -- Post was hunting for sport
    unknown fewerFoxes, farmersProtected, reducedSuffering,
            encouraged, discouraged, ownership, plaintiff, defendant.

    action encourageHunting  post encouraged, not discouraged.
    action discourageHunting post discouraged, not encouraged.
    action findOwnership     post ownership.
    action findNoOwnership   post not ownership.
    action findPlaintiff     post plaintiff, not defendant.
    action findDefendant     post defendant, not plaintiff.

    desire clearLaw   when (ownership, plaintiff) ; (not ownership, defendant)
                         ; (not ownership, f2).                              -- 1
    desire unclearLaw when (ownership, f2) ; (not ownership, plaintiff)
                         ; (not ownership, not f2).                          -- 2
    desire tradeRestricted when f3, productive, defendant.                   -- 3
    clearLaw        promotes lessLitigation.
    unclearLaw      demotes  lessLitigation.
    tradeRestricted demotes  economicBenefit.

    on(propose(L, Reply), K, K) :- arguments_made(K, L, Ids), Reply ! Ids.
    on(decide(L, Heard, Reply), K, K2) :-
        evaluate_level(K, L, Heard, In, Out, Und, D),
        (D = "none" -> K2 = K ; perform(D, K, K1), adopt_derived(D, K1, K2)),
        agent_name(K, N),
        Reply ! ruling(N, In, Out, Und, D, K, K2).
}

-- Public benefit as a value the law should recognise: desires 4-7 and the
-- derived desire 10 (T does not accept them)
template public_minded : fact {
    desire maliceCondemned when f3, plaintiff.                               -- 4
    desire maliceCondoned  when f3, defendant.                               -- 5
    desire lessThreat      when fewerFoxes, farmersProtected.                -- 6
    desire moreThreat      when not fewerFoxes, not farmersProtected.        -- 7
    derived huntingEncouraged when ownership, f1.                            -- 10
    maliceCondemned   promotes publicBenefit.
    maliceCondoned    demotes  publicBenefit.
    lessThreat        promotes publicBenefit.
    moreThreat        demotes  publicBenefit.
    huntingEncouraged promotes publicBenefit.
}

-- Humaneness: desires 8, 9 and the derived desire 11 (only B accepts them)
template humane : fact {
    desire moreSuffering when not reducedSuffering.                          -- 8
    desire lessSuffering when reducedSuffering.                              -- 9
    derived huntingDiscouraged when not f1, not ownership.                   -- 11
    moreSuffering      demotes  humaneness.
    lessSuffering      promotes humaneness.
    huntingDiscouraged promotes humaneness.
}

-- Table III (1 belief, -1 disbelief, 0 unknown)
--          F1  F2  F3  F4  F5  F6  F7
--   L       1   1   0   1   1   1   0
--   T       1   1   1   1   0   1   0
--   B       1   1  -1   0   0   0   1
--   A       1   1   1   1  -1  -1   0

-- Livingston, J. (the dissent): fox hunting is of public benefit
agent livingston : fact uses judge, public_minded {
    believe f1, f2, f4, f5, f6.
    unknown f3, f7.
    prefer publicBenefit > lessLitigation > economicBenefit.
    obeys new_york, english, livingston_law.
}

-- Tompkins, J. (the opinion of the court): only clear law counts
agent tompkins : fact uses judge {
    believe f1, f2, f3, f4, f6.
    unknown f5, f7.
    prefer lessLitigation > economicBenefit.
    obeys new_york, english.
}

-- Tony Banks: hunting is cruel; Pierson spared the fox
agent banks : fact uses judge, public_minded, humane {
    believe f1, f2, f7, not f3.
    unknown f4, f5, f6.
    prefer humaneness > publicBenefit > lessLitigation > economicBenefit.
    obeys new_york, english.
}

-- Anthony Trollope: hunters preserve foxes; Pierson's interference was malicious
agent trollope : fact uses judge, public_minded {
    believe f1, f2, f3, f4, not f5, not f6.
    unknown f7.
    prefer publicBenefit > lessLitigation > economicBenefit.
    obeys new_york, english.
}

type order_of  string -> lorder fact -> o.
order_of "livingston" O :- livingston_order O.
order_of "tompkins" O :- tompkins_order O.
order_of "banks" O :- banks_order O.
order_of "trollope" O :- trollope_order O.

-- The letters the paper uses for the agents
func letter  string -> string.
letter "livingston" = "L".
letter "tompkins" = "T".
letter "banks" = "B".
letter "trollope" = "A".

-- A decision at level 1 is a premise at level 2: the agent adopts the
-- derived desire the decision realises (Table II)
type adopt_derived  string -> agent fact -> agent fact -> o.
adopt_derived D K K1 :-
    if (D = "encourageHunting") then adopt "huntingEncouraged" K K1
    else if (D = "discourageHunting") then adopt "huntingDiscouraged" K K1
    else K1 = K.

-- ===========================================================================
-- Part 2.  The arguments of Figures 1-3

-- A circumstance: a proposition believed true, or believed false
kind literal ::= ptrue fact | pfalse fact.

-- What an agent must hold to make an objection (pre-conditions of section 2.1)
kind ground ::= g_knows literal      -- satS: the literal is believed
              | g_doubts literal     -- not satS: it is not believed (objection 1a)
              | g_denies literal     -- its opposite is believed
              | g_desire string      -- the agent has the desire
              | g_no_desire string   -- it does not (objection 15)
              | g_value string       -- it recognises the value
              | g_no_value string.   -- it does not (objection 16)

-- arg Id Level Kind Text Decision Value Desire Premises Grounds Paper
--   Kind      "AS1", or the number of the objection (section 2.1)
--   Decision  the action the argument supports ("" for none)
--   Value     the value it argues from ("" for a purely factual objection)
--   Desire    for AS1: the desire the action realises
--   Premises  for AS1: the circumstances R
--   Grounds   for an objection: what the objecting agent must hold
--   Paper     the agents that put it forward in the paper's figure
kind argument ::= arg string int string string string string string (list literal) (list ground)
                      (list string).

type argument  argument -> o.

-- Level 1: arguments about the world (Figure 1)
argument (arg "Arg1" 1 "AS1"
    "where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting"
    "encourageHunting" "publicBenefit" "lessThreat" [ptrue f4, ptrue f5, ptrue f6] [] ["L"]).
argument (arg "Arg2" 1 "AS1"
    "where fox hunting is cruel: discourage fox hunting, as reduced animal suffering"
    "discourageHunting" "humaneness" "lessSuffering" [ptrue f7] [] ["B"]).
argument (arg "V1a" 1 "16" "public benefit is not a value the law should promote"
    "" "" "" [] [g_no_value "publicBenefit"] ["T"]).
argument (arg "Kill" 1 "1a" "foxes may not kill livestock"
    "" "" "" [] [g_doubts (ptrue f4)] ["B"]).
argument (arg "Suff" 1 "15" "less suffering is not a desire we want to achieve"
    "" "" "" [] [g_no_desire "lessSuffering"] ["L"]).
argument (arg "Dem" 1 "4b" "encouraging hunting demotes public benefit: hunters preserve foxes"
    "" "publicBenefit" "" [] [g_denies (ptrue f5), g_value "publicBenefit"] ["A"]).
argument (arg "Cons" 1 "2a" "encouraging hunting will not reduce the foxes: hunters conserve them"
    "" "" "" [] [g_denies (ptrue f5)] ["A"]).
argument (arg "Alt" 1 "6" "not encouraging hunting leaves foxes to more efficient pest control: fewer foxes, promoting public benefit"
    "discourageHunting" "publicBenefit" "" [] [g_denies (ptrue f5), g_value "publicBenefit"] ["A"]).

-- Level 2: linking to legal concepts (Figure 2)
argument (arg "Arg3" 2 "AS1"
    "where there is pursuit and fox hunting is to be encouraged: find ownership established"
    "findOwnership" "publicBenefit" "huntingEncouraged" [ptrue f1, ptrue encouraged] [] ["L"]).
argument (arg "Arg4" 2 "AS1"
    "where there is pursuit and fox hunting is to be discouraged: find no ownership"
    "findNoOwnership" "humaneness" "huntingDiscouraged" [ptrue f1, ptrue discouraged] [] ["B"]).
argument (arg "Arg5" 2 "AS1"
    "where there is no possession: find no ownership"
    "findNoOwnership" "lessLitigation" "clearLaw" [ptrue f2] [] ["T", "L", "A", "B"]).
argument (arg "NotArg1" 2 "1a" "Arg1 does not hold: hunting is not to be encouraged"
    "" "" "" [] [g_doubts (ptrue encouraged)] ["A"]).
argument (arg "V1b" 2 "16" "public benefit is not a value the law should promote"
    "" "" "" [] [g_no_value "publicBenefit"] ["T"]).
argument (arg "NotArg2" 2 "1a" "Arg2 does not hold: hunting is not to be discouraged"
    "" "" "" [] [g_doubts (ptrue discouraged)] ["L"]).

-- Level 3: arguments in terms of legal concepts (Figure 3)
argument (arg "Arg6" 3 "AS1"
    "where there is ownership: find for plaintiff"
    "findPlaintiff" "lessLitigation" "clearLaw" [ptrue ownership] [] ["L"]).
argument (arg "Arg7" 3 "AS1"
    "where there is no ownership: find for defendant"
    "findDefendant" "lessLitigation" "clearLaw" [pfalse ownership] [] ["T"]).
argument (arg "Arg8" 3 "AS1"
    "where there is malicious interference by the defendant: find for plaintiff, condemning immoral behaviour"
    "findPlaintiff" "publicBenefit" "maliceCondemned" [ptrue f3] [] ["A"]).
argument (arg "Arg9" 3 "AS1"
    "where there is malicious interference by the defendant: do not find for defendant, which would condone it"
    "findPlaintiff" "publicBenefit" "maliceCondoned" [ptrue f3] [] ["A"]).
argument (arg "Arg10" 3 "10" "given the facts of Keeble (productive activity), finding for the defendant demotes economic benefit"
    "" "economicBenefit" "" [] [g_knows (ptrue f3), g_desire "tradeRestricted", g_value "economicBenefit"] ["T"]).
argument (arg "NotArg3" 3 "1a" "Arg3 does not hold: there is no ownership"
    "" "" "" [] [g_doubts (ptrue ownership)] ["T", "A", "B"]).
argument (arg "V1c" 3 "16" "public benefit is not a value the law should promote"
    "" "" "" [] [g_no_value "publicBenefit"] ["T"]).
argument (arg "NotMI" 3 "1a" "there was no malicious interference"
    "" "" "" [] [g_doubts (ptrue f3)] ["B"]).

-- The objections of the figures: objector, objected to, the objection it makes
type objects_to  string -> string -> string -> o.
objects_to "Arg2" "Arg1" "11a".   objects_to "Arg1" "Arg2" "11a".
objects_to "V1a" "Arg1" "16".     objects_to "Kill" "Arg1" "1a".
objects_to "Suff" "Arg2" "15".    objects_to "Dem" "Arg1" "4b".
objects_to "Cons" "Arg1" "2a".    objects_to "Alt" "Arg1" "6".
objects_to "Arg5" "Arg3" "11a".   objects_to "Arg3" "Arg5" "11a".
objects_to "Arg4" "Arg3" "11a".   objects_to "Arg3" "Arg4" "11a".
objects_to "Arg4" "Arg5" "10".    objects_to "Arg5" "Arg4" "10".
objects_to "NotArg1" "Arg3" "1a". objects_to "V1b" "Arg3" "16".
objects_to "NotArg2" "Arg4" "1a".
objects_to "Arg6" "Arg8" "11a".   objects_to "Arg8" "Arg6" "11a".
objects_to "Arg7" "Arg8" "11a".   objects_to "Arg8" "Arg7" "10".
objects_to "Arg7" "Arg6" "7b".    objects_to "Arg9" "Arg7" "8".
objects_to "Arg10" "Arg8" "10".   objects_to "NotArg3" "Arg6" "1a".
objects_to "V1c" "Arg8" "16".     objects_to "V1c" "Arg9" "16".
objects_to "NotMI" "Arg8" "1a".   objects_to "NotMI" "Arg9" "1a".

type arg_id  string -> argument -> o.
arg_id Id X :- argument X, X = arg Id _ _ _ _ _ _ _ _ _.

type level_args  int -> list string -> o.
level_args L Ids :- findall (Id\ sigma X\ (argument X, X = arg Id L _ _ _ _ _ _ _ _)) Ids.

func decision_of  string -> string.
decision_of Id = D :- arg_id Id (arg _ _ _ _ D _ _ _ _ _).

func value_of_arg  string -> string.
value_of_arg Id = V :- arg_id Id (arg _ _ _ _ _ V _ _ _ _).

-- ---------------------------------------------------------------------------
-- Definition 6: satisfaction with respect to the agent's beliefs W

type knows_lit, assumes_lit  list (belief fact) -> literal -> o.
knows_lit W (ptrue F) :- cert W F C, C > 0.0.
knows_lit W (pfalse F) :- cert W F C, C < 0.0.
assumes_lit W (ptrue F) :- cert W F C, C >= 0.0.
assumes_lit W (pfalse F) :- cert W F C, C =< 0.0.

-- The agent recognises the value V: one of its desires promotes or demotes it
type recognises  agent fact -> string -> o.
recognises K V :- once (prom K V D _, has_desire K D _).

type ground_holds  agent fact -> ground -> o.
ground_holds K (g_knows L) :- world K W, knows_lit W L.
ground_holds K (g_doubts L) :- world K W, not (knows_lit W L).
ground_holds K (g_denies (ptrue F)) :- world K W, knows_lit W (pfalse F).
ground_holds K (g_denies (pfalse F)) :- world K W, knows_lit W (ptrue F).
ground_holds K (g_desire D) :- has_desire K D _.
ground_holds K (g_no_desire D) :- not (has_desire K D _).
ground_holds K (g_value V) :- recognises K V.
ground_holds K (g_no_value V) :- not (recognises K V).

-- makes K Id: the agent K can put forward the argument Id.
-- AS1 (Definition 6, a presumptive argument): K believes the circumstances,
-- has the desire, and the desire bears on a value K recognises.
-- An objection: its pre-conditions hold for K, and K does not object to its own
-- argument.
type makes  agent fact -> string -> o.
makes K Id :-
    arg_id Id (arg _ _ Kind _ _ V D Ps Gs _),
    ( Kind = "AS1" ->
        world K W, all (knows_lit W) Ps, has_desire K D _, recognises K V
    ; all (ground_holds K) Gs,
      not (sigma T\ sigma Lb\ (objects_to Id T Lb, makes K T)) ).

-- entertains K Heard Id: the agent K, as an audience, takes the argument
-- into account.
--  - An AS1 argument: if K can assume its circumstances (satA), whoever put
--    it forward.
--  - An objection that K could make itself.
--  - An objection that K heard another agent put forward (Heard), unless K
--    rejects its grounds: a factual disagreement (K knows otherwise), or a
--    denial of a desire or value K holds.  Section 4: "the attack of A ...
--    can be ignored by L as it turned on a factual disagreement in the
--    previous level".
type entertains  agent fact -> list string -> string -> o.
entertains K Heard Id :-
    arg_id Id (arg _ _ Kind _ _ _ _ Ps Gs _),
    ( Kind = "AS1" -> world K W, all (assumes_lit W) Ps
    ; makes K Id -> true
    ; memb Id Heard, not (sigma G\ (member G Gs, rejects K G)) ).

-- rejects K G: K's own knowledge, desires or values contradict the ground G
-- of an objection it heard
type rejects  agent fact -> ground -> o.
rejects K (g_knows L) :- ground_holds K (g_denies L).
rejects K (g_doubts L) :- ground_holds K (g_knows L).
rejects K (g_denies L) :- ground_holds K (g_knows L).
rejects K (g_no_desire D) :- has_desire K D _.
rejects K (g_no_value V) :- recognises K V.

-- dismissed K Heard L Ids: the arguments of level L that K heard and does not
-- take into account
type dismissed  agent fact -> list string -> int -> list string -> o.
dismissed K Heard L Ids :-
    level_args L All, filter (Id\ (memb Id Heard, not (entertains K Heard Id))) All Ids.

-- The arguments of level L that the agent K can make
type arguments_made  agent fact -> int -> list string -> o.
arguments_made K L Ids :- level_args L All, filter (makes K) All Ids.

-- ---------------------------------------------------------------------------
-- Value-based argumentation frameworks (Bench-Capon 2003)

-- The rank of a value in the agent's ordering (1 is best; 99 if unranked)
func vrank  agent fact -> string -> int.
vrank K V = R :-
    audience K Chains,
    (Chains = [Ch | _], nth N Ch V -> R = N ; R = 99).

-- X defeats Y for the audience K (both among the arguments K entertains): X objects to Y; X and Y
-- are not for the same decision (then the objection questions a reason, not
-- the decision); and either X is not value-based, or K does not prefer Y's
-- value to X's
type defeats  agent fact -> string -> string -> o.
defeats K X Y :-
    objects_to X Y _,
    DX = decision_of X, DY = decision_of Y,
    not ((DX = DY, not (DX = ""))),
    VX = value_of_arg X,
    (VX = "" ; not (vrank K (value_of_arg Y) < vrank K VX)).

-- The grounded labelling: in when every defeater is out, out when some
-- defeater is in, undecided otherwise
type grounded  agent fact -> list string -> list string -> list string -> list string -> list string -> o.
grounded K Ns In0 Out0 In Out :-
    filter (N\ (not (memb N In0), not (memb N Out0),
               forall (member Y Ns, defeats K Y N) (memb Y Out0)))
           Ns NewIn,
    filter (N\ (not (memb N In0), not (memb N Out0),
               once (member Y Ns, defeats K Y N, (memb Y In0 ; memb Y NewIn))))
           Ns NewOut,
    ( (NewIn = [], NewOut = []) -> In = In0, Out = Out0
    ; append In0 NewIn In1, append Out0 NewOut Out1, grounded K Ns In1 Out1 In Out ).

-- The audience K evaluates level L and chooses the decision of the accepted
-- argument with the best value.  Only a value in K's own ordering is a reason
-- for K to act: an argument K heard for a value K does not hold may defeat
-- others, but K does not act on it ("none" if no accepted argument supports a
-- decision, or if the best ones support different decisions)
type evaluate_level  agent fact -> int -> list string -> list string -> list string -> list string -> string -> o.
evaluate_level K L Heard In Out Und D :-
    level_args L All, filter (entertains K Heard) All Ns,
    grounded K Ns [] [] In Out,
    filter (N\ (not (memb N In), not (memb N Out))) Ns Und,
    findall (P\ sigma N\ sigma Dn\ sigma R\ (member N In, Dn = decision_of N, not (Dn = ""),
                                    R = vrank K (value_of_arg N), R < 99,
                                    P = pr R Dn)) Ps,
    ( Ps = [] -> D = "none"
    ; map (P\ R\ sigma X\ P = pr R X) Ps Rs, sort Rs (Best :: _),
      findall (X\ member (pr Best X) Ps) Ds, sort_unique Ds Us,
      (Us = [D0] -> D = D0 ; D = "none") ).

-- ===========================================================================
-- The paper's results, to check against

type paper_decision  int -> string -> string -> o.
paper_decision 1 "livingston" "encourageHunting".
paper_decision 1 "tompkins" "none".
paper_decision 1 "banks" "discourageHunting".
paper_decision 1 "trollope" "discourageHunting".
paper_decision 2 "livingston" "findOwnership".
paper_decision 2 "tompkins" "findNoOwnership".
paper_decision 2 "banks" "findNoOwnership".
paper_decision 2 "trollope" "findNoOwnership".
paper_decision 3 "livingston" "findPlaintiff".
paper_decision 3 "tompkins" "findDefendant".
paper_decision 3 "banks" "findDefendant".
paper_decision 3 "trollope" "findPlaintiff".

-- The argument the paper says an agent relies on (sections 4 and 5)
type paper_uses  int -> string -> string -> o.
paper_uses 1 "livingston" "Arg1".
paper_uses 1 "banks" "Arg2".
paper_uses 1 "trollope" "Alt".
paper_uses 2 "livingston" "Arg3".
paper_uses 2 "tompkins" "Arg5".
paper_uses 2 "banks" "Arg5".
paper_uses 2 "trollope" "Arg5".
paper_uses 3 "livingston" "Arg6".
paper_uses 3 "tompkins" "Arg7".
paper_uses 3 "banks" "Arg7".
paper_uses 3 "trollope" "Arg8".

func level_title  int -> string.
level_title 1 = "Level 1: arguments about the world (Figure 1)".
level_title 2 = "Level 2: linking to legal concepts (Figure 2)".
level_title 3 = "Level 3: arguments in terms of legal concepts (Figure 3)".

func ok  o -> string.
ok G = (if G then "ok" else "DIFFERS").

-- = and not as predicates, to pass them as goals
type eq  A -> A -> o.
eq X X.
type fails  o -> o.
fails G :- not G.

func yn  o -> string.
yn G = (if G then "yes" else "no").

-- ===========================================================================
-- The hearing: the court and the agents as processes

type names  list string -> o.
names ["livingston", "tompkins", "banks", "trollope"].

type ask_proposals  int -> list (channel command) -> list (list string) -> o.
ask_proposals _ nil nil.
ask_proposals L (C :: Cs) (Ids :: Rest) :-
    nu r\ (C ! propose L r, r ? Ids), ask_proposals L Cs Rest.

type ask_rulings  int -> list string -> list (channel command) -> list ruling -> o.
ask_rulings _ _ nil nil.
ask_rulings L Heard (C :: Cs) (R :: Rest) :-
    nu r\ (C ! decide L Heard r, r ? R), ask_rulings L Heard Cs Rest.

-- The framework of a level: each argument with the agents that put it
-- forward, against the paper's figure (the paper's agents must be among them)
type show_framework  int -> list string -> list (list string) -> o.
show_framework L Names Made :-
    level_args L Ids,
    forall (member Id Ids) (
        arg_id Id (arg _ _ Kind Text _ V _ _ _ Paper),
        findall (X\ sigma I\ sigma N\ sigma Ms\ (nth I Names N, nth I Made Ms, memb Id Ms, X = letter N)) By,
        (V = "" -> Vs = "-" ; Vs = V),
        printf "  %-8s %-4s [%s] %s\n" [s Id, s Kind, s Vs, s Text],
        printf "           by %-8s paper: %-8s %s\n"
            [s (join "," By), s (join "," Paper), s (ok (all (P\ memb P By) Paper))]),
    findall (S\ sigma X\ sigma Y\ sigma Lb\ (member X Ids, objects_to X Y Lb,
                                             S = X ^ " -" ^ Lb ^ "-> " ^ Y)) Es,
    printf "  objections: %s\n" [s (join ", " Es)].

func list_text  list string -> string.
list_text L = (if (L = []) then "-" else join ", " L).

type show_ruling  int -> list string -> ruling -> o.
show_ruling L Heard (ruling N In Out Und D K _) :-
    audience K Chains, Chains = [Ch | _],
    printf "  %s, audience %s\n" [s N, s (join " > " Ch)],
    dismissed K Heard L Dis,
    printf "      heard and dismissed: %s\n" [s (list_text Dis)],
    printf "      in: %s   out: %s   undecided: %s\n"
        [s (list_text In), s (list_text Out), s (list_text Und)],
    paper_decision L N PD,
    ( paper_uses L N U -> Uses = U, UOk = ok (memb U In) ; Uses = "-", UOk = "ok" ),
    printf "      => %-17s paper: %-17s %s   relies on %s: %s\n"
        [s D, s PD, s (ok (eq D PD)), s Uses, s UOk].

-- One level: the proposals, the framework, the rulings
type hearing_level  list string -> list (channel command) -> int -> list ruling -> o.
hearing_level Names Inboxes L Rs :-
    printf "=== %s ===\n" [s (level_title L)],
    ask_proposals L Inboxes Made,
    show_framework L Names Made,
    condense Made All, remove_dups All Heard,
    printf "  the court hands every agent the arguments put forward: %s\n" [s (join ", " Heard)],
    ask_rulings L Heard Inboxes Rs,
    forall (member R Rs) (show_ruling L Heard R),
    nl.

-- ===========================================================================
-- The resolution after deliberation.  Each ruling carries the judge's
-- knowledge before (K0) and after (K1) its decision: the certainties below
-- are read from the knowledge the judge's process holds after the hearing,
-- the result of performing its decisions at the three levels.

type show_final  ruling -> o.
show_final (ruling N _ _ _ D _ K) :-
    world K W,
    map (P\ S\ sigma C\ (cert W P C, S = format "%s %s" [s (term_to_string P), s (sign_text C)]))
        [encouraged, discouraged, ownership, plaintiff, defendant] Ss,
    printf "  %-10s %s\n             => %s\n"
        [s N, s (join ", " Ss), s (if (D = "findPlaintiff") then "finds for the plaintiff (Post)"
                                   else "finds for the defendant (Pierson)")].

func sign_text  real -> string.
sign_text C = (if (C > 0.0) then "+" else (if (C < 0.0) then "-" else "?")).

type resolution  list ruling -> o.
resolution R3 :-
    print "=== Resolution after deliberation ===\n",
    print "  each judge's knowledge after the hearing (+ believed, - disbelieved, ? unknown):\n",
    forall (member R R3) (show_final R),
    findall (N\ member (ruling N _ _ _ "findPlaintiff" _ _) R3) ForP,
    findall (N\ member (ruling N _ _ _ "findDefendant" _ _) R3) ForD,
    length ForP NP, length ForD ND,
    printf "  the four audiences divide %d-%d: plaintiff %s; defendant %s\n"
        [i NP, i ND, s (join ", " ForP), s (join ", " ForD)],
    print "  (Banks and Trollope are the paper's hypothetical judges, other audiences)\n",
    court_record R3.

-- ---------------------------------------------------------------------------
-- The resolution of the court, hard-coded from the historical record, and
-- compared with the rulings the hearing computed for the court's judges

type record_citation, record_judgment, record_holding  string -> o.
record_citation "Pierson v. Post, 3 Cai. R. 175 (N.Y. Sup. Ct. 1805)".
record_judgment "findDefendant".     -- the judgment below, for Post, reversed
record_holding  "pursuit alone gives no property in a wild animal (ferae naturae); possession needs mortal wounding, capture, or control that deprives it of its natural liberty. Post never had the fox, so Pierson's taking it was no wrong.".

-- the judges of the record: the opinion of the court and the dissent
type record_opinion  string -> string -> o.
record_opinion "tompkins"   "findDefendant".   -- for the court
record_opinion "livingston" "findPlaintiff".   -- dissenting

func party  string -> string.
party "findDefendant" = "the defendant, Pierson".
party "findPlaintiff" = "the plaintiff, Post".

type court_record  list ruling -> o.
court_record R3 :-
    record_citation C, record_judgment J, record_holding H,
    print "=== The resolution of the court (hard-coded from the record) ===\n",
    printf "  %s\n" [s C],
    printf "  Judgment: for %s; the judgment below, for Post, is reversed.\n" [s (party J)],
    print "  Opinion of the court: Tompkins, J.   Dissent: Livingston, J.\n",
    printf "  Holding: %s\n" [s H],
    print "  the record against the rulings computed in the hearing:\n",
    forall (record_opinion N D) (
        member (ruling N _ _ _ DC _ _) R3,
        printf "    %-10s record: %-14s computed: %-14s %s\n" [s N, s D, s DC, s (ok (eq D DC))]),
    member (ruling "tompkins" _ _ _ DT _ _) R3,
    printf "    %-10s record: %-14s computed: %-14s %s   (Tompkins gives the opinion of the court)\n\n"
        [s "judgment", s J, s DT, s (ok (eq J DT))].

-- ===========================================================================
-- The resolution in words.  Every word printed here is a string written in
-- this program: the texts of the arguments (Part 2), the phrase tables
-- below, the names of the agents and values, and the sentence templates of
-- the printf calls.  The program only chooses and combines them, from the
-- rulings it computed.

func decision_words  string -> string.
decision_words "encourageHunting"  = "fox hunting is to be encouraged".
decision_words "discourageHunting" = "fox hunting is to be discouraged".
decision_words "findOwnership"     = "ownership is established".
decision_words "findNoOwnership"   = "there is no ownership".
decision_words "findPlaintiff"     = "judgment for the plaintiff, Post".
decision_words "findDefendant"     = "judgment for the defendant, Pierson".
decision_words "none"              = "no side is taken".

func value_words  string -> string.
value_words "publicBenefit"   = "public benefit".
value_words "lessLitigation"  = "less litigation".
value_words "economicBenefit" = "economic benefit".
value_words "humaneness"      = "humaneness".
value_words ""                = "no value".

func level_question  int -> string.
level_question 1 = "Level 1. Should fox hunting be encouraged?".
level_question 2 = "Level 2. Did the pursuit give ownership?".
level_question 3 = "Level 3. For whom should the court find?".

func role_words  string -> string.
role_words "tompkins"   = "Tompkins, J., for the court".
role_words "livingston" = "Livingston, J., dissenting".
role_words "banks"      = "Tony Banks, a hypothetical judge of the paper".
role_words "trollope"   = "Anthony Trollope, a hypothetical judge of the paper".

func arg_text  string -> string.
arg_text Id = T :- arg_id Id (arg _ _ _ T _ _ _ _ _ _).

-- An argument in words: its text, its name and its value
func arg_words  string -> string.
arg_words Id = format "\"%s\" (%s; value: %s)" [s (arg_text Id), s Id, s (value_words (value_of_arg Id))].

-- The deciding argument: the accepted argument for the decision whose value
-- ranks best in the judge's ordering (the rule of evaluate_level)
type deciding  agent fact -> list string -> string -> string -> o.
deciding K In D Id :-
    findall (P\ sigma N\ sigma R\ (member N In, decision_of N = D,
                                   R = vrank K (value_of_arg N), R < 99, P = pr R N)) Ps,
    sort Ps (pr _ Id :: _).

-- One level of a judge's opinion: the decision, the argument it rests on,
-- and each rejected argument for another decision with what defeated it
type explain_level  int -> ruling -> o.
explain_level L (ruling _ In Out _ D K _) :-
    printf "    %s\n      Decision: %s.\n" [s (level_question L), s (decision_words D)],
    ( D = "none" ->
        print "      Because: no accepted argument for a decision argues from a value in the judge's ordering.\n"
    ; deciding K In D Id,
      printf "      Because: %s.\n" [s (arg_words Id)] ),
    forall (member Y Out, not (decision_of Y = ""), not (decision_of Y = D)) (
        printf "      Rejected: %s,\n" [s (arg_words Y)],
        findall (X\ (member X In, objects_to X Y _, defeats K X Y)) Xs0, remove_dups Xs0 Xs,
        forall (member X Xs) (printf "        defeated by %s\n" [s (arg_words X)])).

type opinion_of  list (list ruling) -> string -> o.
opinion_of Rs N :-
    Rs = [R1 | _], member (ruling N _ _ _ _ K _) R1,
    audience K Chains, Chains = [Ch | _],
    map (V\ W\ W = value_words V) Ch Ws,
    printf "  %s. Values, best first: %s.\n" [s (role_words N), s (join ", " Ws)],
    forall (nth L Rs RL) (
        member R RL, R = ruling N _ _ _ _ _ _,
        explain_level L R),
    nl.

type opinions  list (list ruling) -> o.
opinions Rs :-
    record_judgment J,
    print "=== The resolution in words ===\n",
    printf "  Judgment: for %s. Opinion of the court: Tompkins, J. Dissent: Livingston, J.\n  (from the court record written in this program)\n\n"
        [s (party J)],
    forall (member N ["tompkins", "livingston", "banks", "trollope"]) (opinion_of Rs N),
    print "  Note: every word of this section is a string written in pierson_post.k: the texts of the\n",
    print "  arguments, the phrase tables decision_words, value_words, level_question and role_words,\n",
    print "  the names of the agents, arguments and values, and the sentence templates. The program\n",
    print "  chooses and combines them from the rulings it computed; it adds no other words.\n\n".

-- ===========================================================================
-- Part 3.  The legal order applied to each judge before its last decision

type deontic_row  string -> agent fact -> o.
deontic_row N K :-
    order_of N O, world K W,
    Own = to_be (lit ownership 1.0), NotOwn = to_be (lit ownership (0.0 - 1.0)),
    OOwn = yn (is_obliged O N W Own), NPNot = yn (fails (is_permitted O N W NotOwn)),
    printf "  %-10s O findPlaintiff %-3s F findPlaintiff %-3s O findDefendant %-3s O ownership %-3s F ownership %-3s OS1 %s\n"
        [s N,
         s (yn (is_obliged O N W (to_do "findPlaintiff"))),
         s (yn (is_forbidden O N W (to_do "findPlaintiff"))),
         s (yn (is_obliged O N W (to_do "findDefendant"))),
         s OOwn, s (yn (is_forbidden O N W Own)), s (ok (eq OOwn NPNot))].

-- The valid norms of an order, each with the chain that makes it valid
type valid_list  lorder fact -> string -> o.
valid_list O Title :-
    norms_of O Ns,
    findall (S\ sigma X\ sigma I\ sigma C\ (member X Ns, X = norm I _ _ _ _ _,
                                           validity_chain O I C, S = join " > " C)) Ss,
    printf "  valid norms, %s:\n    %s\n" [s Title, s (join "\n    " Ss)].

-- ===========================================================================
-- Part 4.  The chapter's model K = <(N, <), {D, emptyset, R^n_{a,g}, nu}>

-- A step of a judge: from a world, with its beliefs, by a decision, to a world
kind hstep ::= hstep string (list (belief fact)) string string (action fact) string.

-- The worlds and steps of one judge through the levels: N@facts, then
-- N@levelL after each level at which it decides
type judge_path  list ruling -> string -> list (pair string (list (belief fact))) -> list hstep -> o.
judge_path Rs N Worlds Steps :-
    findall (R\ sigma I\ sigma O\ sigma U\ sigma D\ sigma K0\ sigma K1\
                (member R Rs, R = ruling N I O U D K0 K1)) Mine,
    Mine = [ruling _ _ _ _ _ K0 _ | _], world K0 W0,
    Start = N ^ "@facts",
    path_steps N Start W0 Mine 1 Worlds0 Steps,
    Worlds = [pr Start W0 | Worlds0].

type path_steps  string -> string -> list (belief fact) -> list ruling -> int
                 -> list (pair string (list (belief fact))) -> list hstep -> o.
path_steps _ _ _ nil _ nil nil.
path_steps N From W (ruling _ _ _ _ D K0 K1 :: Rs) L Worlds Steps :-
    if (D = "none") then path_steps N From W Rs (L + 1) Worlds Steps
    else ( To = N ^ "@level" ^ int_to_string L, world K1 W1, has_action K0 D Act,
           path_steps N To W1 Rs (L + 1) Ws Ss,
           Worlds = [pr To W1 | Ws], Steps = [hstep From W N D Act To | Ss] ).

-- The valuation of a world: p where p is believed, not_p where it is disbelieved
type world_val  pair string (list (belief fact)) -> list (pair string string) -> o.
world_val (pr Wn W) V :-
    findall (X\ sigma P\ sigma C\ (member (belief P C) W,
                 (C >= 1.0, X = pr (term_to_string P) Wn ; C =< (0.0 - 1.0), X = pr ("not_" ^ term_to_string P) Wn))) V.

-- The model: the norms of the order O ordered by validity (a norm below the
-- norm it derives its validity from), the same worlds D at every norm, and at
-- the norm n the judges' decisions that n allows together with every norm
-- above it (R^n_{a,g}, cumulative frame), labelled with the judge and the
-- decision.  Every world is named by a nominal.
type hearing_model  lorder fact -> list ruling -> ihl_model -> o.
hearing_model O Rs (ihl Order States Noms) :-
    O = lorder Ns _ Ls Bs,
    map (X\ I\ sigma S\ sigma Ad\ sigma Mo\ sigma T\ sigma C\ X = norm I S Ad Mo T C) Ns Ids0,
    map (B\ I\ sigma S\ B = pr I S) Bs Bids, append Bids Ids0 Ids,
    names Js,
    map (N\ P\ sigma Ws\ sigma Ss\ (judge_path Rs N Ws Ss, P = pr Ws Ss)) Js Paths,
    map (P\ Ws\ sigma Ss\ P = pr Ws Ss) Paths WLs, condense WLs AllWorlds,
    map (P\ Ss\ sigma Ws\ P = pr Ws Ss) Paths SLs, condense SLs AllSteps,
    map (P\ Wn\ sigma W\ P = pr Wn W) AllWorlds Worlds,
    map world_val AllWorlds VLs, condense VLs Val,
    map (L\ Q\ sigma M\ sigma N\ (L = pr M N, Q = pr N M)) Ls Order,
    map (N\ St\ sigma Edges\
            (findall (E\ sigma D\ sigma W\ sigma Ag\ sigma A\ sigma Act\ sigma T\
                         (member (hstep D W Ag A Act T) AllSteps,
                          allowed_in O cumulative N Ag W A Act, E = iedge D Ag A T)) Edges,
             St = mkstate N Worlds nil Edges nil Val))
        Ids States,
    map (Wn\ G\ G = pr Wn Wn) Worlds Noms.

-- verify Text M S Nom F Expected: @Nom F at the state S, against the expected answer
type verify  string -> ihl_model -> string -> string -> ihf -> string -> o.
verify Text M S Nom F Expected :-
    R = yn (isat M S Nom (iat Nom F)),
    printf "  %-76s %-3s %s\n" [s Text, s R, s (ok (eq R Expected))].

-- <g:a1><g:a2>...F: Poss along a judge's own decisions (Cohen and Levesque)
func poss  string -> list string -> ihf -> ihf.
poss _ nil F = F.
poss G (A :: As) F = idia_act G A (poss G As F).

-- ===========================================================================

type main o.
main :-
    print "Pierson v. Post: Atkinson & Bench-Capon (2005) in the multi-agent model of\nTowards a Formal Language in Law\n\n",
    print "##### Parts 1-2. The four agents argue the case at three levels\n\n",
    names Names,
    nu il\ nu it\ nu ib\ nu ia\ (
        livingston_start il, tompkins_start it, banks_start ib, trollope_start ia,
        Inboxes = [il, it, ib, ia],
        hearing_level Names Inboxes 1 R1,
        hearing_level Names Inboxes 2 R2,
        hearing_level Names Inboxes 3 R3,
        append R1 R2 R12, append R12 R3 Rs,

        resolution R3,
        opinions [R1, R2, R3],

        print "##### Part 3. The legal order (Kelsen) and each judge's deontic position before its last decision\n\n",
        new_york NY, english EN, livingston_law LL,
        merge_orders [NY, EN] Received, merge_orders [NY, EN, LL] Proposed,
        valid_list Proposed "with Livingston's norm",
        connections Proposed Cs,
        map (C\ S\ sigma A\ sigma B\ (C = pr A B, S = A ^ " -> " ^ B)) Cs CSs,
        printf "  normative connections (principle III): %s\n" [s (join ", " CSs)],
        print "  each judge under the order it obeys, in its beliefs after level 2:\n",
        forall (member (ruling N _ _ _ _ K _) R3) (deontic_row N K),
        nl,

        print "##### Part 4. The model K = <(N, <), {D, emptyset, R^n_{a,g}, nu}> of the hearing\n\n",
        hearing_model Proposed Rs M,
        ihl_problems M Ps, length Ps NP,
        ihl_states M Ss,
        printf "  states of knowledge (norms): %s\n" [s (join ", " Ss)],
        worlds_at M "constitution" Ws, length Ws NW,
        printf "  worlds D (%d): %s\n" [i NW, s (join ", " Ws)],
        printf "  conditions of an IHL model not met: %d\n" [i NP],
        forall (member P Ps) (printf "    %s\n" [s P]),
        print "\n  Poss and After along each judge's decisions:\n",
        LDs = ["encourageHunting", "findOwnership", "findPlaintiff"],
        verify "@L <L:encourage><L:findOwnership><L:findPlaintiff> plaintiff, at reception"
               M "reception" "livingston@facts" (poss "livingston" LDs (iprop "plaintiff")) "yes",
        verify "  the same at occupancy (no ownership without possession)"
               M "occupancy" "livingston@facts" (poss "livingston" LDs (iprop "plaintiff")) "no",
        verify "  the same at pursuit_rule (Livingston's norm)"
               M "pursuit_rule" "livingston@facts" (poss "livingston" LDs (iprop "plaintiff")) "yes",
        verify "@L after level 1: <L:findOwnership> top at occupancy (Poss: not allowed)"
               M "occupancy" "livingston@level1" (idia_act "livingston" "findOwnership" itop) "no",
        verify "@L after level 1: [L:findOwnership] bot at occupancy (After, intuitionistic)"
               M "occupancy" "livingston@level1" (ibox_act "livingston" "findOwnership" ibot) "no",
        ADs = ["discourageHunting", "findNoOwnership", "findPlaintiff"],
        verify "@A <A:discourage><A:findNoOwnership><A:findPlaintiff> plaintiff, at reception"
               M "reception" "trollope@facts" (poss "trollope" ADs (iprop "plaintiff")) "yes",
        verify "  the same at no_remedy (no remedy without ownership, T7)"
               M "no_remedy" "trollope@facts" (poss "trollope" ADs (iprop "plaintiff")) "no",
        verify "  the same at keeble (no productive activity: the precedent does not apply)"
               M "keeble" "trollope@facts" (poss "trollope" ADs (iprop "plaintiff")) "yes",
        TDs = ["findNoOwnership", "findDefendant"],
        verify "@T <T:findNoOwnership><T:findDefendant> defendant, at occupancy"
               M "occupancy" "tompkins@facts" (poss "tompkins" TDs (iprop "defendant")) "yes",
        verify "  the same at no_title"
               M "no_title" "tompkins@facts" (poss "tompkins" TDs (iprop "defendant")) "yes",
        BDs = ["discourageHunting", "findNoOwnership", "findDefendant"],
        verify "@B <B:discourage><B:findNoOwnership><B:findDefendant> defendant, at no_remedy"
               M "no_remedy" "banks@facts" (poss "banks" BDs (iprop "defendant")) "yes",
        print "\n  Beliefs at moments (Bel_g^t as @t p, with t naming g's state after a level):\n",
        verify "@tompkins@level2 not_ownership" M "constitution" "tompkins@level2" (iprop "not_ownership") "yes",
        verify "@livingston@level2 ownership" M "constitution" "livingston@level2" (iprop "ownership") "yes",
        verify "@trollope@level1 discouraged" M "constitution" "trollope@level1" (iprop "discouraged") "yes",
        verify "@tompkins@facts encouraged (T takes no side at level 1)"
               M "constitution" "tompkins@facts" (iprop "encouraged") "no",
        Per = yn (persistent M (idia_act "tompkins" "findNoOwnership" itop)),
        printf "  %-76s %-3s %s\n" [s "persistent: <T:findNoOwnership> top", s Per, s (ok (eq Per "yes"))]
    ),
    print "=== End ===\n".
