-- KARO (module karo): ability, opportunity, practical possibility, goals,
-- possible intention, and the commit / uncommit actions, checked on a
-- coffee robot against instances of Prop. 3.7 of Meyer, Broersen & Herzig,
-- "BDI Logics" (2012).
module karo_test.
accumulate karo.

kind fact ::= at_office | at_kitchen | door_open | coffee | served.

agent robot : fact {
    believe at_office, not at_kitchen, not door_open, not coffee, not served.

    action open_door  post door_open.
    action to_kitchen pre door_open  post at_kitchen, not at_office.
    action to_office  pre door_open  post at_office, not at_kitchen.
    action brew       pre at_kitchen  post coffee.
    action serve      pre coffee, at_office  post served, not coffee.

    desire coffee_served when served.
    desire teleport      when at_office, at_kitchen.   -- no plan reaches it

    coffee_served promotes service.
    prefer service.
}

type check  string -> agent fact -> kf fact -> o.
check(Name, K, F) :-
    printf("  %-58s %s\n", [s(Name), s(if (karo(K, F)) then "yes" else "no")]).

func served_f  formula fact.
served_f = lit(served, 1.0).

func teleport_f  formula fact.
teleport_f = all_of([lit(at_office, 1.0), lit(at_kitchen, 1.0)]).

func coffee_plan  list string.
coffee_plan = ["open_door", "to_kitchen", "brew", "to_office", "serve"].

type main o.
main :-
    robot(K),
    Pl = coffee_plan, A = plan_act(Pl),

    print("Ability and opportunity:\n"),
    check("A brew", K, able(do("brew"))),
    check("O brew  (not in the kitchen)", K, opp(do("brew"))),
    check("O open_door", K, opp(do("open_door"))),
    check("A fly  (not an action of the robot)", K, able(do("fly"))),

    print("Prop. 3.7.2, deterministic actions: <a>phi -> [a]phi\n"),
    check("<open_door> door_open -> [open_door] door_open", K,
          kimp(dia(do("open_door"), obj(lit(door_open, 1.0))),
               box(do("open_door"), obj(lit(door_open, 1.0))))),

    print("Prop. 3.7.7: O(a;b) <-> <a>O b\n"),
    check("O(open_door; to_kitchen)", K, opp(seq(do("open_door"), do("to_kitchen")))),
    check("<open_door> O to_kitchen", K, dia(do("open_door"), opp(do("to_kitchen")))),
    check("O(to_kitchen; brew)", K, opp(seq(do("to_kitchen"), do("brew")))),
    check("<to_kitchen> O brew", K, dia(do("to_kitchen"), opp(do("brew")))),

    print("Iteration:\n"),
    check("<(open_door + to_kitchen)*> at_kitchen", K,
          dia(star(alt(do("open_door"), do("to_kitchen"))), obj(lit(at_kitchen, 1.0)))),
    check("[(open_door + to_kitchen)*] not served", K,
          box(star(alt(do("open_door"), do("to_kitchen"))), knot(obj(served_f)))),

    print("Realisability, goals and possible intention:\n"),
    check("realisable served", K, realis(served_f)),
    check("realisable teleport", K, realis(teleport_f)),
    check("G served", K, goal(served_f)),
    check("G teleport", K, goal(teleport_f)),
    check("Can(coffee plan, served)", K, can(A, obj(served_f))),
    check("I(coffee plan, served)", K, pint(A, served_f)),
    check("I(open_door, served)  (does not reach the goal)", K, pint(do("open_door"), served_f)),
    print("Prop. 3.7.9: I(a, phi) -> K<a>phi\n"),
    check("I(coffee plan, served) -> K<coffee plan> served", K,
          kimp(pint(A, served_f), know(dia(A, obj(served_f))))),

    print("Prop. 3.7.10: I(a, phi) -> <commit a> Com(a)\n"),
    check("<commit coffee plan> Com(coffee plan)", K, dia(commit(Pl), com(Pl))),
    check("O commit [open_door]  (intended for no goal)", K, opp(commit(["open_door"]))),

    once(karo_step(K, commit(Pl), K1)),
    print("After committing to the coffee plan:\n"),
    check("Com(coffee plan)", K1, com(Pl)),
    print("Prop. 3.7.11: I(a, phi) -> not A uncommit a\n"),
    check("A uncommit coffee plan", K1, able(uncommit(Pl))),
    print("Prop. 3.7.12: Com(a) -> <uncommit a> not Com(a)\n"),
    check("<uncommit coffee plan> not Com(coffee plan)", K1, dia(uncommit(Pl), knot(com(Pl)))),
    print("Prop. 3.7.15: Com(a1; a2) -> Com(a1) and K[a1] Com(a2)\n"),
    check("Com(open_door)", K1, com(["open_door"])),
    check("K[open_door] Com(to_kitchen; brew; to_office; serve)", K1,
          know(box(do("open_door"), com(["to_kitchen", "brew", "to_office", "serve"])))),

    once(karo_step(K1, seq(do("open_door"), seq(do("to_kitchen"), revise(at_kitchen, -1.0))), K2)),
    Rest = ["brew", "to_office", "serve"],
    print("After open_door, to_kitchen, and the robot is carried out of the kitchen:\n"),
    check("Com(brew; to_office; serve)", K2, com(Rest)),
    check("Can(brew; to_office; serve, true)", K2, can(plan_act(Rest), ktrue)),
    print("Prop. 3.7.13: Com(a) and not Can(a, true) -> Can(uncommit a, not Com(a))\n"),
    check("Can(uncommit rest, not Com(rest))", K2, can(uncommit(Rest), knot(com(Rest)))),
    check("G served  (still realisable by another plan)", K2, goal(served_f)).
