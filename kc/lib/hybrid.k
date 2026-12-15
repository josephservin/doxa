-- hybrid: nominals, the satisfaction operator @ and time, over the mental
-- states of an agent.
--
-- After the chapter "Towards a Formal Language in Law" (Vidal-López et al.,
-- 2023, pp. 80-81 and 84): hybrid logic adds nominals, propositions true at
-- exactly one world, and @a φ, "φ is true at the world a names". Read as
-- moments, nominals give statements such as "at five o'clock the robot is
-- holding the cup", and the belief of agent g at time t, Bel_g^t φ (AGENT-0).
--
-- A timeline is a list of named mental states, earliest first:
--
--   [moment("four", K4), moment("five", K5), ...]
--
-- Its worlds are the moments, and later moments are accessible from earlier
-- ones (the modal operators future and henceforth are ◊ and □ over this
-- order). At a moment, here F evaluates the KARO formula F (module karo) in
-- that moment's mental state.
module hybrid.
accumulate karo.

kind moment P ::= moment string (agent P).
kind history P ::= history string (list (moment P)).   -- an agent's timeline

kind hf P ::= here (kf P)                   -- a KARO formula, at the current moment
            | nom string                    -- the nominal: true at the moment it names only
            | htrue
            | hnot (hf P)
            | hand (hf P) (hf P)
            | hor (hf P) (hf P)
            | himp (hf P) (hf P)
            | sat string (hf P)             -- @a φ
            | future (hf P)                 -- at some later moment (◊)
            | past (hf P)                   -- at some earlier moment
            | henceforth (hf P)             -- at every later moment (□)
            | sofar (hf P).                 -- at every earlier moment

-- hsat(H, I, F): F holds at the I-th moment of the timeline H
type hsat  list (moment P) -> int -> hf P -> o.
hsat(H, I, here(F)) :- nth(I, H, moment(_, K)), karo(K, F).
hsat(H, I, nom(A)) :- nth(I, H, moment(A, _)).
hsat(_, _, htrue).
hsat(H, I, hnot(F)) :- not(hsat(H, I, F)).
hsat(H, I, hand(F, G)) :- hsat(H, I, F), hsat(H, I, G).
hsat(H, I, hor(F, G)) :- once((hsat(H, I, F) ; hsat(H, I, G))).
hsat(H, I, himp(F, G)) :- if (hsat(H, I, F)) then hsat(H, I, G) else true.
hsat(H, _, sat(A, F)) :- once(nth(J, H, moment(A, _))), hsat(H, J, F).
hsat(H, I, future(F)) :- once((nth(J, H, _), J > I, hsat(H, J, F))).
hsat(H, I, past(F)) :- once((nth(J, H, _), J < I, hsat(H, J, F))).
hsat(H, I, henceforth(F)) :- forall((nth(J, H, _), J > I), hsat(H, J, F)).
hsat(H, I, sofar(F)) :- forall((nth(J, H, _), J < I), hsat(H, J, F)).

-- at_moment(H, A, F): F holds at the moment named A (@A F, from anywhere)
type at_moment  list (moment P) -> string -> hf P -> o.
at_moment(H, A, F) :- hsat(H, 1, sat(A, F)).

-- Bel_g^t φ: in the timeline of agent G, at the moment T, G believes F
type bel_at  list (history P) -> string -> string -> kf P -> o.
bel_at(Hs, G, T, F) :- memb(history(G, H), Hs), at_moment(H, T, here(bel(F))).

-- Nominals name exactly one moment: the names of a timeline are distinct
type well_named  list (moment P) -> o.
well_named(H) :-
    map(X\ N\ sigma K\ X = moment(N, K), H, Ns),
    sort_unique(Ns, Us), length(Ns, L), length(Us, L).

-- timeline(Names, States, H): name the states, in order
type timeline  list string -> list (agent P) -> list (moment P) -> o.
timeline([], [], []).
timeline([N | Ns], [K | Ks], [moment(N, K) | H]) :- timeline(Ns, Ks, H).

-- run_timeline(K, Names, Acts, H): start in K and do the KARO actions Acts
-- (module karo: do, revise, ...); the i-th name is the moment before the
-- i-th action, the last name the moment after the last one
type run_timeline  agent P -> list string -> list (act P) -> list (moment P) -> o.
run_timeline(K, [N], [], [moment(N, K)]).
run_timeline(K, [N | Ns], [X | Xs], [moment(N, K) | H]) :-
    once(karo_step(K, X, K1)), run_timeline(K1, Ns, Xs, H).
