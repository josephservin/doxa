-- Cohen and Levesque's intention (module cl) over three runs of the Paris
-- traveller of module bratman: a train strike (the goal persists and is
-- achieved by plane), the flights cancelled as well (the goal persists until
-- it is out of reach), and losing interest (the goal is dropped for no
-- reason: it was never a persistent goal).
module cl_test.
accumulate cl.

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
    desire paris when in_paris, hotel.
    paris promotes culture.
    prefer culture.
}

func methods  list (method fact).
methods = [
    method("paris",   "trip",     [], ["book_hotel", "journey"]),
    method("journey", "by_train", [], ["buy_train_ticket", "rail"]),
    method("journey", "by_plane", [], ["buy_plane_ticket", "taxi_to_airport", "flight"]),
    method("rail",    "early",    [cond(train_running, 1.0)], ["metro_to_station", "train_7am"]),
    method("rail",    "late",     [cond(train_running, 1.0)], ["taxi_to_station", "train_9am"])
].

func paris_f  formula fact.
paris_f = all_of([lit(in_paris, 1.0), lit(hotel, 1.0)]).
func tired_f  formula fact.
tired_f = lit(tired, 1.0).

type yes_no  string -> o -> o.
yes_no(Q, G) :- printf("  %-62s %s\n", [s(Q), s(if (G) then "yes" else "no")]).

type revise  fact -> real -> mind fact -> mind fact -> o.
revise(P, C, M, M1) :-
    self(M, agent(N, W, A, D, V, O, I)), set_belief(W, P, C, W1),
    set_self(agent(N, W1, A, D, V, O, I), M, M1).

-- The agent no longer desires D, and drops its intentions
type lose_interest  string -> mind fact -> mind fact -> o.
lose_interest(D, M, M2) :-
    self(M, agent(N, W, A, Ds, V, O, I)),
    map(X\ Y\ sigma Nm\ sigma C\ sigma S\
            (X = desire(Nm, C, S), Y = desire(Nm, C, (if (Nm = D) then derived else S))),
        Ds, Ds1),
    set_self(agent(N, W, A, Ds1, V, O, I), M, M1), set_plans([], M1, M2).

-- The position of the first point where the agent does A
type when_done  list (tpoint fact) -> string -> int -> o.
when_done(T, A, I) :- once(nth(I, T, tp(_, by(did(A))))).

type main o.
main :-
    traveller(K), M = mind(K, methods, []),

    print("Run 1: a train strike after seven steps\n"),
    cl_record(7, M, P1, M7), revise(train_running, -1.0, M7, M7s), cl_record_all(M7s, P2),
    append(P1, [tp(M7, env("train strike")) | P2], T1),
    length(T1, L1), printf("  (%d points)\n", [i(L1)]),
    yes_no("AGoal paris (at the start)", clsat(T1, 1, cagoal(paris_f))),
    yes_no("PGoal paris", clsat(T1, 1, cpgoal(paris_f))),
    yes_no("Intend paris", clsat(T1, 1, cintend(paris_f))),
    yes_no("G (Intend paris -> Bel not paris)",
           clsat(T1, 1, calways(cimp(cintend(paris_f), cbel(dual(paris_f)))))),
    yes_no("F Bel paris", clsat(T1, 1, cev(cbel(paris_f)))),
    when_done(T1, "book_hotel", H),
    yes_no("Happ book_hotel Bel hotel (where it is done)", clsat(T1, H, chapp("book_hotel", cbel(lit(hotel, 1.0))))),
    yes_no("Happ book_hotel Bel hotel (at the start)", clsat(T1, 1, chapp("book_hotel", cbel(lit(hotel, 1.0))))),
    print("  The expected side effect of the 7am train:\n"),
    yes_no("AGoal tired (realistic preference: it is expected)", clsat(T1, 1, cagoal(tired_f))),
    yes_no("Intend tired (it persists until out of reach)", clsat(T1, 1, cintend(tired_f))),
    yes_no("module bratman: expects tired (7am train chosen)", expects(M7, tired)),
    yes_no("module bratman: intends tired (7am train chosen)", intends_that(M7, tired_f)),
    yes_no("Bel paris (at the end)", clsat(T1, L1, cbel(paris_f))),

    print("Run 2: the flights are cancelled as well\n"),
    revise(flights_running, -1.0, M7s, M7f), cl_record_all(M7f, P3),
    append(P1, [tp(M7, env("train strike, flights cancelled")) | P3], T2),
    length(T2, L2),
    yes_no("Intend paris (at the start)", clsat(T2, 1, cintend(paris_f))),
    yes_no("Bel G not paris (at the end)", clsat(T2, L2, cout_of_reach(paris_f))),
    yes_no("AGoal paris (at the end)", clsat(T2, L2, cagoal(paris_f))),

    print("Run 3: the traveller loses interest after three steps\n"),
    cl_record(3, M, P4, M3), lose_interest("paris", M3, M3x), cl_record_all(M3x, P5),
    append(P4, [tp(M3, env("loses interest")) | P5], T3),
    yes_no("AGoal paris (at the start)", clsat(T3, 1, cagoal(paris_f))),
    yes_no("PGoal paris (dropped, neither achieved nor out of reach)", clsat(T3, 1, cpgoal(paris_f))),
    yes_no("Intend paris", clsat(T3, 1, cintend(paris_f))).
