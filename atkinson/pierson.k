-- Pierson v. Post (Supreme Court of New York, 1805), reconstructed in K after
-- K. Atkinson & T. Bench-Capon, "Legal case-based reasoning as practical
-- reasoning", Artificial Intelligence and Law 13 (2005) 93-131.
--
-- Four agents argue the case at three levels; the conclusion an agent reaches
-- at one level becomes a premise for it at the next (it performs the chosen
-- action in its own beliefs and adopts the derived desire, Table II):
--
--   Level 1  should fox hunting be encouraged?
--   Level 2  did pursuit give Post ownership of the fox?
--   Level 3  find for the plaintiff (Post) or the defendant (Pierson)?
--
--   livingston  (dissent)   public benefit: hunting protects farmers
--   tompkins    (majority)  only clear law (less litigation) counts
--   banks       (Tony Banks)        humaneness: hunting is cruel
--   trollope    (Anthony Trollope)  public benefit, but hunters preserve foxes
--
-- Expected outcome (paper, section 4): livingston and trollope find for the
-- plaintiff, tompkins and banks for the defendant.
--
-- The hearing is a system of processes (the pi-calculus layer of K): a
-- framework server holds the shared argumentation framework, each judge is an
-- agent process serving its inbox, and the court coordinates them over
-- channels.
module pierson.
accumulate atkinson.

-- ---------------------------------------------------------------------------
-- The ontology of the case

kind fact ::= pursuit | possession | productive | fewerFoxes | farmersProtected | hunting
            | animalSuffering | foxesPreserved | ownership | plaintiff | defendant | malice
            | foxesKill.

-- ---------------------------------------------------------------------------
-- Messages

-- to the framework server
kind fw_request ::= post_req (argument fact) string
                  | get (channel (list (entry fact))).

-- from the court to a judge; the last argument is the channel for the reply
kind command ::= propose (list string) (channel fw_request) (channel reply)
               | challenge (channel fw_request) (channel reply)
               | decide (list (agent fact)) (list (pair string string)) (channel fw_request)
                        (channel reply).

-- from a judge to the court
kind reply ::= done (agent fact) | decided (agent fact) string.

-- ---------------------------------------------------------------------------
-- What every judge knows: the facts of the case, the actions at each level,
-- the desires of Tables I and II, and how a judge takes part in the hearing

template case : fact receives command {
    believe pursuit, not possession, not productive,              -- F1, F2
            not fewerFoxes, not farmersProtected.
    unknown hunting, animalSuffering, foxesPreserved, ownership, plaintiff,
            defendant, malice, foxesKill.

    action encourageHunting  pre foxesKill  post hunting.
    action discourageHunting post not hunting.
    action findOwnership     post ownership.
    action findNoOwnership   post not ownership.
    action findPlaintiff     post plaintiff, not defendant.
    action findDefendant     post defendant, not plaintiff.

    desire clearLawP         when ownership, plaintiff.            -- 1
    desire clearLawD         when not ownership, defendant.        -- 1
    desire clearLawNoPoss    when not ownership, not possession.   -- 1
    desire unclearOwnNoPoss  when ownership, not possession.       -- 2
    desire unclearP          when not ownership, plaintiff.        -- 2
    desire tradeRestricted   when malice, productive, defendant.   -- 3
    desire maliceCondemned   when malice, plaintiff.               -- 4
    desire maliceCondoned    when malice, defendant.               -- 5
    desire lessThreat        when fewerFoxes, farmersProtected.    -- 6
    desire moreSuffering     when animalSuffering.                 -- 8
    desire lessSuffering     when not animalSuffering.             -- 9
    derived huntingEncouraged  when ownership, pursuit.            -- 10
    derived huntingDiscouraged when not ownership, pursuit.        -- 11
    desire pestsPreserved    when foxesPreserved.

    clearLawP        promotes lessLitigation.
    clearLawD        promotes lessLitigation.
    clearLawNoPoss   promotes lessLitigation.
    unclearOwnNoPoss demotes  lessLitigation.
    unclearP         demotes  lessLitigation.
    tradeRestricted  demotes  economicBenefit.

    -- Propose: post the positions for the actions open at this level
    on(propose(Actions, FW, Court), K, K) :-
        solutions(X\ sigma A\ (member(A, Actions), as1(K, A, X)), Ps),
        agent_name(K, N), post_all(FW, N, Ps),
        Court ! done(K).

    -- Challenge: post every objection to the positions in the framework
    on(challenge(FW, Court), K, K) :-
        F = snapshot(FW),
        map(En\ A\ sigma B\ sigma D\ sigma V\ sigma Pre\ sigma Post\
                En = entry(position(A, D, V, Pre, Post), B), F, Acts),
        sort_unique(Acts, Debated),
        solutions(Y\ sigma X\ sigma By\ (member(entry(X, By), F), objection_to(K, Debated, X, Y)), Ys),
        agent_name(K, N), post_all(FW, N, Ys),
        Court ! done(K).

    -- Decide: choose; the conclusion becomes a premise (perform it, adopt its desire)
    on(decide(Agents, Choices, FW, Court), K, K2) :-
        Choice = choose(Agents, snapshot(FW), K),
        perform(Choice, K, K1),
        (memb(pr(Choice, D), Choices), not(D = "") -> adopt(D, K1, K2) ; K2 = K1),
        Court ! decided(K2, Choice).
}

-- Public benefit as a value the law should recognise (desires 4-7, 10)
template public_minded : fact {
    maliceCondemned   promotes publicBenefit.
    maliceCondoned    demotes  publicBenefit.
    lessThreat        promotes publicBenefit.
    huntingEncouraged promotes publicBenefit.
    pestsPreserved    demotes  publicBenefit.
}

-- Livingston: foxes kill livestock; hunting reduces foxes, protecting farmers
agent livingston : fact uses case, public_minded {
    believe foxesKill.
    action encourageHunting pre foxesKill post hunting, fewerFoxes, farmersProtected.
    prefer publicBenefit > lessLitigation > economicBenefit.
}

-- Tompkins: the law should look only to clear law; Pierson was malicious
agent tompkins : fact uses case {
    believe foxesKill, malice.
    prefer lessLitigation > economicBenefit.
}

-- Tony Banks: hunting is cruel; discouraging it spares animals
agent banks : fact uses case, public_minded {
    believe not malice.
    action encourageHunting  pre foxesKill post hunting, animalSuffering.
    action discourageHunting post not hunting, not animalSuffering.
    moreSuffering      demotes  humaneness.
    lessSuffering      promotes humaneness.
    huntingDiscouraged promotes humaneness.
    prefer humaneness > publicBenefit > lessLitigation > economicBenefit.
}

-- Anthony Trollope: hunters preserve foxes; without hunting farmers would wipe
-- them out; Pierson's interference was malicious
agent trollope : fact uses case, public_minded {
    believe foxesKill, malice.
    action encourageHunting  pre foxesKill post hunting, foxesPreserved.
    action discourageHunting post not hunting, fewerFoxes, farmersProtected.
    prefer publicBenefit > lessLitigation > economicBenefit.
}

-- ---------------------------------------------------------------------------
-- The levels of the case: the two decisions open at each level and the
-- desire a judge derives from each decision ("" for none)

kind level ::= level string (list (pair string string)).

func levels  list level.
levels = [
    level("Level 1: should fox hunting be encouraged?",
          [pr("encourageHunting", "huntingEncouraged"), pr("discourageHunting", "huntingDiscouraged")]),
    level("Level 2: did pursuit give Post ownership of the fox?",
          [pr("findOwnership", ""), pr("findNoOwnership", "")]),
    level("Level 3: find for the plaintiff or for the defendant?",
          [pr("findPlaintiff", ""), pr("findDefendant", "")])
].

-- ---------------------------------------------------------------------------
-- The framework server: the shared argumentation framework of a level

type framework_server  channel fw_request -> list (entry fact) -> o.
framework_server(C, F) :-
    C ? R,
    ( R = post_req(X, By) -> framework_server(C, post(X, By, F))
    ; R = get(Reply) -> Reply ! F, framework_server(C, F)
    ; framework_server(C, F) ).

-- The current framework, asked of the server
func snapshot  channel fw_request -> list (entry fact).
snapshot(FW) = F :- nu r\ (FW ! get(r), r ? F).

type post_all  channel fw_request -> string -> list (argument fact) -> o.
post_all(_, _, []).
post_all(FW, By, [X | Xs]) :- FW ! post_req(X, By), post_all(FW, By, Xs).

-- ---------------------------------------------------------------------------
-- The court

type broadcast  list (channel command) -> command -> o.
broadcast([], _).
broadcast([J | Js], Cmd) :- J ! Cmd, broadcast(Js, Cmd).

-- Wait for one reply per judge; keep the judges' current knowledge
type collect  channel reply -> int -> list (agent fact) -> list (agent fact)
                -> list (pair string string) -> list (pair string string) -> o.
collect(_, 0, As, As, Ds, Ds).
collect(Replies, N, As0, As, Ds0, Ds) :-
    N > 0,
    Replies ? R,
    (R = done(K), C = "" ; R = decided(K, C)),
    agent_name(K, Name),
    map(K0\ K1\ sigma N0\ (agent_name(K0, N0), if (N0 = Name) then K1 = K else K1 = K0), As0, As1),
    (C = "" -> Ds1 = Ds0 ; append(Ds0, [pr(Name, C)], Ds1)),
    collect(Replies, N - 1, As1, As, Ds1, Ds).

type report  pair string string -> o.
report(pr(Name, Choice)) :-
    if (Choice = "none") then printf("%s finds no action justified at this level\n", [s(Name)])
    else printf("%s chooses %s\n", [s(Name), s(Choice)]).

type hearing  list (channel command) -> channel reply -> level -> list (agent fact) -> list (agent fact) -> o.
hearing(Judges, Replies, level(Title, Choices), As0, As) :-
    length(Judges, N),
    printf("=== %s ===\n", [s(Title)]),
    map(C\ A\ sigma D\ C = pr(A, D), Choices, Actions),
    nu fw\ (
        spawn(framework_server(fw, [])),
        broadcast(Judges, propose(Actions, fw, Replies)),
        collect(Replies, N, As0, As1, [], _),
        broadcast(Judges, challenge(fw, Replies)),
        collect(Replies, N, As1, As2, [], _),
        F = snapshot(fw),
        forall(member(K, As2), explain(As2, Title, F, K)),
        broadcast(Judges, decide(As2, Choices, fw, Replies)),
        collect(Replies, N, As2, As, [], Decisions),
        forall(member(Dc, Decisions), report(Dc))).

type main o.
main :-
    livingston(L), tompkins(T), banks(B), trollope(A),
    nu replies\ nu iL\ nu iT\ nu iB\ nu iA\ (
        livingston_start(iL), tompkins_start(iT), banks_start(iB), trollope_start(iA),
        foldl(Lv\ As0\ As\ hearing([iL, iT, iB, iA], replies, Lv, As0, As), levels, [L, T, B, A], _),
        print("=== End of the hearing ===\n")).
