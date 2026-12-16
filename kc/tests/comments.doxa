-- Comments: '--' to the end of the line (two or more dashes not followed by
-- another symbol character), and /* ... */.
module comments.
accumulate lists.

------------------------------------------------------------------------------
-- A line of dashes is a comment too
------------------------------------------------------------------------------

kind word ::= a | b.               -- a comment after a declaration

/* a block comment
   over several lines */

type ab  list word -> list word -> o.
ab --> [a], ab.                    -- '-->' is a DCG rule, not a comment
ab --> [b].

type main o.
main :-
    X is 5 - 3,                    -- a single '-' is subtraction
    Y is 7 - -2,                   -- '- -2' (with a space) is not a comment
    print(" -- inside a string, not a comment\n"),
    printf("%d %d\n", [i(X), i(Y)]),   -- '%' only in strings, for printf
    (phrase(ab, [a, a, b]) -> print("ab accepts [a, a, b]\n") ; true).--end
