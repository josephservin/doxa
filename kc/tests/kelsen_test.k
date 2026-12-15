-- Kelsenian normative systems (module kelsen) on Pierson v. Post: the norm
-- of occupancy from Roman law, received by the courts of New York, against
-- the custom of hunters. Which verdicts are lawful depends on which norms are
-- valid and on their precedence.
module kelsen_test.
accumulate kelsen.

kind fact ::= pursuit | possession | ownership | malice | plaintiff | defendant.

agent court : fact {
    believe pursuit, not possession, malice.
    unknown ownership, plaintiff, defendant.
    action find_for_plaintiff post ownership, plaintiff, not defendant.
    action find_for_defendant post not ownership, defendant, not plaintiff.
}

func norms  list (norm fact).
norms = [
    -- the courts may decide cases (it authorises the norms they apply)
    norm("reception", "new_york", ["court"], permitted, to_do("decide"), all_of([])),
    -- Roman law (Justinian): without possession there is no ownership
    norm("occupancy", "roman", [], obliged, to_be(lit(ownership, -1.0)), lit(possession, -1.0)),
    -- the custom of hunters: pursuit gives ownership
    norm("hunters_custom", "custom", [], obliged, to_be(lit(ownership, 1.0)), lit(pursuit, 1.0)),
    -- malicious interference is forbidden to Pierson
    norm("no_interference", "common_law", ["pierson"], forbidden, to_do("interfere"), lit(malice, 1.0)),
    norm("free_hunting", "common_law", [], permitted, to_do("hunt"), all_of([]))
].

func basics  list (pair string string).
basics = [pr("constitution", "new_york")].

func links  list (pair string string).
links = [pr("constitution", "reception"), pr("reception", "occupancy"),
         pr("reception", "no_interference"), pr("reception", "free_hunting")].

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-60s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

type show  string -> list string -> o.
show(Q, Xs) :- printf("  %-60s [%s]\n", [s(Q), s(join(", ", Xs))]).

func own  formula fact.
own = lit(ownership, 1.0).
func not_own  formula fact.
not_own = lit(ownership, -1.0).

type main o.
main :-
    court(K), world(K, W),

    print("A. As decided: the custom is not part of the legal order\n"),
    A = lorder(norms, [], links, basics),
    validity_chain(A, "occupancy", C1), show("chain of validity of occupancy", C1),
    yes_no("hunters_custom is valid", valid(A, "hunters_custom")),
    connections(A, Cs),
    map(P\ X\ sigma M\ sigma N\ (P = pr(M, N), X = M ^ " -> " ^ N), Cs, Xs),
    show("normative connections between systems", Xs),
    yes_no("O not ownership", is_obliged(A, "court", W, to_be(not_own))),
    yes_no("F ownership", is_forbidden(A, "court", W, to_be(own))),
    yes_no("P ownership", is_permitted(A, "court", W, to_be(own))),
    yes_no("OS1: O not ownership <-> not P ownership", os1(A, W)),
    yes_no("F interfere, for pierson", is_forbidden(A, "pierson", W, to_do("interfere"))),
    yes_no("F interfere, for post (not an addressee)", is_forbidden(A, "post", W, to_do("interfere"))),
    yes_no("P hunt", is_permitted(A, "court", W, to_do("hunt"))),
    lawful_actions(A, K, L1), show("lawful verdicts", L1),
    yes_no("find_for_defendant fulfils an obligation", fulfils(A, K, "find_for_defendant")),

    print("B. The custom is recognised, with no precedence: an antinomy\n"),
    B = lorder(norms, [], [pr("reception", "hunters_custom") | links], basics),
    yes_no("hunters_custom is valid", valid(B, "hunters_custom")),
    solutions(X\ sigma I\ sigma J\ (antinomy(B, "court", W, I, J), X = I ^ " / " ^ J), An),
    show("antinomies", An),
    yes_no("O ownership -> P ownership (axiom D)", axiom_d(B, W)),
    lawful_actions(B, K, L2), show("lawful verdicts", L2),

    print("C. Roman law precedes the custom (Tompkins)\n"),
    Cc = lorder(norms, [pr("constitution", "reception"), pr("reception", "occupancy"),
                        pr("occupancy", "hunters_custom")],
                [pr("reception", "hunters_custom") | links], basics),
    yes_no("constitution precedes hunters_custom (transitive)", precedes(Cc, "constitution", "hunters_custom")),
    yes_no("occupancy precedes occupancy (reflexive)", precedes(Cc, "occupancy", "occupancy")),
    solutions(X\ sigma I\ sigma J\ (antinomy(Cc, "court", W, I, J), X = I ^ " / " ^ J), An3),
    show("antinomies", An3),
    lawful_actions(Cc, K, L3), show("lawful verdicts", L3),

    print("D. The custom precedes Roman law (Livingston)\n"),
    D = lorder(norms, [pr("hunters_custom", "occupancy")],
               [pr("reception", "hunters_custom") | links], basics),
    yes_no("O ownership", is_obliged(D, "court", W, to_be(own))),
    lawful_actions(D, K, L4), show("lawful verdicts", L4),
    perform("find_for_plaintiff", K, K1), world(K1, W1),
    violations(D, "court", W1, V1), show("violations after find_for_plaintiff", V1),
    violations(A, "court", W1, V2), show("... under order A", V2).

-- (OS1) Op <-> not P not p, for p = not ownership
type os1  lorder fact -> list (belief fact) -> o.
os1(O, W) :-
    if (is_obliged(O, "court", W, to_be(not_own)))
    then not(is_permitted(O, "court", W, to_be(own)))
    else is_permitted(O, "court", W, to_be(own)).

-- (D) Op -> Pp, for p = ownership
type axiom_d  lorder fact -> list (belief fact) -> o.
axiom_d(O, W) :-
    if (is_obliged(O, "court", W, to_be(own))) then is_permitted(O, "court", W, to_be(own)) else true.

