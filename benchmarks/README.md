# Benchmarks

`./run.sh` times the same programs in Edoxa, Mercury, SICStus Prolog, SWI-Prolog
and ELPI, and checks that the answers are equal. Systems that are not installed
are left out; `./run.sh nrev queens` runs only these two. The results are in the
technical report, section 5.5.

| Program | Measures | Files |
|---|---|---|
| `fib` | calls and arithmetic | all |
| `nrev` | building lists | all |
| `qsort` | comparing and building lists | all |
| `queens` | backtracking | all |
| `tree` | terms with several arguments | all |
| `deriv` | taking terms apart | all |
| `norm`, `typing` | λ-terms, `pi` and `=>` | Edoxa and ELPI only |

`x.edoxa` is Edoxa, `x_m.m` Mercury, `x.elpi` ELPI, and `x.pl` both Prologs. Each
round of a program works on other data, since an optimiser (Mercury's does) may
otherwise compute the result only once.

SICStus needs a licence; with `sicstus` in the `PATH` the script includes it.
