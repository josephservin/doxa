module conference.
accumulate lists, ihl.

kind fact ::= malice | ownership.

-- messages between the court and the judges, and between judges
kind msg ::= confer (channel msg) (channel string)   -- talk to this colleague, then say done
           | argue fact real (channel string)         -- a colleague's view on a fact
           | report (channel (agent fact)).

template judge : fact receives msg {
    action findPlaintiff post ownership.
    action findDefendant post not ownership.
    desire forPlaintiff when ownership.
    desire forDefendant when not ownership.
    -- tell a colleague my view on malice, directly, on its own inbox
    on(confer(Peer, Done), K, K) :-
        world K W, cert W malice C,
        nu ack\ (Peer ! argue malice C ack, ack ? _), Done ! "done".
    -- persuasion rule: a judge with no view (certainty 0) adopts a colleague's view,
    -- and reconsiders its intention
    on(argue(P, C, Ack), K, K2) :-
        world K W, cert W P C0,
        ( C0 = 0.0, not (C = 0.0) ->
            set_belief W P C W1, with_world K W1 K1,
            ( C > 0.0 -> drop "forDefendant" K1 K1b, commit_to "forPlaintiff" ["findPlaintiff"] K1b K2
            ; K2 = K1 )
        ; K2 = K ),
        Ack ! "heard".
    on(report(R), K, K) :- R ! K.
}

agent trollope : fact uses judge { believe malice. }
agent livingston : fact uses judge {
    unknown malice.
    intend forDefendant by [findDefendant].
}

type show  string -> agent fact -> o.
show Who K :-
    world K W, cert W malice C, intentions K Is,
    printf "  %s: certainty of malice %s, intentions %s\n"
        [s Who, s (real_to_string C), s (term_to_string Is)].

type commit_to  string -> list string -> agent fact -> agent fact -> o.
commit_to D P K K1 :- intend D P K K1.

type with_world  agent fact -> list (belief fact) -> agent fact -> o.
with_world (agent N _ A D V O I) W (agent N W A D V O I).

type main o.
main :-
    nu it\ nu il\ (
        trollope_start it, livingston_start il,
        nu r\ (il ! report r, r ? L0), show "livingston before" L0,
        -- the conference: the court gives trollope livingston's inbox (name passing);
        -- trollope then talks to livingston directly
        nu d\ (it ! confer il d, d ? _),
        nu r\ (il ! report r, r ? L1), show "livingston after " L1),
    -- the same exchange in the IHL model: livingston comes to know malice
    Worlds = ["w_malice", "w_innocent"],
    Val = [pr "malice" "w_malice", pr "not_malice" "w_innocent"],
    Obs = [pr "trollope" ["malice"], pr "livingston" []],
    comm_ihl_model "before" Worlds [] Val Obs [comm_step "conference" "trollope" "livingston" "malice"]
                   [pr "actual" "w_malice"] M,
    ihl_problems M Ps, length Ps NP,
    printf "  IHL model: %d problems\n" [i NP],
    forall (member S ["before", "conference"])
        (if (isat M S "w_malice" (iknow "livingston" (iprop "malice")))
         then printf "  at %s: K_livingston malice = yes\n" [s S]
         else printf "  at %s: K_livingston malice = no\n" [s S]).
