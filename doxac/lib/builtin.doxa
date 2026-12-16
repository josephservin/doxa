-- builtin: the kinds, constants and predicates every K module sees.
module builtin.

-- ---------------------------------------------------------------------------
-- Kinds

kind int, real, string, char  type.
kind list     type -> type.
kind pair     type -> type -> type.
kind channel  type -> type.        -- a pi-calculus name carrying values of type A
kind poly     type.                -- an argument of printf / format

type nil   list A.
type ::    A -> list A -> list A.
type pr    A -> B -> pair A B.
type s     string -> poly.
type i     int -> poly.
type r     real -> poly.

-- ---------------------------------------------------------------------------
-- Arithmetic (functions are evaluated where they occur: X is Y + 1)

foreign "k_int_add"   +    : int -> int -> int.
foreign "k_int_sub"   -    : int -> int -> int.
foreign "k_int_mul"   *    : int -> int -> int.
foreign "k_int_div"   div  : int -> int -> int.
foreign "k_int_mod"   mod  : int -> int -> int.
foreign "k_int_neg"   ~    : int -> int.
foreign "k_int_neg"   -    : int -> int.
foreign "k_int_abs"   abs  : int -> int.
foreign "k_int_min"   min  : int -> int -> int.
foreign "k_int_max"   max  : int -> int -> int.
foreign "k_int_pow"   ^    : int -> int -> int.

foreign "k_float_add" +    : real -> real -> real.
foreign "k_float_sub" -    : real -> real -> real.
foreign "k_float_mul" *    : real -> real -> real.
foreign "k_float_div" /    : real -> real -> real.
foreign "k_float_neg" ~    : real -> real.
foreign "k_float_neg" -    : real -> real.
foreign "k_float_abs" abs  : real -> real.
foreign "k_float_min" min  : real -> real -> real.
foreign "k_float_max" max  : real -> real -> real.
foreign "k_float_sqrt" sqrt : real -> real.

foreign "k_int_to_float"  int_to_real : int -> real.
foreign "k_float_truncate" truncate   : real -> int.
foreign "k_float_round"   round       : real -> int.
foreign "k_float_floor"   floor       : real -> int.
foreign "k_float_ceiling" ceiling     : real -> int.

foreign "k_int_lt"   <   semidet : int -> int -> o.
foreign "k_int_gt"   >   semidet : int -> int -> o.
foreign "k_int_le"   =<  semidet : int -> int -> o.
foreign "k_int_ge"   >=  semidet : int -> int -> o.
foreign "k_float_lt" <   semidet : real -> real -> o.
foreign "k_float_gt" >   semidet : real -> real -> o.
foreign "k_float_le" =<  semidet : real -> real -> o.
foreign "k_float_ge" >=  semidet : real -> real -> o.
foreign "k_str_lt"   <   semidet : string -> string -> o.

-- ---------------------------------------------------------------------------
-- Strings

foreign "k_str_append"     ^             : string -> string -> string.
foreign "k_str_length"     size          : string -> int.
foreign "k_int_to_string"  int_to_string : int -> string.
foreign "k_float_to_string" real_to_string : real -> string.
foreign "k_term_to_string" term_to_string : A -> string.
foreign "k_str_join"       join          : string -> list string -> string.
foreign "k_str_append_list" concat       : list string -> string.
foreign "k_str_pad_right"  pad_right     : string -> int -> string.
foreign "k_str_pad_left"   pad_left      : string -> int -> string.
foreign "k_str_format"     format        : string -> list poly -> string.
foreign "k_str_to_int"     string_to_int (in, out) semidet : string -> int -> o.
foreign "k_str_to_float"   string_to_real (in, out) semidet : string -> real -> o.

-- ---------------------------------------------------------------------------
-- Output

-- print X: a string as it is, any other term in K syntax
foreign "k_io_print"        print   : A -> o.
-- write X: X in K syntax (strings quoted)
foreign "k_io_write"        write   : A -> o.
foreign "k_io_nl"           nl      : o.
foreign "k_io_format"       printf  : string -> list poly -> o.
foreign "k_io_flush"        flush   : o.

-- error Msg: stop the program with a message
foreign "k_error"           error   : string -> o.

-- ---------------------------------------------------------------------------
-- All solutions, sorting

-- solutions P L: L is the sorted list (without duplicates) of the X with P X
foreign "k_solutions" solutions (in, out) : (A -> o) -> list A -> o.
-- findall P L: every solution, in the order found
foreign "k_unsorted_solutions" findall (in, out) : (A -> o) -> list A -> o.
foreign "k_list_sort" sort (in, out) : list A -> list A -> o.
foreign "k_list_sort_and_remove_dups" sort_unique (in, out) : list A -> list A -> o.

-- ---------------------------------------------------------------------------
-- Processes (the pi-calculus layer; see kgrammar.md §5)
--
--   nu x\ P      a new channel        C ! V    send        C ? X   receive
--   P | Q        parallel              P + Q    choice       spawn P
--   bang (C ? X, P)  replicated input  stop     the inert process

foreign "k_new_channel" new_channel (out) : channel A -> o.
foreign "k_spawn"       spawn : o -> o.
foreign "k_stop"        stop : o.
foreign "k_channel_id"  channel_id : channel A -> int.

-- replicate C P: a server running P X for every X received on C
type replicate  channel A -> (A -> o) -> o.
type serve      channel A -> (A -> o) -> o.
replicate C P :- spawn (serve C P).
serve C P :- C ? X, spawn (P X), serve C P.
