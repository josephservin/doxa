-- Model syntax: a model of intuitionistic hybrid logic (module ihl), the
-- trial of chapter 11. States of knowledge extend one another, so the model
-- grows monotonically by construction; formulas use box, dia, @, nominals
-- and the operator Q (single).
module model_test.
accumulate lists.

model trial {
    state s0 knows a, b.                  -- before the evidence: accounts a and b
    state s1 extends s0 knows c.          -- after it: a third account c
    a sees a, a sees b in s0.
    a sees c in s1.
    same b, c in s1.                      -- c turns out to be b
    holds pursuit at a, b in s0.
    holds pursuit at c in s1.
    holds possession at a in s1.
    nominal actual = a, account_b = b.

    formula lem        : possession or not possession.
    formula dne        : not not possession implies possession.
    formula dni        : possession implies not not possession.
    formula box_pursuit : box pursuit.
    formula dia_possession : dia possession.
    formula at_actual  : @actual(possession).
    formula self       : @actual(actual).
    formula is_b       : account_b.
    formula b_not_actual : @account_b(not actual).
    formula q_possession : single possession.
    formula q_pursuit  : single pursuit.
    formula q_actual   : single possession implies @actual(possession).
}

type at_point  string -> string -> string -> o.
at_point(F, S, D) :-
    trial(M), once(trial_formula(F, A)),
    printf("  %-16s at %s, %s   %s\n", [s(F), s(S), s(D), s(if (isat(M, S, D, A)) then "yes" else "no")]).

type everywhere  string -> o.
everywhere(F) :-
    trial(M), once(trial_formula(F, A)),
    printf("  %-16s valid       %s\n", [s(F), s(if (ihl_valid(M, A)) then "yes" else "no")]).

type main o.
main :-
    trial(M), ihl_problems(M, Ps), length(Ps, N),
    printf("  problems with the model: %d\n", [i(N)]),
    at_point("lem", "s0", "a"), at_point("lem", "s1", "a"),
    at_point("dne", "s0", "a"), everywhere("dni"),
    at_point("box_pursuit", "s0", "a"),
    at_point("dia_possession", "s0", "a"), at_point("dia_possession", "s1", "a"),
    at_point("at_actual", "s0", "b"), at_point("at_actual", "s1", "b"),
    everywhere("self"),
    at_point("is_b", "s0", "c"), at_point("is_b", "s1", "c"),
    at_point("b_not_actual", "s1", "b"),
    at_point("q_possession", "s0", "a"), at_point("q_possession", "s1", "a"),
    at_point("q_pursuit", "s1", "a"),
    everywhere("q_actual").
