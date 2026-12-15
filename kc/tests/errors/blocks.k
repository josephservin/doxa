-- Errors in agent, system and model blocks, found at compile time
module blocks.

kind fact ::= p | q.

agent a : fact {
    moment one.
    moment one : p.
    method task m.
}

system s : fact {
    norm n1 obliges p under nowhere.
    precedence n1 > ghost.
}

model m {
    state s0 knows w1.
    state s1 extends s9.
    holds p at w2 in s0.
    nominal here = w3.
    formula f : @there(p).
}

type main o.
main.
