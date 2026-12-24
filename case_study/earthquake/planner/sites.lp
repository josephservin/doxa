% the same problem as sites.edoxa: s sites, h steps, one action at a time
site(1..s). kind(search;rescue;treat). time(1..h).
{ do(K,I,T) : kind(K), site(I) } 1 :- time(T).
busy(T) :- do(_,_,T).
:- busy(T+1), not busy(T), time(T).
found(I,T) :- do(search,I,T).   found(I,T+1) :- found(I,T), time(T).
freed(I,T) :- do(rescue,I,T).   freed(I,T+1) :- freed(I,T), time(T).
treated(I,T) :- do(treat,I,T).  treated(I,T+1) :- treated(I,T), time(T).
:- do(search,I,T), found(I,T-1).
:- do(rescue,I,T), not found(I,T-1).   :- do(rescue,I,T), freed(I,T-1).
:- do(treat,I,T),  not freed(I,T-1).   :- do(treat,I,T),  treated(I,T-1).
late(I) :- do(rescue,I,T), not do(treat,I,T+1), not do(treat,I,T+2).
#maximize { 10+(I*7)\11@2,I : treated(I,h) ; -6@2,late,I : late(I) }.
#minimize { 1@1,T : busy(T) }.
