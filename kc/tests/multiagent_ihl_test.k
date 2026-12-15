-- Multi-agent semantic coupling in IHL (modules ihl and kelsen):
--   1. Joint causal & strategic worlds (`joint_kelsen_model` at horizon 2):
--      Post, Pierson, and Court co-inhabit a shared world domain D so one
--      agent's action mutates the shared beliefs seen by other agents and
--      dynamically triggers or defeats Kelsenian norms at step 2.
--   2. Agent/action-indexed modalities (`idia_ag`, `ibox_ag`, `idia_act`,
--      `ibox_act`) alongside global union `idia`/`ibox`.
--   3. Communicative epistemic refinement (`comm_ihl_model`, `iknow`,
--      `iep_dia`): speech acts refine ~^ep_{s,g} contravariantly along <=,
--      making intuitionistic multi-agent knowledge K_g persistent.
module multiagent_ihl_test.
accumulate lists, ihl, kelsen.

kind fact ::= pursuit | possession | ownership | malice | interfered | settled | decided.

system new_york : fact {
    basic constitution.
    norm reception permits [court] does decide under constitution.
    norm no_interference forbids pierson does interfere when malice under reception.
    norm free_hunting permits anyone does hunt under reception.
}

system roman : fact {
    norm occupancy obliges not ownership when not possession under reception.
}

agent post : fact {
    believe pursuit, not interfered, not settled.
    action capture
        pre pursuit, not interfered, not settled
        post possession, settled.
    obeys new_york.
}

agent pierson : fact {
    believe pursuit, malice, not settled.
    action interfere
        pre pursuit, not settled
        post interfered, not possession, settled.
    obeys new_york.
}

agent court : fact {
    believe pursuit, malice, not decided.
    action find_for_plaintiff
        pre settled, possession, not decided
        post decided, ownership.
    action find_for_defendant
        pre settled, not possession, not decided
        post decided, not ownership.
    obeys new_york, roman.
}

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-64s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func length_of  list string -> int.
length_of(L) = N :- length(L, N).

-- A broken epistemic structure where court distinguishes w1, w2 at s0
-- and forgets the distinction at s1 (violating contravariant refinement)
func bad_epistemic  ihl_model.
bad_epistemic =
    ihl([pr("s0", "s1")],
        [mkstate("s0", ["w1", "w2"], [], [], [], [pr("malice", "w1")]),
         mkstate("s1", ["w1", "w2"], [], [], [ieq("court", "w1", "w2")], [pr("malice", "w1")])],
        [pr("actual", "w1")]).

type main o.
main :-
    print("1. Joint multi-agent Kelsen-IHL model (Horizon = 2, {post, pierson, court})\n"),
    post(Po), pierson(Pi), court(Ct),
    court_order(Ord),
    SharedW0 = [
        belief(pursuit, 1.0),
        belief(malice, 1.0),
        belief(interfered, -1.0),
        belief(settled, -1.0),
        belief(decided, -1.0)
    ],
    joint_kelsen_model(Ord, [Po, Pi, Ct], SharedW0, cumulative, 2, MJ),
    ihl_problems(MJ, PJ),
    printf("  %-64s %d\n", [s("problems with joint model"), i(length_of(PJ))]),
    worlds_at(MJ, "occupancy", Ws),
    printf("  joint worlds (%d): %s\n", [i(length_of(Ws)), s(join(", ", Ws))]),

    -- Strategic interference at reception (before no_interference narrows the frame):
    -- Pierson's interfere disables Post's capture in the shared successor world
    yes_no("reception: <pierson:interfere> [post] not possession",
           isat(MJ, "reception", "now",
                idia_act("pierson", "interfere", ibox_ag("post", ineg(iprop("possession")))))),

    -- Causal-deontic composition across agents at occupancy:
    -- Step 1 (pierson:interfere) sets not_possession, triggering occupancy on court at Step 2
    yes_no("occupancy: <pierson:interfere> <court:find_for_defendant> not_ownership",
           isat(MJ, "occupancy", "now",
                idia_act("pierson", "interfere",
                         idia_act("court", "find_for_defendant", iprop("not_ownership"))))),
    yes_no("occupancy: <pierson:interfere> <court:find_for_plaintiff> ownership",
           isat(MJ, "occupancy", "now",
                idia_act("pierson", "interfere",
                         idia_act("court", "find_for_plaintiff", iprop("ownership"))))),

    -- Conversely, if Post captures at Step 1, possession=1.0 so occupancy allows find_for_plaintiff
    yes_no("occupancy: <post:capture> <court:find_for_plaintiff> ownership",
           isat(MJ, "occupancy", "now",
                idia_act("post", "capture",
                         idia_act("court", "find_for_plaintiff", iprop("ownership"))))),

    -- Normative protection at no_interference: Pierson's interfere edge is severed
    yes_no("no_interference: <pierson> not_possession",
           isat(MJ, "no_interference", "now", idia_ag("pierson", iprop("not_possession")))),
    yes_no("no_interference: <post:capture> possession",
           isat(MJ, "no_interference", "now", idia_act("post", "capture", iprop("possession")))),

    -- Two-step global coalition diamond (impossible in the old 1-step disjoint model!)
    yes_no("occupancy: dia (dia decided)",
           isat(MJ, "occupancy", "now", idia(idia(iprop("decided"))))),

    print("2. Communicative epistemic refinement (pre_trial <= testimony)\n"),
    CWorlds = ["w_malice", "w_innocent"],
    CVal    = [pr("pursuit", "w_malice"), pr("malice", "w_malice"),
               pr("pursuit", "w_innocent"), pr("not_malice", "w_innocent")],
    InitObs = [pr("post", ["pursuit", "malice"]),
               pr("court", ["pursuit"])],
    CSteps  = [comm_step("testimony", "post", "court", "malice")],
    CNoms   = [pr("actual", "w_malice")],
    comm_ihl_model("pre_trial", CWorlds, [], CVal, InitObs, CSteps, CNoms, MC),

    ihl_problems(MC, PC),
    printf("  %-64s %d\n", [s("problems with communicative model"), i(length_of(PC))]),
    yes_no("pre_trial, w_malice: K_post malice",
           isat(MC, "pre_trial", "w_malice", iknow("post", iprop("malice")))),
    yes_no("pre_trial, w_malice: K_court malice",
           isat(MC, "pre_trial", "w_malice", iknow("court", iprop("malice")))),
    yes_no("pre_trial, w_malice: E_court not_malice (epistemically open)",
           isat(MC, "pre_trial", "w_malice", iep_dia("court", iprop("not_malice")))),
    yes_no("testimony, w_malice: K_court malice (after post informs court)",
           isat(MC, "testimony", "w_malice", iknow("court", iprop("malice")))),
    yes_no("testimony, w_malice: E_court not_malice (uncertainty eliminated)",
           isat(MC, "testimony", "w_malice", iep_dia("court", iprop("not_malice")))),
    yes_no("persistent: K_court malice",
           persistent(MC, iknow("court", iprop("malice")))),

    print("3. Contravariant refinement violation check\n"),
    ihl_problems(bad_epistemic, BadPs),
    forall(member(BP, BadPs), printf("  %s\n", [s(BP)])).
