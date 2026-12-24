% The mission of 2017 for clingo, to compare it with the planner of Edoxa (schedules).
% The facts come from mission_facts.edoxa; compare.sh runs both.
%   clingo mission2017.lp FACTS                 the best utility
%   clingo mission2017.lp FACTS -c ties=1       and of equal ones the plan that ends first, with
%                                               the fewest actions, as Edoxa does
% The conditions of an action hold when it starts, its effects come when it ends.
#const ties = 0.
#defined past/4. #defined news/3.
time(0..H) :- horizon(H).

% what the teams start, one thing at a time; the past is as it was
{ start(M,A,T) } :- act(M,A,D), time(T), now(N), T >= N, horizon(H), T+D <= H.
end(M,A,T+D) :- start(M,A,T), act(M,A,D), now(N), T >= N.
start(M,A,B) :- past(M,A,B,_).
end(M,A,E)   :- past(M,A,_,E).
:- start(M,A,T), now(N), T < N, not past(M,A,T,_).

on(M,A,T) :- start(M,A,T).
on(M,A,T) :- on(M,A,T-1), not end(M,A,T), time(T).
:- start(M,A,T), on(M,A,T-1), not end(M,A,T).
:- time(T), act(M,_,_), 2 { on(M,A,T) }.

% actions of different teams that conflict do not overlap (Definition 6 of Shams et al.)
says(M,A,P,V) :- pre(M,A,P,V).
says(M,A,P,V) :- post(M,A,P,V).
conflict(M,A,N,B) :- says(M,A,P,V), says(N,B,P,-V), M < N.
:- conflict(M,A,N,B), on(M,A,T), on(N,B,T).

% the facts
true(P,0) :- init(P,1), not news(0,P,-1).
true(P,T) :- post(M,A,P,1), end(M,A,T), not news(T,P,-1).
true(P,T) :- news(T,P,1).
gone(P,T) :- post(M,A,P,-1), end(M,A,T).
gone(P,T) :- news(T,P,-1).
true(P,T) :- true(P,T-1), not gone(P,T), time(T).
:- start(M,A,T), now(N), T >= N, pre(M,A,P,1),  not true(P,T).
:- start(M,A,T), now(N), T >= N, pre(M,A,P,-1), true(P,T).

% the norms: after each end of A, to start B within L. What is not done in time costs C
instance(I,0) :- norm(I,"",_,_,_).
instance(I,E) :- norm(I,A,_,_,_), end(_,A,E).
met(I,E) :- instance(I,E), norm(I,_,B,L,_), start(_,B,T), E <= T, T < E+L.
broken(I,E) :- instance(I,E), not met(I,E).

% the desires, worth what they are worth when first reached: each step without it loses something
had(D,T) :- desire(D,P,_), true(P,T).
had(D,T) :- had(D,T-1), time(T).
:- horizon(H), not had(D,H) : desire(D,_,_).
gain(D,T,X-Y) :- worth(D,T,X), worth(D,T+1,Y), X > Y.
gain(D,H,X) :- horizon(H), worth(D,H,X).
#minimize { X@3,D,T : gain(D,T,X), not had(D,T) ; C@3,I,E : broken(I,E), norm(I,_,_,_,C) }.

% ties
busy(T) :- end(_,_,T).
busy(T) :- busy(T+1), time(T).
#minimize { 1@2,T : busy(T), T > 0, ties = 1 ; 1@1,M,A,T : start(M,A,T), ties = 1 }.

most(S) :- S = #sum { X,D : worth(D,0,X) }.   % utility = most - cost
#show start/3. #show end/3. #show most/1.
