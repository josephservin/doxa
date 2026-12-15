-- Bratman's theory of intention (module bratman), on the example of Meyer,
-- Broersen & Herzig, "BDI Logics" (2012), section 2: in autumn I intend to go
-- to Paris next spring, and refine that high-level plan as time goes by.
module bratman_test.
accumulate bratman.

kind fact ::= at_home | at_station | at_airport | in_paris | in_spain | hotel
            | train_ticket | plane_ticket | train_running | flights_running | tired.

agent traveller : fact {
    believe at_home, train_running, flights_running,
            not at_station, not at_airport, not in_paris, not in_spain, not hotel,
            not train_ticket, not plane_ticket, not tired.

    action book_hotel        post hotel.
    action buy_train_ticket  post train_ticket.
    action metro_to_station  pre at_home  post at_station, not at_home.
    action taxi_to_station   pre at_home  post at_station, not at_home.
    action train_7am  pre train_ticket, at_station, train_running
                      post in_paris, tired, not at_station.
    action train_9am  pre train_ticket, at_station, train_running
                      post in_paris, not at_station.
    action buy_plane_ticket  pre flights_running  post plane_ticket.
    action taxi_to_airport   post at_airport, not at_home, not at_station.
    action flight     pre plane_ticket, at_airport, flights_running
                      post in_paris, not at_airport.
    action go_spain   pre at_home  post in_spain, not at_home.

    desire paris when in_paris, hotel.
    derived spain when in_spain.          -- not yet a desire: my wife's wish comes later

    paris promotes culture.
    spain promotes family.
    prefer family > culture.
}

-- How tasks are refined (a desire without methods, like spain, is planned)
func methods  list (method fact).
methods = [
    method("paris",   "trip",     [], ["book_hotel", "journey"]),
    method("journey", "by_train", [], ["buy_train_ticket", "rail"]),
    method("journey", "by_plane", [], ["buy_plane_ticket", "taxi_to_airport", "flight"]),
    method("rail",    "early",    [cond(train_running, 1.0)], ["metro_to_station", "train_7am"]),
    method("rail",    "late",     [cond(train_running, 1.0)], ["taxi_to_station", "train_9am"])
].

func event_text  bevent -> string.
event_text(adopted(D)) = "adopt the intention " ^ D.
event_text(refined(N, Mn)) = "refine " ^ N ^ " by " ^ Mn.
event_text(did(A)) = "do " ^ A.
event_text(reached(D)) = "achieved " ^ D ^ ": drop the intention".
event_text(reconsidered(D, N)) = "reconsider the means of " ^ N ^ " (keep " ^ D ^ ")".
event_text(abandoned(D)) = "abandon " ^ D ^ ": believed impossible".
event_text(waiting) = "no intention, no admissible option".

func plans_text  mind fact -> string.
plans_text(M) = S :-
    plans_of(M, Bs), map(B\ X\ sigma D\ sigma T\ (B = bint(D, T), X = show_task(T)), Bs, Xs),
    S = (if (Xs = []) then "-" else join("; ", Xs)).

type steps  int -> mind fact -> mind fact -> o.
steps(N, M, M1) :-
    ( N =< 0 -> M1 = M
    ; bratman_step(M, M0, E),
      printf("  %-46s %s\n", [s(event_text(E)), s(plans_text(M0))]),
      steps(N - 1, M0, M1) ).

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-58s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

type revise  fact -> real -> mind fact -> mind fact -> o.
revise(P, C, M, M1) :-
    self(M, agent(N, W, A, D, V, O, I)), set_belief(W, P, C, W1),
    set_self(agent(N, W1, A, D, V, O, I), M, M1).

type main o.
main :-
    traveller(K), M = mind(K, methods, []),

    print("Autumn: the intention is formed and refined as time goes by\n"),
    steps(2, M, Ma),

    print("My wife wishes to spend the spring holidays in Spain:\n"),
    self(Ma, K1), adopt("spain", K1, K2), set_self(K2, Ma, Mb),
    printf("  %-58s %d > %d\n", [s("spain is worth more than paris (family > culture)"),
                                 i(worth(K2, "spain")), i(worth(K2, "paris"))]),
    set_plans([], Mb, Free),
    yes_no("spain would be admissible without other intentions", admissible(Free, "spain")),
    yes_no("spain is admissible given paris (filter of admissibility)", admissible(Mb, "spain")),
    yes_no("paris is still intended (inertia)", intended(Mb, "paris")),
    steps(5, Mb, M2),

    print("Intentions are not closed under expected side effects (the dentist):\n"),
    yes_no("intends to be in Paris with a hotel", intends_that(M2, all_of([lit(in_paris, 1.0), lit(hotel, 1.0)]))),
    yes_no("expects to be tired (the 7am train)", expects(M2, tired)),
    yes_no("intends to be tired", intends_that(M2, lit(tired, 1.0))),

    print("A train strike: the means are reconsidered, the end is kept\n"),
    revise(train_running, -1.0, M2, M3),
    yes_no("intends the means rail (before)", intends_means(M3, "rail")),
    steps(1, M3, M4),
    yes_no("intends the means rail (instrumental to by_train)", intends_means(M4, "rail")),
    yes_no("still intends paris", intended(M4, "paris")),
    steps(6, M4, _),

    print("Again, but the flights are cancelled as well:\n"),
    steps(7, M, N1),
    revise(train_running, -1.0, N1, N2), revise(flights_running, -1.0, N2, N3),
    steps(2, N3, _).
