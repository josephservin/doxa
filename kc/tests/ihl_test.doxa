-- Intuitionistic hybrid logic (module ihl) on a model of a trial: the states
-- of knowledge are the stages of the trial (before and after the evidence),
-- the worlds are the accounts of what happened, and the nominal actual names
-- the account that is true.
module ihl_test.
accumulate ihl.

-- s0: before the evidence. Two accounts, a and b; pursuit is established in
--     both, possession in neither.
-- s1: after the evidence. A third account c turns out to be the same as b
--     (b ~ c), and possession is established in the actual account a.
func trial  ihl_model.
trial = ihl([pr("s0", "s1")],
            [kstate("s0", ["a", "b"], [],
                    [pr("a", "a"), pr("a", "b")],
                    [pr("pursuit", "a"), pr("pursuit", "b")]),
             kstate("s1", ["a", "b", "c"], [pr("b", "c")],
                    [pr("a", "a"), pr("a", "b"), pr("a", "c")],
                    [pr("pursuit", "a"), pr("pursuit", "b"), pr("pursuit", "c"), pr("possession", "a")])],
            [pr("actual", "a"), pr("account_b", "b")]).

-- The same model, but s1 forgets the account b
func bad  ihl_model.
bad = ihl([pr("s0", "s1")],
          [kstate("s0", ["a", "b"], [], [pr("a", "b")], [pr("pursuit", "b")]),
           kstate("s1", ["a"], [], [], [])],
          [pr("actual", "a")]).

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-62s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

func p  ihf.
p = iprop("possession").

type main o.
main :-
    M = trial,
    ihl_problems(M, Ps), printf("  %-62s %d\n", [s("problems with the model"), i(length_of(Ps))]),

    print("Intuitionistic: what is not yet established is not yet false\n"),
    yes_no("s0, a: possession or not possession", isat(M, "s0", "a", ior(p, ineg(p)))),
    yes_no("s1, a: possession or not possession", isat(M, "s1", "a", ior(p, ineg(p)))),
    yes_no("s0, a: not not possession", isat(M, "s0", "a", ineg(ineg(p)))),
    yes_no("s0, a: not not possession -> possession", isat(M, "s0", "a", iimp(ineg(ineg(p)), p))),
    yes_no("valid: possession -> not not possession", ihl_valid(M, iimp(p, ineg(ineg(p))))),
    yes_no("persistent: possession or not possession", persistent(M, ior(p, ineg(p)))),
    yes_no("persistent: box pursuit", persistent(M, ibox(iprop("pursuit")))),

    print("Modal operators\n"),
    yes_no("s0, a: box pursuit (every account, now and later)", isat(M, "s0", "a", ibox(iprop("pursuit")))),
    yes_no("s0, a: diamond possession", isat(M, "s0", "a", idia(p))),
    yes_no("s1, a: diamond possession", isat(M, "s1", "a", idia(p))),

    print("Nominals and @\n"),
    yes_no("valid: @actual actual", ihl_valid(M, iat("actual", inom("actual")))),
    yes_no("s0: @actual possession", forces(M, "s0", iat("actual", p))),
    yes_no("s1: @actual possession", forces(M, "s1", iat("actual", p))),
    yes_no("s0, c is account_b  (c is not yet known)", isat(M, "s0", "c", inom("account_b"))),
    yes_no("s1, c is account_b  (b ~ c)", isat(M, "s1", "c", inom("account_b"))),
    yes_no("s1, b: @account_b not actual", isat(M, "s1", "b", iat("account_b", ineg(inom("actual"))))),

    print("A structure that is not a model\n"),
    ihl_problems(bad, Bs), forall(member(B, Bs), printf("  %s\n", [s(B)])).

func length_of  list string -> int.
length_of(L) = N :- length(L, N).
