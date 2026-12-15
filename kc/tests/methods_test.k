-- Method syntax: the Paris traveller of module bratman, with its methods
-- written in the agent block. The block defines traveller_methods and
-- traveller_mind.
module methods_test.
accumulate lists.

kind fact ::= at_home | at_station | at_airport | in_paris | hotel
            | train_ticket | plane_ticket | train_running | flights_running | tired.

agent traveller : fact {
    believe at_home, train_running, flights_running,
            not at_station, not at_airport, not in_paris, not hotel,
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

    method paris trip           steps book_hotel, journey.
    method journey by_train     steps buy_train_ticket, rail.
    method journey by_plane     steps buy_plane_ticket, taxi_to_airport, flight.
    method rail early pre train_running  steps metro_to_station, train_7am.
    method rail late  pre train_running  steps taxi_to_station, train_9am.
}

func event_text  bevent -> string.
event_text(adopted(D)) = "adopt the intention " ^ D.
event_text(refined(N, Mn)) = "refine " ^ N ^ " by " ^ Mn.
event_text(did(A)) = "do " ^ A.
event_text(reached(D)) = "achieved " ^ D.
event_text(reconsidered(D, N)) = "reconsider the means of " ^ N ^ " (keep " ^ D ^ ")".
event_text(abandoned(D)) = "abandon " ^ D.
event_text(waiting) = "waiting".

type main o.
main :-
    traveller_methods(Ms), length(Ms, N), printf("%d methods\n", [i(N)]),
    traveller_mind(M),
    bratman_run(20, M, _, Es),
    forall(member(E, Es), printf("  %s\n", [s(event_text(E))])).
