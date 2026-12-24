---
# ===================================================================
# Findings notebook: Edoxa Language Fundamentals — Kelsenian Normative
# Systems, Birelational IHL, BDI Practical Reasoning, and Topos
# Semantics in edoxac (../edoxalang).
# Dated and append-only; correct with *(Amended YYYY-MM-DD: ...)* notes.
# Build: pandoc __edoxa_fundamentals.md -f markdown+tex_math_single_backslash \
#          --citeproc --top-level-division=chapter \
#          --lua-filter=findings_links.lua --pdf-engine=xelatex \
#          -o __edoxa_fundamentals.pdf
# ===================================================================
title: "Findings on Edoxa Language Fundamentals: Kelsenian Normative Systems, Birelational IHL Models, BDI Agents, and Topos Semantics"
author: "Joseph Servin"
date: "Started 2026-12-13"
documentclass: amsbook
classoption:
  - oneside
fontsize: 12pt
colorlinks: true
hyperrefoptions:
  - pdfpagemode=UseNone
numbersections: true
secnumdepth: 3
toc: true
toc-depth: 1
top-level-division: chapter
bibliography:
  - refs.bib
link-citations: true

# --- Configuration read by findings_links.lua --------------------------
workstreams:
  - tag: K
    name: K
    description: "Kelsenian normative systems, validity chains, precedence, and OS1 deontic operators"
  - tag: I
    name: I
    description: "Intuitionistic Hybrid Logic (IHL), birelational Kripke semantics, and model checking"
  - tag: D
    name: D
    description: "Multi-agent doxastic-epistemic plausibility logic, dynamic belief revision, and FIPA sincerity"
  - tag: B
    name: B
    description: "BDI practical reasoning (Atkinson, KARO, Cohen--Levesque, Bratman) and pi-calculus"
  - tag: T
    name: T
    description: "Topos, sheaf, Kripke--Joyal, and rigid-kind ontology semantics"
  - tag: C
    name: C
    description: "Compiler lowering, verification suites, and checked runs"
  - tag: L
    name: L
    description: "Literature audit and comparison with Towards a Formal Language in Law"
index-note: "the Edoxa language reference (edoxagrammar.md) and ANALYSIS.md"

header-includes:
  - \usepackage{microtype}
  - \usepackage{newunicodechar}
  - \AtBeginDocument{\newunicodechar{′}{\ensuremath{{}^{\prime}}}}
  - \usepackage{amsmath,amssymb,amsthm,booktabs,array,longtable}
  - \allowdisplaybreaks
  - \tolerance=1000
  - \emergencystretch=3em
  - \let\origtexttt\texttt
  - \renewcommand{\texttt}[1]{{\def\_{\textunderscore\allowbreak}\origtexttt{#1}}}
  - \newtheorem{theorem}{Theorem}[section]
  - \newtheorem{proposition}[theorem]{Proposition}
  - \newtheorem{lemma}[theorem]{Lemma}
  - \newtheorem{claim}[theorem]{Claim}
  - \newtheorem{corollary}[theorem]{Corollary}
  - \newtheorem{conjecture}[theorem]{Conjecture}
  - \theoremstyle{definition}
  - \newtheorem{definition}[theorem]{Definition}
  - \theoremstyle{remark}
  - \newtheorem{remark}[theorem]{Remark}
  - \newtheorem{observation}[theorem]{Observation}
  - \usepackage[left=1.3in,right=1.0in,top=1.0in,bottom=1.0in]{geometry}
  - \usepackage{etoc}
  - |
    \makeatletter
    \newcounter{nbapp}
    \AtBeginDocument{%
      \def\shorttitle{Edoxa Fundamentals}%
      \gdef\@shortchap{\shorttitle}%
      \renewcommand{\chaptermark}[1]{%
        \ifx\@secnumber\@empty \gdef\@shortchap{#1}%
        \else\ifnum\value{nbapp}>0 \gdef\@shortchap{App. \thechapter: #1}%
        \else \gdef\@shortchap{Ch. \thechapter: #1}\fi\fi
        \markboth{\@shortchap}{\@shortchap}}%
      \renewcommand{\sectionmark}[1]{%
        \markright{\@shortchap, \thesection.~#1}}%
      \markboth{\shorttitle}{\shorttitle}%
    }
    \makeatother
  - |
    \makeatletter
    \def\@makechapterhead#1{%
      \vspace*{2\baselineskip}%
      {\parindent\z@ \raggedright \normalfont\Large\bfseries
        \ifnum\c@secnumdepth>\m@ne
          \llap{\makebox[1.5cm][l]{\thechapter}}%
        \fi
        #1\par\nobreak
        \vskip 1.5\baselineskip
      }}
    \def\@makeschapterhead#1{%
      \vspace*{2\baselineskip}%
      {\parindent\z@ \raggedright \normalfont\Large\bfseries
        #1\par\nobreak
        \vskip 1.5\baselineskip
      }}
    \renewcommand{\thesection}{\thechapter.\arabic{section}}
    \renewcommand{\@seccntformat}[1]{\llap{\makebox[1.5cm][l]{\csname the#1\endcsname}}}
    \renewcommand{\section}{\@startsection{section}{1}{0pt}{2.0ex plus 0.5ex minus 0.2ex}{1.0ex plus 0.2ex}{\normalfont\large\bfseries}}
    \renewcommand{\subsection}{\@startsection{subsection}{2}{0pt}{1.5ex plus 0.4ex minus 0.2ex}{0.6ex plus 0.2ex}{\normalfont\normalsize\bfseries}}
    \renewcommand{\subsubsection}{\@startsection{subsubsection}{3}{0pt}{1.2ex plus 0.3ex minus 0.2ex}{0.4ex plus 0.1ex}{\normalfont\normalsize\itshape}}
    \makeatother
  - |
    \makeatletter
    \def\amsfix@mr#1#2#3{\markboth{#1}{#3}}
    \def\markright#1{\protected@edef\amsfix@arg{#1}%
      \edef\amsfix@tmp{\noexpand\amsfix@mr\unexpanded\expandafter{\@themark}%
        {\unexpanded\expandafter{\amsfix@arg}}}\amsfix@tmp}
    \makeatother
  - \renewcommand{\thetable}{\thechapter.\arabic{table}}
  - \etocsettocstyle{\noindent{\Large\bfseries Contents}\par\vspace{1ex}}{}
---

# Findings {short="Findings"}

```{=latex}
\setcounter{secnumdepth}{1}\renewcommand{\thesection}{F\arabic{section}}
```

This notebook documents the formal architecture and semantic foundations of the **Edoxa language** (`edoxac`, `edoxac/lib/*.edoxa`), focusing on how Edoxa implements the theoretical programme of *Towards a Formal Language in Law* [@VidalLopez2023] (`TFLL`, chapter 4, pp. 77--92). Specifically, it records the exact realization of the Kelsenian normative system as a birelational Intuitionistic Hybrid Logic (IHL) model $\mathcal{K} = \langle (N,<), \{D,\varnothing, R_n^{\mathfrak{a},\mathfrak{g}},\nu\}_{n\in N}\rangle$, the compiler lowering from `system`, `agent`, and `model` blocks, and the companion BDI/temporal modal libraries (`agents.edoxa`, `karo.edoxa`, `bratman.edoxa`, `cl.edoxa`, `hybrid.edoxa`).

Every `[checked]` claim below records what was compiled with `edoxac/build/edoxac`, linked against `edoxac/build/libedoxart.a`, and verified against `edoxac/tests/expected/*.out` (`kelsen_test.edoxa`, `ihl_test.edoxa`, `kmodel_test.edoxa`, `norms_test.edoxa`, `model_test.edoxa`, `multiagent_ihl_test.edoxa`).


## Full component-by-component realization of TFLL in Edoxa — 2026-12-13 {serves="L K I B T C" short="TFLL Realization in Edoxa"}

`\begin{claim}[checked]`{=latex} The Edoxa compiler (`edoxac/src/`) and standard library (`edoxac/lib/*.edoxa`) implement the complete semantic and operational stack proposed in *Towards a Formal Language in Law* [@VidalLopez2023], filling all eight engineering gaps identified in `ANALYSIS.md` (concrete syntax, BDI reasoning cycle, Goal/Intention operators, action preconditions/effects, norm conflict resolution, $\pi$-calculus communication, decidable hereditary Harrop execution, and finite IHL/Heyting model checking).
`\end{claim}`{=latex}

**Method** (`ANALYSIS.md`, `edoxagrammar.md`, `edoxac/lib/*.edoxa`, `edoxac/tests/*.edoxa`). Audited all 15 formal elements of @VidalLopez2023 against `edoxac/lib/` modules and verified live compilation and execution of `kelsen_test.edoxa`, `ihl_test.edoxa`, `kmodel_test.edoxa`, `norms_test.edoxa`, and `model_test.edoxa`.

```{=latex}
{\small
\begin{longtable}{@{}>{\raggedright\arraybackslash}p{0.27\linewidth}>{\raggedright\arraybackslash}p{0.29\linewidth}>{\raggedright\arraybackslash}p{0.38\linewidth}@{}}
\caption{Complete realization of \textit{Towards a Formal Language in Law} (Vidal-L\'opez et al., 2023) in Edoxa.}\\
\toprule
\textbf{TFLL Element (pp.~80--88)} & \textbf{Edoxa Implementation} & \textbf{Realization Status \& Semantics} \\
\midrule
\endhead
Many-sorted FO language; geometric axioms $\forall(\phi\to\psi)$ & \texttt{kind}, \texttt{type}, hereditary Harrop clauses (\texttt{edoxac}) & \textbf{Realized.} Higher-order $\lambda$Prolog (Miller \& Nadathur 2012) compiled via LLVM; geometric Horn fragment executable by resolution. \\
Kelsen Principles (I)--(III) & \texttt{edoxac/lib/kelsen.edoxa}; \texttt{system}/\texttt{agent} blocks & \textbf{Realized.} Norms as individuals (\texttt{norm}), reflexive-transitive \texttt{precedes}, cross-system \texttt{connections}, Grundnorm \texttt{validity\_chain}. \\
Kelsenian model $\mathcal{K} = \langle (N,<), \{D,\varnothing, R_n^{\mathfrak{a},\mathfrak{g}},\nu\}\rangle$ & \texttt{kelsen\_model}, \texttt{norm\_relation}, \texttt{s\_model}, \texttt{a\_model} & \textbf{Realized.} Position-by-position embedding into birelational IHL (see F3); \texttt{cumulative} vs.\ \texttt{separate} frames (F4). \\
OS1 Deontic logic ($O, P, F$) & \texttt{state\_form}, \texttt{act\_form}, \texttt{is\_obliged}, \texttt{is\_permitted}, \texttt{is\_forbidden} & \textbf{Realized.} $O\varphi \equiv F\neg\varphi$ and $Op \equiv \neg P\neg p$ (OS1); \texttt{complies}, \texttt{fulfils}, \texttt{violations}. \\
Birelational IHL models & \texttt{edoxac/lib/ihl.edoxa}; \texttt{model} blocks & \textbf{Realized.} \texttt{isat}, \texttt{forces}, \texttt{ihl\_valid}, \texttt{persistent}, and 7-condition structural checker \texttt{ihl\_problems}. \\
Hybrid operators ($\Box,\Diamond,@_a,Q$) & \texttt{ihf} (\texttt{ibox}, \texttt{idia}, \texttt{iat}, \texttt{isingle}) & \textbf{Realized.} \texttt{isingle(P)} evaluates $Qp$ semantically as a single $\sim_t$-equivalence class across all $t \ge s$. \\
BDI / Atkinson practical reason & \texttt{edoxac/lib/agents.edoxa}; \texttt{agent} blocks & \textbf{Realized.} $\langle W, A, D, V, \text{Prefs}, I\rangle$ with \texttt{deliberate}, \texttt{execute}, \texttt{pursue}, and $\pi$-calculus channels (Atkinson \& Bench-Capon 2005; Milner 1999). \\
Cohen--Levesque $\mathrm{Poss}_a, \mathrm{After}_a, \mathrm{Bel}$ & \texttt{edoxac/lib/karo.edoxa} & \textbf{Realized.} Dynamic mental-state logic ($\langle\alpha\rangle, [\alpha], B, K, D, \mathrm{Can}, \mathrm{Com}$). \\
Cohen--Levesque $\mathrm{Happ}$, $\mathrm{AGoal}$, $\mathrm{PGoal}$, $\mathrm{Intend}$ & \texttt{edoxac/lib/cl.edoxa} & \textbf{Realized.} Linear-time evaluation \texttt{clsat} over finite agent runs with weak until $U$. \\
Bratman intention theory & \texttt{edoxac/lib/bratman.edoxa} & \textbf{Realized.} Partial-plan trees, admissibility filter, inertia, and 3 reconsideration/abandonment rules. \\
Time ($\mathrm{Bel}_g^t\phi$, moments) & \texttt{edoxac/lib/hybrid.edoxa}; \texttt{moment}/\texttt{@} items & \textbf{Realized.} \texttt{hsat}, \texttt{at\_moment}, \texttt{bel\_at}, \texttt{well\_named} over discrete named timelines. \\
Ontology as rigid kinds & Static \texttt{kind} declarations, \texttt{o}, \texttt{pair} & \textbf{Realized.} Modally constant sorts $\Delta S$ with world-varying predicates (Reyes 1991). \\
Topos / sheaf / Kripke--Joyal & --- & \textbf{Not realized (research question).} Rigid sorts $\Delta S$ are captured via static \texttt{kind} declarations (\texttt{ANALYSIS.md}, pp.~86--88). \\
Case study: *Pierson v.\ Post* & \texttt{atkinson/pierson.edoxa}, \texttt{kelsen\_test.edoxa}, \texttt{kmodel\_test.edoxa} & \textbf{Realized.} Full encoding of Tompkins majority vs.\ Livingston dissent and village custom antinomy. \\
\bottomrule
\end{longtable}
}
```

**Status.** Verified (`kelsen_test`, `ihl_test`, `kmodel_test`, `norms_test`, and `model_test` all compile and match expected outputs).


## Kelsenian normative orders and OS1 deontic logic in `kelsen.edoxa` — 2026-12-13 {serves="K C" short="Kelsenian Orders and OS1"}

In *Towards a Formal Language in Law* [@VidalLopez2023, pp. 80--81, 84], following @BragaHaeuslerSantos2017 and @Kelsen1967, a legal system is governed by three principles and the OS1 deontic axiom:

1. **Principle (I) — Norms as individuals:** The individuals of the normative order are the norms themselves (including presupposed *Grundnormen*).
2. **Principle (II) — Reflexive, transitive precedence:** There is a reflexive and transitive precedence relation ordering norms (*lex superior*).
3. **Principle (III) — Inter-systemic connections:** Normative connections link individual norms across distinct normative systems (or distinct agent organizations within one system).
4. **Deontic Reduction (OS1):** Obligation and permission satisfy $Op \equiv \neg P\neg p$, with prohibition $Fp \equiv O\neg p$.

`\begin{definition}[Legal Order Representation in \texttt{edoxac/lib/kelsen.edoxa}]`{=latex} A Kelsenian legal order over proposition sort $P$ is a 4-tuple term of kind `lorder P`:
\[
  \mathtt{lorder}(\mathrm{Norms},\; \mathrm{Precedence},\; \mathrm{Links},\; \mathrm{BasicNorms})
\]
where:

- $\mathrm{Norms} \subseteq \mathtt{norm}(\mathrm{Id}, \mathrm{Sys}, \mathrm{Addr}, \mathrm{Mod}, \mathrm{Target}, \mathrm{Cond})$ with $\mathrm{Mod} \in \{\mathtt{obliged}, \mathtt{permitted}, \mathtt{forbidden}\}$, $\mathrm{Target} \in \{\mathtt{to\_do}(A),\, \mathtt{to\_be}(F)\}$, and $\mathrm{Addr} = []$ denoting universal address (`anyone`);
- $\mathrm{Precedence} \subseteq \mathtt{pr}(\mathrm{Higher}, \mathrm{Lower})$ generates the reflexive-transitive closure `precedes(O, A, B)` and strict order `strictly_precedes(O, A, B) := precedes(O, A, B) \land \neg precedes(O, B, A)`;
- $\mathrm{Links} \subseteq \mathtt{pr}(\mathrm{Authorising}, \mathrm{Authorised})$ encodes Kelsen's validity delegation (`under`), distinguishing intra-system links from inter-system `connections(O, Cs)` where `system_of(O, M, S)` and `system_of(O, N, T)` satisfy $S \neq T$;
- $\mathrm{BasicNorms} \subseteq \mathtt{pr}(\mathrm{Id}, \mathrm{Sys})$ anchors presupposed *Grundnormen* (`basic`).

`\end{definition}`{=latex}

`\begin{proposition}[checked — Validity, OS1 Normalization, and Antinomy Resolution]`{=latex} In `edoxac/lib/kelsen.edoxa` (lines 61--421), normative status for agent $\mathrm{Ag}$ with beliefs $W$ is decided constructively by four layered predicates:

1. **Grundnorm validity (`valid` / `validity_chain`):** $N$ is valid iff there exists an acyclic path $[B, \dots, N]$ in $\mathrm{Links}$ rooted at some $B \in \mathrm{BasicNorms}$.
2. **Applicability (`applicable`):** $X = \mathtt{norm}(\mathrm{Id}, \_, \mathrm{Addr}, \_, \_, C)$ applies to $\mathrm{Ag}$ at $W$ iff `valid(O, Id)`, ($\mathrm{Addr} = [] \lor \mathrm{Ag} \in \mathrm{Addr}$), and `true_in(W, C)`.
3. **OS1 normalization (`state_form`, `act_form`):** Every obligation, to be or to do, normalizes to a prohibition of its dual, $\mathtt{obliged}\;\mathtt{to\_be}(F) \mapsto \mathtt{forbidden}\;\mathtt{to\_be}(\mathrm{dual}(F))$, so `opposed` detects direct $F/O$, $F/P$, and $F\varphi / F\neg\varphi$ conflicts uniformly, `prevailing` retains applicable norms undefeated by any strictly preceding opposed norm, and `is_permitted(O, Ag, W, T)` implements OS1 as $\neg\mathtt{is\_forbidden}(O, \mathrm{Ag}, W, T)$. *(Amended 2026-12-17: states are compared by entailment, not by their form: $F\varphi$ holds iff $\varphi \models \bigvee_i G_i$ for the prevailing forbidden states $G_i$, so OS3 and OS4 hold too, and OS2 iff the order is `coherent`.)*
4. **Action compliance (`complies`, `fulfils`, `lawful_actions`):** Action $A$ complies iff neither `to_do(A)` nor any formula $F$ brought about by $A$ (`brings_about(W, Act, F)`) is forbidden by a prevailing norm.

`\end{proposition}`{=latex}

**Method & Result** (`edoxac/tests/kelsen_test.edoxa`). Compiled and ran `kelsen_test.edoxa` across all four jurisprudential regimes of *Pierson v.\ Post*:

- **Order A (decided case; custom excluded from `Links`):** `validity_chain(A, "occupancy", [constitution, reception, occupancy])`; `valid(A, "hunters_custom")` = `no`; `connections` = `[reception -> occupancy, reception -> no_interference, reception -> free_hunting]`; `os1(A, W)` = `yes`; `lawful_actions` = `[find_for_defendant]` (fulfilling `occupancy`).
- **Order B (custom recognized without precedence):** `antinomy(B, "court", W)` detects `[hunters_custom / occupancy]`; `O ownership -> P ownership` (axiom D) fails (`no`), leaving `lawful_actions` = `[]`.
- **Order C (`occupancy > hunters_custom`, Tompkins):** Transitive `precedes(Cc, "constitution", "hunters_custom")` = `yes`; reflexive `precedes(Cc, "occupancy", "occupancy")` = `yes`; `antinomies` = `[]`; `lawful_actions` = `[find_for_defendant]`.
- **Order D (`hunters_custom > occupancy`, Livingston):** `O ownership` = `yes`; `lawful_actions` = `[find_for_plaintiff]`; after `find_for_plaintiff`, `violations` under `D` is `[]` whereas under `A` it is `[occupancy]`.


## Position-by-position compilation of $\mathcal{K}$ into birelational IHL (`kelsen_model` and `ihl.edoxa`) — 2026-12-13 {serves="K I C" short="Kelsen Model in Birelational IHL"}

In @VidalLopez2023 (p. 82), a Kelsenian normative system is defined as a birelational Intuitionistic Hybrid Logic model instantiating @BraunerDePaiva2006:
\[
  \begin{aligned}
    \mathcal{K}_{\mathrm{TFLL}} &= \left\langle (N, <), \; \{D, \varnothing, R_n^{\mathfrak{a},\mathfrak{g}}, \nu\}_{n \in N} \right\rangle, \qquad
    R_n^{\mathfrak{a},\mathfrak{g}} = \bigcup_{i=1}^{|\mathfrak{g}|} \prec_i \;\subseteq\; D \times \mathfrak{a} \times D, \\
    \mathcal{K}_{\mathrm{IHL}}  &= \left\langle (S, \le), \; \{W_s, {\sim_s}, {\prec_s}, \nu_s\}_{s \in S} \right\rangle, \qquad g : \mathrm{Nom} \to W_s.
  \end{aligned}
\]

`\begin{theorem}[checked — Exact Realization of $\mathcal{K}_{\mathrm{TFLL}}$ in \texttt{kelsen\_model} and \texttt{ihl.edoxa}]`{=latex} For any legal order `O`, agent list `Ks`, and frame mode $F \in \{\mathtt{cumulative}, \mathtt{separate}\}$, the predicate `kelsen_model(O, Ks, F, ihl(Order, States, Noms))` (`edoxac/lib/kelsen.edoxa`, lines 257--278) constructs a finite birelational IHL model matching $\mathcal{K}_{\mathrm{TFLL}}$ and $\mathcal{K}_{\mathrm{IHL}}$ position by position:

1. **States of knowledge $(S, \le)$:** $S = \mathrm{BasicNormIds} \mathbin{+\!+} \mathrm{NormIds}$. Each validity link $\mathtt{pr}(M, N) \in \mathrm{Links}$ ($M$ authorizes $N$) maps to $\mathtt{pr}(N, M) \in \mathrm{Order}$, so $N \le M$ places the subordinate norm below its authorizing norm.
2. **World domain $W_s = D$:** Constant across all $s \in S$, containing `"ag:now"` and `"ag:act"` for every $K \in \mathrm{Ks}$ and every opportunity `kstep(K, Act, W1)` (where `sat_s(W, Pre)` holds and `after(W, Act, W1)` computes post-action beliefs).
3. **World identification ${\sim_s} = \varnothing$:** Each `kstate` passes `Same = []`; `same(M, S, D, E)` in `ihl.edoxa` closes `[]` reflexively to discrete equality $D = E$.
4. **Accessibility ${\prec_s} = R_n^{\mathfrak{a},\mathfrak{g}}$:** Ternary `norm_relation(O, N, Ks, Ts)` computes `trans(Ag, W, A, W1)` $\in D \times \mathfrak{a} \times D$; `kelsen_model` projects each allowed step into $\mathtt{pr}(\mathtt{"ag:now"}, \mathtt{"ag:act"}) \in \mathrm{Acc}$ whenever `allowed_at(O, F, N, K, A)` holds.
5. **Valuation $\nu_s = \nu$:** Across both `"ag:now"` and every reachable `"ag:act"`, beliefs with certainty $X \ge 1.0$ emit $\mathtt{pr}(\mathtt{term\_to\_string}(P), w)$ and beliefs with $X \le -1.0$ emit $\mathtt{pr}(\mathtt{"not\_"} \mathbin{\hat{}} \mathtt{term\_to\_string}(P), w)$.
6. **Nominal assignment $g$:** Each agent $K \in \mathrm{Ks}$ with name `Nm` receives $\mathtt{pr}(\mathtt{Nm}, \mathtt{"Nm:now"}) \in \mathrm{Noms}$, enabling hybrid assertions $@_{\mathtt{ag}}\phi$ (`iat("pierson", idia(...))`).

`\end{theorem}`{=latex}

**Birelational forcing (`ihl.edoxa`, lines 95--130) and the singleton operator $Q$.** `isat(M, S, D, A)` evaluates all IHL connectives directly over `ihl(Order, States, Noms)`: intuitionistic implication `iimp(A, B)` quantifies over all `later(M, S, T)` ($s \le t$); `ibox(A)` quantifies over all $t \ge s$ and $e$ with $d \prec_t e$; `idia(A)` witnesses $d \prec_s e$; `iat(A, B)` jumps to `assign(M, A, E)`. Crucially, where @VidalLopez2023 (p. 81) writes $Qp = \Diamond p \land \forall q(\Box(p \to q) \lor \Box(p \to \neg q))$ with second-order quantification over propositions $q$, `ihl.edoxa` evaluates `isingle(P)` semantically via `forall(later(M, S, T), one_class(M, T, P))`—checking that $\{d \in W_t \mid d \in \nu_t(p)\}$ is a single non-empty ${\sim_t}$-equivalence class at every $t \ge s$.

**Compiler lowering (`system` and `agent` blocks).** As specified in `edoxagrammar.md` (§§7--7.2), `edoxac` compiles `system s : T { ... }` into `s(O)` and `s_model(Ks, F, M)` (`kelsen_model(O, Ks, F, M)`), and compiles `agent a : T { ... }` into `a(K)`, `a_order(O)` (merging own norms and `obeys` systems via `merge_orders`), and `a_model(F, M)`. Furthermore, `ihl_problems(M, Ps)` (`ihl.edoxa`, lines 135--168) exhaustively checks all seven @BraunerDePaiva2006 model conditions: monotonicity of $W_s$, $\prec_s$, $\nu_s$, and $\sim_s$ along $\le$, $\sim_s$-congruence on $\prec_s$ and $\nu_s$, and nominal membership in every $W_s$.

**Method & Result** (`edoxac/tests/ihl_test.edoxa`, `edoxac/tests/model_test.edoxa`, `edoxac/tests/norms_test.edoxa`). All three suites pass with 0 unexpected failures: `trial` reports `0` problems, `lem` fails at $s_0$ and holds at $s_1$, `dne` fails at $s_0$ while `dni` is `ihl_valid`, `q_possession` holds at $s_1$ (`q_pursuit` fails because `pursuit` holds on two non-equivalent worlds), `q_actual` (`single possession implies @actual(possession)`) is `ihl_valid`, and `bad` reports the exact 3 monotonicity violations.


## Three structural refinements over TFLL in `edoxac/lib/kelsen.edoxa` — 2026-12-13 {serves="K I C" short="Refinements Over TFLL"}

Implementing @VidalLopez2023 revealed three structural subtleties where the chapter's prose left design tensions unresolved; Edoxa resolves all three explicitly.

### 1. Validity ($\le$) vs.\ precedence ($\succ$) and `cumulative` vs.\ `separate` frames

In IHL, accessibility must grow monotonically along the state preorder: $s \le t \implies {\prec_s} \subseteq {\prec_t}$. If $N$ derives validity from $M$ (`norm N ... under M`), setting $N \le M$ means higher norms allow at least as much as lower norms (higher norms set the general frame; lower norms narrow it). However, a lower norm can be written to *permit* what its authorizing norm *forbids* (e.g., `village_custom` permitting `pierson does interfere` `under no_interference`).

`\begin{proposition}[checked — Monotonicity Enforcement and Antinomy Detection]`{=latex} Separating `Links` (`under`, mapped to $\le$ in `kelsen_model`) from `Precedence` (`precedence`, used by `prevailing` in deontic queries) and parameterizing `allowed_at(O, F, N, K, A)` by `kframe` (`cumulative | separate`) cleanly isolates normative inconsistency:

1. In `separate` mode (`allowed_at(O, separate, N, K, A)`), each norm is evaluated in isolation; if a lower norm $N$ permits an action forbidden by an ancestor $M$ ($N \le M$), `ihl_problems` detects the lost transition $d \prec_N e \notin {\prec_M}$.
2. In `cumulative` mode (`allowed_at(O, cumulative, N, K, A)`), $A$ is allowed at $N$ iff `allows(O, M, K, A)` holds for every $M$ in `validity_chain(O, N, C)`, guaranteeing ${\prec_N} \subseteq {\prec_M}$ and $0$ `ihl_problems` by construction.

`\end{proposition}`{=latex}

**Method & Result** (`edoxac/tests/kmodel_test.edoxa`). Verified on *Pierson v.\ Post*: `court_model(cumulative, M1)` has `0` problems (`occupancy: dia ownership` = `no`, `reception: dia ownership` = `yes`, `occupancy: box not_ownership` = `no` because higher norms leave `ownership` open, `persistent(M1, idia(own))` = `yes`). On `village_custom` (`permits pierson does interfere under no_interference`), `separate` mode (`M4`) reports `the access pierson:now -> pierson:interfere at village_custom is lost at no_interference`, whereas `cumulative` mode (`M5`) reports `0` problems and blocks `interfere` (`dia not_possession` = `no`, `dia pursuit` = `yes`).

### 2. Per-norm `allows` vs.\ order-wide `complies`

In `edoxac/lib/kelsen.edoxa`, `allows(O, N, K, A)` (line 441) checks `applicable(O, Ag, W, X)` on the *single* norm $N$—without consulting `precedence`—because `kelsen_model` assigns each norm $N \in S$ its own local relation $R_N^{\mathfrak{a},\mathfrak{g}}$. By contrast, `complies(O, K, A)` (line 403) checks `prevailing`, which *does* apply `strictly_precedes` (*lex superior*). Consequently, in `norms_test.edoxa`, `R^self_help` for `{pierson}` still contains `pierson: interfere` locally even though `no_interference > self_help` makes `interfere` non-compliant under `lawful_actions(O3, Pi)` (`[hunt]`). *(Amended 2026-12-17: the frame `resolved` counts only prevailing norms, with their exceptions; an action then complies iff its transition is in every $R_N$ for valid $N$, checked in `frames_test.edoxa`.)*

### 3. Finite one-step horizon $D$ coupled to multi-step BDI execution

In `kelsen_model`, $D$ is populated via `kstep` over *one-step* enabled actions (`"ag:now"` and `"ag:act"`), ensuring finite decidable model checking via `ihl.edoxa`. Multi-step practical reasoning, value-based audience ranking, and goal pursuit run in `edoxac/lib/agents.edoxa` (`deliberate`, `execute`, `pursue`) and `edoxac/lib/bratman.edoxa` / `edoxac/lib/cl.edoxa`, while `edoxac/lib/karo.edoxa` and `edoxac/lib/hybrid.edoxa` provide dynamic action-algebra and named-timeline reasoning. *(Amended 2026-12-13: `joint_kelsen_model` and `mkstate` in F5 below lift this one-step isolated-agent restriction directly inside IHL.)*


## Internal multi-agent semantic coupling and communicative refinement in IHL (`ihl.edoxa` and `kelsen.edoxa`) — 2026-12-13 {serves="I K B C" short="Multi-Agent Coupling in IHL"}

In Edoxa, multi-agent interaction spans two distinct layers: **operational communication** in the $\pi$-calculus runtime and **semantic coupling** inside the Intuitionistic Hybrid Logic (IHL) model. Understanding both how the baseline `kelsen_model` separated them and why genuine multi-agent reasoning requires coupling *inside* the IHL model motivates the `mkstate`, `joint_kelsen_model`, and `comm_ihl_model` extensions in `edoxac/lib/ihl.edoxa` and `edoxac/lib/kelsen.edoxa`.

### 1. Operational $\pi$-calculus interaction vs.\ baseline IHL snapshots

At the operational level (`edoxac/lib/agents.edoxa`, lines 268--277; `edoxac/lib/builtin.edoxa`, lines 103--118), an agent block declared with `agent name : FactType receives MsgType { ... }` compiles a concurrent inbox server `serve_agent` / `agent_loop`:
\[
  \mathtt{agent\_loop}(H, K, \mathrm{Inbox}) \;:-\; \mathrm{Inbox} \mathbin{?} \mathrm{Msg},\; (\text{if } H(\mathrm{Msg}, K, K_1) \text{ then } \mathtt{agent\_loop}(H, K_1, \mathrm{Inbox}) \text{ else } \mathtt{agent\_loop}(H, K, \mathrm{Inbox})).
\]
Processes interact via synchronous $\pi$-calculus rendezvous (`Inbox ! Msg`), passing fresh mobile reply channels (`nu r\ (Inbox ! step(r), r ? Reply)`) [@Milner1999] whose `on(Msg, K, K1)` handlers update each agent's beliefs and intentions (`set_belief`, `deliberate`, `execute`).

By contrast, an `ihl_model` $\mathcal{K} = \langle (S, \le), \{W_s, {\sim_s}, {\prec_s}, \nu_s\}_{s \in S}, g\rangle$ is a purely relational snapshot with no channels inside it. In the baseline `kelsen_model(O, Ks, F, M)` (`edoxac/lib/kelsen.edoxa`, lines 257--278), multiple agents `Ks` placed into one model related only indirectly through: (a) **hybrid nominal jumps** `@ag(F)` (`iat("pierson", idia(...))`, jumping from `"court:now"` to `"pierson:now"` via $g(\mathtt{Nm}) = \mathtt{"Nm:now"}$); (b) **shared normative hierarchies** (`merge_orders`, cross-system `connections`, and `precedence` along $(S, \le)$); and (c) **world identification** ${\sim_s}$ (`same`) in epistemic `model` blocks.

### 2. Why baseline `kelsen_model` broke internal multi-agent coupling

In *Towards a Formal Language in Law* [@VidalLopez2023, p. 82], the multi-agent normative transition relation is defined over a **single shared domain $D$**:
\[
  R_n^{\mathfrak{a},\mathfrak{g}} \;=\; \bigcup_{i=1}^{|\mathfrak{g}|} \prec_i \;\subseteq\; D \times \mathfrak{a} \times D.
\]
Because every agent's $\prec_i$ acts on the *same* situation domain $D$, taking the union $\bigcup_i \prec_i$ is intended to let distinct agents' actions **interact and compose**: $d_0 \xrightarrow{g_1 : a_1} d_1 \xrightarrow{g_2 : a_2} d_2$. However, baseline `kelsen_model` introduced three simplifications that artificially decoupled the agents:

1. **Disjoint 1-agent islands:** `world_name(K, A) = N ^ ":" ^ A` prefixed every world with a single agent's identifier (`"pierson:now"`, `"court:now"`), turning $D$ into a disjoint union $D_{\text{court}} \sqcup D_{\text{pierson}}$ rather than a shared world. When Pierson performed `interfere` (`post not possession`), it transitioned `"pierson:now" -> "pierson:interfere"`, having *zero semantic effect* on Post's or the Court's world.
2. **One-step dead ends:** Post-action worlds `"ag:act"` had no outgoing transitions, rendering two-step modalities degenerate ($\Diamond\Diamond\varphi$ identically false and $\Box\Box\varphi$ vacuously true) and preventing IHL formulas from expressing action--reaction, interference, or institutional power.
3. **Erased agent/action labels and empty epistemic structure:** Although `norm_relation` computed labeled triples `trans(Ag, W, A, W1)` $\in D \times \mathfrak{a} \times D$, `kelsen_model` projected them to unlabeled pairs `pr(D1, D2)` and fixed ${\sim_s} = []$, losing who acted, which action fired, and multi-agent epistemic uncertainty.

### 3. Realizing all three internal multi-agent couplings in `ihl.edoxa` and `kelsen.edoxa`

To make the IHL model genuinely multi-agent while preserving backward compatibility with `kstate` and `kelsen_model`, `edoxac/lib/ihl.edoxa` introduces the coupled state constructor `mkstate(S, Worlds, Same, Edges, EpEqs, Val)` over labeled transitions `iedge(D, Ag, Act, E)` and agent-indexed epistemic equivalences `ieq(Ag, D, E)`, paired with `joint_kelsen_model` in `edoxac/lib/kelsen.edoxa` and `comm_ihl_model` in `edoxac/lib/ihl.edoxa`.

`\begin{definition}[Coupled Multi-Agent IHL Semantics in \texttt{ihl.edoxa} and \texttt{kelsen.edoxa}]`{=latex} A coupled multi-agent IHL model over state preorder $(S, \le)$ assigns to each $s \in S$ a domain $W_s$, ontic identification ${\sim_s}$, labeled transition relation ${\prec_s} \subseteq W_s \times \mathfrak{g} \times \mathfrak{a} \times W_s$, agent-indexed epistemic equivalence ${\approx_{s, g}} \subseteq W_s \times W_s$ (closed with ${\sim_s}$), and valuation $\nu_s$, interpreting six multi-agent modalities alongside standard IHL:
\[
  \begin{aligned}
    \mathcal{M}, s, d \models \Diamond_g \varphi &\iff \exists e, a:\; d \xrightarrow{g:a}_s e \;\land\; \mathcal{M}, s, e \models \varphi \qquad (\mathtt{idia\_ag}), \\
    \mathcal{M}, s, d \models \Box_g \varphi &\iff \forall t \ge s,\; \forall e, a:\; d \xrightarrow{g:a}_t e \implies \mathcal{M}, t, e \models \varphi \qquad (\mathtt{ibox\_ag}), \\
    \mathcal{M}, s, d \models \langle g : a\rangle \varphi &\iff \exists e:\; d \xrightarrow{g:a}_s e \;\land\; \mathcal{M}, s, e \models \varphi \qquad (\mathtt{idia\_act}), \\
    \mathcal{M}, s, d \models [g : a] \varphi &\iff \forall t \ge s,\; \forall e:\; d \xrightarrow{g:a}_t e \implies \mathcal{M}, t, e \models \varphi \qquad (\mathtt{ibox\_act}), \\
    \mathcal{M}, s, d \models \mathbf{K}_g \varphi &\iff \forall t \ge s,\; \forall e \in W_t:\; d \approx_{t, g} e \implies \mathcal{M}, t, e \models \varphi \qquad (\mathtt{iknow}), \\
    \mathcal{M}, s, d \models \hat{\mathbf{K}}_g \varphi &\iff \exists e \in W_s:\; d \approx_{s, g} e \;\land\; \mathcal{M}, s, e \models \varphi \qquad (\mathtt{iep\_dia}),
  \end{aligned}
\]
with unlabeled $\Diamond\varphi$ and $\Box\varphi$ quantifying over the global coalition union $d \prec_s e \iff \exists g, a:\, d \xrightarrow{g:a}_s e$.
`\end{definition}`{=latex}

This equips Edoxa's IHL layer with three internal semantic couplings:

1. **Joint Worlds $d \in D$ (Causal & Deontic Coupling via `joint_kelsen_model`):** Starting from a shared belief state `SharedW0` (`"now"`), `joint_kelsen_model(O, Ks, SharedW0, F, Horizon, M)` unrolls multi-agent transitions up to depth `Horizon`. When agent $g_1$ executes action $a_1$ at joint world $d$, `after(W, Act, W1)` updates the *shared* world beliefs to $W_1$, and at norm $n$ subsequent transitions by agent $g_2$ are gated by `allowed_in(O, F, n, g_2, W1, a_2, Act2)` evaluated against $W_1$. Thus $g_1$'s action causally enables or disables $g_2$'s preconditions and dynamically triggers or defeats Kelsenian norms governing $g_2$.
2. **Agent/Action-Indexed Accessibility (Strategic & Institutional Coupling):** Preserving `(Ag, Act)` labels on `iedge` expresses multi-agent interference ($\langle\mathtt{pierson}:\mathtt{interfere}\rangle \Box_{\mathtt{post}}\neg\mathtt{possession}$) and multi-step causal-normative chains ($\langle\mathtt{pierson}:\mathtt{interfere}\rangle \langle\mathtt{court}:\mathtt{find\_for\_defendant}\rangle \mathtt{not\_ownership}$) directly inside `isat`.
3. **Communication as Contravariant Epistemic Refinement (`comm_ihl_model`):** In `comm_ihl_model(InitS, Worlds, Edges, Val, InitObs, Steps, Noms, M)`, each `comm_step(NextS, Sender, Receiver, Prop)` advances the epistemic state $s \le s'$. The step is possible only in the worlds where $\mathbf{K}_{\mathrm{Sender}}$ `Prop` holds at $s$, and it eliminates the indistinguishability links $d \approx_{s, \mathrm{Receiver}} e$ between these worlds and the others [@AtkinsonBenchCaponMcBurney2006; @MeyerBroersenHerzig2012].

`\begin{theorem}[checked — Covariant-Contravariant Duality and Persistence of Multi-Agent Knowledge]`{=latex} In any coupled multi-agent IHL model $\mathcal{M}$ checked by `ihl_problems`:

1. **Ontic covariance vs.\ epistemic contravariance:** While world domains $W_s$, valuations $\nu_s$, ontic identifications ${\sim_s}$, and labeled action transitions $\xrightarrow{g:a}_s$ grow covariantly along $s \le t$, agent epistemic indistinguishability refines *contravariantly* on existing worlds: for $s \le t$ and $d, e \in W_s$ with $d \not\sim_t e$, $d \approx_{t, g} e \implies d \approx_{s, g} e$ (agents eliminate uncertainty via communication and never forget previously established distinctions).
2. **Intuitionistic persistence & monotonicity of `joint_kelsen_model` and `comm_ihl_model`:** Under `cumulative` Kelsenian frames, `joint_kelsen_model` satisfies labeled transition monotonicity ($\xrightarrow{g:a}_n \;\subseteq\; \xrightarrow{g:a}_m$ whenever $n \le m$) with $0$ `ihl_problems` at arbitrary horizon $k \ge 1$; `comm_ihl_model` satisfies contravariant refinement with $0$ `ihl_problems`; and $\mathbf{K}_g \varphi$ (`iknow`) is intuitionistically persistent across $(S, \le)$ (`persistent(M, iknow(Ag, Phi))`).

`\end{theorem}`{=latex}

**Method & Result** (`edoxac/tests/multiagent_ihl_test.edoxa`). Compiled and verified across all 35 `edoxac` test suites (`35 passed, 0 failed`):

- **Joint *Pierson v.\ Post* model (`Horizon = 2`, `{post, pierson, court}`):** Generates 5 reachable joint worlds (`now`, `post:capture`, `pierson:interfere`, `post:capture>court:find_for_plaintiff`, `pierson:interfere>court:find_for_defendant`) with `0` `ihl_problems`. At `"reception"`, `<pierson:interfere> [post] not possession` = `yes` (strategic interference). At `"occupancy"`, `<pierson:interfere> <court:find_for_defendant> not_ownership` = `yes` while `<pierson:interfere> <court:find_for_plaintiff> ownership` = `no` (Pierson's step-1 interference establishes `not possession`, triggering Roman `occupancy` on the Court at step 2); conversely `<post:capture> <court:find_for_plaintiff> ownership` = `yes`, and two-step `dia (dia decided)` = `yes`. At `"no_interference"`, `<pierson> not_possession` flips to `no` while `<post:capture> possession` remains `yes`.
- **Communicative refinement (`pre_trial <= testimony`):** `0` `ihl_problems`. Before communication (`pre_trial`, `w_malice`), `K_post malice` = `yes`, `K_court malice` = `no`, and `E_court not_malice` = `yes`. After `comm_step("testimony", "post", "court", "malice")`, `K_court malice` = `yes`, `E_court not_malice` = `no`, and `persistent(MC, iknow("court", iprop("malice")))` = `yes`. On the non-refining control `bad_epistemic`, `ihl_problems` detects `court confuses w1 and w2 at later state s1 after distinguishing them at s0`.


## Multi-Agent Doxastic Logic, Plausibility Models, and Dynamic Belief Revision in `doxalogos.edoxa` — 2026-12-17 {serves="D I B C" short="Doxastic Plausibility Logic"}

### Role of Doxastic Logic in the Edoxa Project

Although the language takes its name from *edoxa* ($\delta\acute{o}\xi\alpha$, belief/opinion), the preceding layers leave a structural gap between **veridical knowledge** and **fallible belief**:

1. **Separating knowledge from belief:** In `ihl.edoxa`, `ieq` ($\approx_{s,g}$) is an equivalence relation, making `iknow` ($K_g \varphi$) strictly veridical ($K_g \varphi \to \varphi$). Conversely, `karo.edoxa` evaluates both `bel(F)` and `know(F)` against an agent's flat belief list `W` without an actual world, collapsing $K$ and $B$.
2. **FIPA-ACL `inform` and honestly mistaken agents:** In `comm_ihl_model`, a sender may assert $\varphi$ only in worlds where $K_{\mathrm{Sender}}\varphi$ holds. By contrast, FIPA-ACL `inform` [@FIPAACL2002] requires only *sincere belief* ($B_{\mathrm{Sender}}\varphi$), permitting honest mistakes ($B_g \varphi \land \neg\varphi$) while distinguishing them from lies/perjury ($B_g \neg\varphi$) and ungrounded bluffs ($\neg B_g \varphi \land \neg B_g \neg\varphi$).
3. **Non-monotonic belief revision under conflicting testimony:** Monotonic world elimination (public announcement) fails when an agent with a false belief receives contradictory evidence, collapsing its belief set to $\varnothing$. Legal hearings, witness testimony, and judicial deliberation require *revisable* plausibility orderings.
4. **Higher-order beliefs and legal culpability:** Modeling *mens rea*, mistake of fact, and Atkinson-style argumentation requires nested doxastic attitudes ($B_a B_b \varphi$) and the distinction between objective normative breach and believed breach.
5. **Semantic bridge to graded agent beliefs:** In `agents.edoxa`, an agent's mental state stores numeric certainties $\langle p, c \rangle \in P \times [-1,1]$. Plausibility models allow these certainties to induce a sound possible-worlds doxastic preorder without corrupting veridical observations (`Obs`).

The standard-library module `edoxac/lib/doxalogos.edoxa` fills this role by equipping Edoxa with **multi-agent doxastic-epistemic plausibility models** [@Hintikka1962; @BaltagSmets2008; @VanBenthem2007] layered directly over `ihl.edoxa`'s `ieq` relation and `conversation.edoxa`'s `comm_step` traces.

**Division of labor with formal argumentation.** Traditional formal argumentation in law---Dung-style attack frameworks, presumptive schemes, and Atkinson \& Bench-Capon's value-based practical reasoning (`atkinson.edoxa`, `objections.edoxa`)---is dialectical and defeasible rather than modal-doxastic. Accordingly, `doxalogos.edoxa` is strictly *complementary* to, and never a replacement for, formal argumentation or Kelsenian norm evaluation (`kelsen.edoxa`): formal argumentation governs the **public dialectical layer** (which reasons justify a ruling, which arguments defeat which, and how audiences rank values), whereas doxastic logic governs the **internal mental-state and communication layer** (what parties, witnesses, and judges privately believe, whether an assertion is sincere, mistaken, or deceptive, and how plausibility orderings update upon hearing testimony or argument). In this way, `doxalogos.edoxa` supplies the formal semantics for the BDI belief component (`Bel`, $\mathrm{Bel}_g^t\varphi$) already called for in @VidalLopez2023 (pp. 82--84) while leaving legal justification squarely in the argumentation and normative layers.

### Formal Syntax and Plausibility Semantics

`\begin{definition}[Multi-Agent Plausibility Model and Language $\mathcal{L}_{\mathrm{DL}}$]`{=latex} A finite **doxastic-epistemic plausibility model** (`dmodel` in `edoxac/lib/doxalogos.edoxa`) over a set of agents $\mathcal{G}$ and atomic propositions $\mathrm{Prop}$ is a 4-tuple
\[
  \mathcal{M} = \left\langle W,\; V,\; \{\approx_g\}_{g \in \mathcal{G}},\; \{\preceq_g\}_{g \in \mathcal{G}} \right\rangle,
\]
where $W$ is a finite set of worlds, $V : \mathrm{Prop} \to \mathcal{P}(W)$ is a valuation, each $\approx_g \;\subseteq\; W \times W$ is an equivalence relation (`ieq`, reflexive--symmetric--transitive closure `d_ep_same`) partitioning $W$ into epistemic cells $[w]_{\approx_g} = \{v \in W \mid w \approx_g v\}$, and each $\preceq_g \;\subseteq\; W \times W$ is a reflexive--transitive plausibility preorder (`plaus`, closure `more_plaus`; $u \preceq_g v$ reads "$u$ is at least as plausible as $v$ for agent $g$", with strict part $u \prec_g v :\iff u \preceq_g v \land v \not\preceq_g u$).

For any $X \subseteq W$, the set of **most-plausible worlds** of $X$ for agent $g$ is
\[
  \min_{\preceq_g}(X) = \left\{ w \in X \;\middle|\; \neg\exists u \in X\,(u \prec_g w) \right\} \qquad (\mathtt{best\_worlds}).
\]
The formula language $\mathcal{L}_{\mathrm{DL}}$ (`df`) is generated by
\[
  \varphi, \psi \;::=\; p \mid \top \mid \bot \mid \neg\varphi \mid \varphi \land \psi \mid \varphi \lor \psi \mid \varphi \to \psi \mid K_g \varphi \mid B_g \varphi \mid B_g^{\psi}\varphi \mid \Box_g^{\le}\varphi,
\]
with modal satisfaction $\mathcal{M}, w \models \varphi$ (`dsat(M, w, F)`) defined by:
\[
  \begin{aligned}
    \mathcal{M}, w \models K_g \varphi &\iff \forall v \in [w]_{\approx_g},\; \mathcal{M}, v \models \varphi &&\text{(\texttt{dknow})}, \\
    \mathcal{M}, w \models B_g \varphi &\iff \min_{\preceq_g}([w]_{\approx_g}) \neq \varnothing \;\land\; \forall v \in \min_{\preceq_g}([w]_{\approx_g}),\; \mathcal{M}, v \models \varphi &&\text{(\texttt{dbel})}, \\
    \mathcal{M}, w \models B_g^{\psi}\varphi &\iff \forall v \in \min_{\preceq_g}\bigl([w]_{\approx_g} \cap \|\psi\|_{\mathcal{M}}\bigr),\; \mathcal{M}, v \models \varphi &&\text{(\texttt{dcbel})}, \\
    \mathcal{M}, w \models \Box_g^{\le}\varphi &\iff \forall v \in [w]_{\approx_g},\; v \preceq_g w \implies \mathcal{M}, v \models \varphi &&\text{(\texttt{dsafe})},
  \end{aligned}
\]
where $\|\psi\|_{\mathcal{M}} = \{v \in W \mid \mathcal{M}, v \models \psi\}$. Validity is $\mathcal{M} \models \varphi \iff \forall w \in W,\; \mathcal{M}, w \models \varphi$ (`dvalid`).
`\end{definition}`{=latex}

`\begin{proposition}[checked — KD45 Soundness, Knowledge--Belief Coherence, and \texttt{dox\_problems}]`{=latex} Whenever `dox_problems(M, [])` succeeds—verifying that (i) all worlds named in `Plaus` belong to $W$, (ii) $\preceq_g$ is locally connected on every epistemic cell $[w]_{\approx_g}$ ($\forall u, v \in [w]_{\approx_g},\; u \preceq_g v \lor v \preceq_g u$), and (iii) $\min_{\preceq_g}([w]_{\approx_g}) \neq \varnothing$ for every $w \in W$—the induced belief operator $B_g$ satisfies the full **KD45** axiom system together with S5 knowledge--belief coherence:
\[
  \begin{aligned}
    &\mathbf{(K)} && B_g(\varphi \to \psi) \to (B_g \varphi \to B_g \psi), \\
    &\mathbf{(D)} && B_g \varphi \to \neg B_g \neg \varphi && \text{(consistency of beliefs)}, \\
    &\mathbf{(4)} && B_g \varphi \to B_g B_g \varphi && \text{(positive introspection)}, \\
    &\mathbf{(5)} && \neg B_g \varphi \to B_g \neg B_g \varphi && \text{(negative introspection)}, \\
    &\mathbf{(KB)} && K_g \varphi \to B_g \varphi && \text{(knowledge implies belief)},
  \end{aligned}
\]
while remaining **non-veridical**: $B_g \varphi \land \neg \varphi$ is satisfiable whenever $w \notin \min_{\preceq_g}([w]_{\approx_g})$. Moreover, conditional belief satisfies AGM consistency and success whenever $[w]_{\approx_g} \cap \|\psi\|_{\mathcal{M}} \neq \varnothing$.
`\end{proposition}`{=latex}

### Dynamic Belief Revision, FIPA Sincerity, and Agent Bridge

`\begin{definition}[Dynamic Upgrade Operators and FIPA Speech-Act Taxonomy]`{=latex} Given a plausibility model $\mathcal{M} = \langle W, V, \{\approx_g\}, \{\preceq_g\} \rangle$, agent $g$, and formula $\varphi$, `edoxac/lib/doxalogos.edoxa` implements three model-transforming operators [@BaltagSmets2008; @VanBenthem2007]:

1. **Radical (lexicographic) upgrade $\mathcal{M}^{\Uparrow_g \varphi}$ (`radical_upgrade`):** Replaces $\preceq_g$ within each cell $[w]_{\approx_g}$ by $\preceq'_g$ such that all $\varphi$-worlds become strictly more plausible than all $\neg\varphi$-worlds, while preserving $\preceq_g$ within $\|\varphi\|_{\mathcal{M}}$ and within $\|\neg\varphi\|_{\mathcal{M}}$:
   \[
     u \preceq'_g v \;\iff\; \bigl(u \in \|\varphi\| \land v \notin \|\varphi\|\bigr) \lor \bigl((u \in \|\varphi\| \leftrightarrow v \in \|\varphi\|) \land u \preceq_g v\bigr).
   \]
2. **Conservative upgrade $\mathcal{M}^{\uparrow_g \varphi}$ (`conservative_upgrade`):** Promotes only the most-plausible $\varphi$-worlds $T_w = \min_{\preceq_g}([w]_{\approx_g} \cap \|\varphi\|_{\mathcal{M}})$ strictly to the top of $[w]_{\approx_g}$, preserving $\preceq_g$ among all remaining worlds.
3. **Public announcement $\mathcal{M}^{!\varphi}$ (`public_announce`):** Hard veridical update restricting $W, V, \approx_g, \preceq_g$ to $\|\varphi\|_{\mathcal{M}}$.

For a communication step $\mathtt{comm\_step}(\mathrm{Lbl}, a, b, p)$ (produced by `conversation.edoxa`) evaluated at actual world $w \in W$, `dox_speech_status` classifies the sender $a$'s assertion of $p$ into four mutually exclusive FIPA-ACL categories:
\[
  \begin{array}{lll}
    \mathtt{truthful}   & \mathcal{M}, w \models B_a p \land p             & \text{(sincere and true)}, \\
    \mathtt{mistaken}   & \mathcal{M}, w \models B_a p \land \neg p        & \text{(honest mistake; valid FIPA \texttt{inform})}, \\
    \mathtt{insincere}  & \mathcal{M}, w \models B_a \neg p              & \text{(lie / bad faith; flagged by \texttt{dox\_comm\_problems})}, \\
    \mathtt{ungrounded} & \mathcal{M}, w \models \neg B_a p \land \neg B_a \neg p & \text{(bluff; flagged by \texttt{dox\_comm\_problems})}.
  \end{array}
\]
Finally, to connect `agents.edoxa` to `doxalogos.edoxa`, `plaus_from_agent(K, W, V, Ps)` scores each world $w \in W$ against an agent $K$'s graded belief list $W_K$ via
\[
  \sigma_K(w) \;=\; \sum_{\langle p, c \rangle \in W_K} \begin{cases} +c & \text{if } w \in V(\mathtt{term\_to\_string}(p)), \\ -c & \text{otherwise}, \end{cases}
\]
and sets $u \preceq_K v \iff \sigma_K(u) \ge \sigma_K(v)$, automatically yielding a total, locally connected plausibility preorder with $0$ `dox_problems`.
`\end{definition}`{=latex}

**Method & Result** (`edoxac/tests/doxalogos_test.edoxa`). Compiled and verified on a 3-world legal dispute model (`w_cap`, `w_pur`, `w_esc`) across six test suites:

- **Validation & KD45/S5 laws:** `dox_problems(M, [])` passes (`no problems`); the unconnected control `BadM` is flagged; `dvalid` confirms axioms **D**, **4**, **5**, and $K \to B$ across all worlds.
- **Fallible belief vs.\ veridical knowledge:** At actual world `w_cap`, `K_witness pursued` = `yes`, `K_witness captured` = `no`, `B_witness captured` = `yes`, while `B_judge ~captured` = `yes` (false belief) and `B_bob escaped` = `yes` (honest mistake).
- **Higher-order, conditional, and safe belief:** `B_judge B_witness captured` = `yes`, `B_judge^{captured} pursued` = `yes`, `safe_judge pursued` = `yes`, and `safe_judge ~captured` = `no`.
- **Dynamic belief revision:** `conservative_upgrade` with `captured` yields `0` `dox_problems`, `B_judge captured` = `yes`, and `~K_judge captured` = `yes`; subsequent `radical_upgrade` with `escaped` yields `0` `dox_problems` and revises cleanly to `B_judge escaped` = `yes`, `~B_judge captured` = `yes`; `public_announce` with `captured` establishes `K_judge captured` = `yes`.
- **FIPA `inform` sincerity:** `dox_speech_status` classifies `witness` as `truthful`, `bob` as `mistaken`, `eve` as `insincere`, and undecided `dan` as `ungrounded`; `dox_comm_problems` accepts `bob`'s honest mistake and flags only `m3: eve tells judge captured (insincere: believes the contrary)`.
- **Agent certainty bridge:** `plaus_from_agent(judge_agent, worlds, val, AgPs)` produces a model with `0` `dox_problems` satisfying `B_judge pursued`, `B_judge ~captured`, and `B_judge^{captured} pursued`.


## Rigid-Kind Ontology Semantics and the Topos Boundary in Edoxa — 2026-12-13 {serves="T L C" short="Rigid-Kind Ontology Semantics"}

@VidalLopez2023 (pp. 85--88) proposes solving FIPA's ontology problem [@FIPA2001] via @Reyes1991: count nouns (*person*, *fact*) are **modally constant kinds** $\Delta S$ in a topos $\mathcal{E}$ ($\mathbb{S} \underset{\Gamma}{\overset{\Delta}{\leftrightarrows}} \mathcal{E}$, $\Delta \dashv \Gamma$), while properties on kind $S$ are morphisms $\Delta S \to \Omega_{\mathcal{E}}$ that vary across stages/worlds, with $\Box := \delta \circ \gamma$ and quantifiers $\exists \dashv (\Delta f)^{-1} \dashv \forall$.

As documented in `ANALYSIS.md` (lines 97--99), Edoxa realizes the rigid-sort layer directly through static `kind` declarations (`o`, `pair`, algebraic sorts, and agents parameterized by their ontology `agent P`), while full internal topos/sheaf/Kripke--Joyal semantics and FIPA "strongly translatable" ontology morphisms remain open theoretical extensions outside `edoxac/lib/`.


## Comparison of Edoxa with Jason and JaCaMo — 2026-12-24 {serves="B K I D L" short="Edoxa vs. Jason and JaCaMo"}

**Edoxa** and **Jason + JaCaMo** both build multi-agent systems with BDI and normative concepts, but they come from opposite traditions:

- **JaCaMo** (Jason + CArtAgO + Moise) is an **engineering platform** for running distributed, reactive, organization-aware agents on the JVM.
- **Edoxa** is a **compiled, formally grounded logic programming language** centered on legal reasoning, argumentation, Kelsenian norms, and modal/epistemic/doxastic model checking.

```{=latex}
{\small
\begin{longtable}{@{}>{\raggedright\arraybackslash}p{0.20\linewidth}>{\raggedright\arraybackslash}p{0.37\linewidth}>{\raggedright\arraybackslash}p{0.37\linewidth}@{}}
\caption{Architectural comparison of Edoxa with Jason + JaCaMo.}\\
\toprule
\textbf{Dimension} & \textbf{Edoxa} & \textbf{Jason + JaCaMo} \\
\midrule
\endhead
Core paradigm & Higher-order logic programming ($\lambda$Prolog: \texttt{kind}, \texttt{type}, \texttt{func}, \texttt{x\textbackslash\ t}, \texttt{pi}, \texttt{sigma}, \texttt{=>}) + $\pi$-calculus & AgentSpeak(L) event-driven reactive BDI (\texttt{+!goal : context <- body}) + Java \\
Execution / runtime & \textbf{Compiled to native code via LLVM} (\texttt{edoxac}, C++ runtime \texttt{libedoxart.a}, CPS, GC, preemption, \texttt{--workers}); Lean 4 proofs for core models & \textbf{Interpreted on the JVM} (Java/Gradle ecosystem), mature tooling, distributed deployment \\
BDI model & \textbf{Deliberative \& formal:} Atkinson value-based practical reasoning (\texttt{agents.edoxa}), plus explicit logic libraries (\texttt{karo}, \texttt{bratman}, \texttt{cl}, \texttt{hybrid}) & \textbf{Procedural \& pragmatic:} event queue, plan library, intention stack, configurable selection functions (fast reactive cycle) \\
Concurrency \& messaging & \textbf{$\pi$-calculus primitives as goals} (\texttt{!}, \texttt{?}, \texttt{nu}, \texttt{|}, \texttt{+}, \texttt{spawn}), typed synchronous channels, \texttt{processes}, TCP/TLS (\texttt{net}), \texttt{conversation} recorder & Built-in KQML/FIPA-like speech acts (\texttt{tell}, \texttt{untell}, \texttt{achieve}, \texttt{askOne}) over agent mailboxes, managed by the Jason runtime \\
Normative / legal layer & \textbf{Kelsenian (\texttt{kelsen.edoxa}):} norms as individuals, Grundnorm validity chains, precedence preorders, von Wright \textbf{OS0--OS4}, courses of conduct, sanctions (\texttt{upon}) & \textbf{Moise / ORA4MAS:} structural (roles/groups), functional (schemes/missions), and deontic (obligations/permissions with regimentation/sanctions) org specs \\
Environment / shared state & Modeled via processes/channels or joint Kelsen/IHL worlds (\texttt{joint\_kelsen\_model}); no first-class artifact abstraction & \textbf{CArtAgO (first-class):} workspaces and artifacts with observable properties, operations, and signals \\
Argumentation \& modal logic & \textbf{Built-in:} Atkinson presumptive argumentation (\texttt{atkinson}, \texttt{objections}), finite birelational IHL model checking (\texttt{ihl}), plausibility doxastic logic \& belief revision (\texttt{doxalogos}) & Not built in (must be encoded manually in AgentSpeak plans or Java internal actions) \\
Type system \& ontologies & Static Hindley--Milner kinds/types (\texttt{agent P}, rigid sorts); FIPA ontology translation remains open in \texttt{PLAN.md} & Dynamically typed Prolog-like terms inside Jason; Java types in CArtAgO/internal actions \\
Ecosystem \& maturity & Research language \& compiler; focused test suites, debugger (\texttt{edoxa-lldb}), tracer (\texttt{--trace}), VS Code highlighting & Mature academic \& industrial MAS ecosystem with years of tooling, GUI inspectors, and published applications \\
\bottomrule
\end{longtable}
}
```

### Where Edoxa is stronger than Jason + JaCaMo

1. **Formal verifiability and legal depth:** In JaCaMo, a norm in Moise checks operational compliance (did an agent fulfill a mission deadline?). In Edoxa, `kelsen.edoxa` models *why* a norm is valid (Grundnorm delegation), resolves *antinomies* via precedence, checks **OS0--OS4** deontic consistency, and compiles the order into a birelational IHL model (`kelsen_model`).
2. **Argumentation, knowledge, and belief revision:** Edoxa natively supports value-based practical argumentation (`atkinson.edoxa`, `objections.edoxa`), S5 intuitionistic knowledge (`ihl.edoxa`), KD45/plausibility beliefs with radical/conservative upgrades (`doxalogos.edoxa`), and FIPA `inform` sincerity checking (`truthful`, `mistaken`, `insincere`, `ungrounded`). Jason has flat belief bases (`+bel`, `-bel`) and no native modal/doxastic model checker.
3. **Static typing and native performance:** Edoxa checks kinds/types at compile time and emits native LLVM binaries with lightweight $\pi$-calculus concurrency and higher-order pattern unification.
4. **First-class concurrency semantics:** Because $\pi$-calculus processes *are* Edoxa goals, dynamic channel topologies (`nu c\ ...`) and mobility are native language features rather than runtime plumbing.

### Where Jason + JaCaMo is stronger than Edoxa

1. **Operational BDI ergonomics:** Jason provides a battle-tested AgentSpeak(L) reasoning cycle (events $\to$ applicable plans $\to$ intention execution $\to$ failure recovery) out of the box. As `ANALYSIS.md` originally noted, Edoxa leans more on formal BDI *logics* and deliberate search than a reactive plan-library engine.
2. **First-class environments (CArtAgO):** JaCaMo cleanly separates *agents* (Jason), *shared environment/tools* (CArtAgO artifacts), and *organization* (Moise). In Edoxa, shared environments are encoded manually as $\pi$-calculus server processes or joint transition models.
3. **Organizational coordination (Moise):** Moise has rich runtime support for dynamic group formation, role adoption, mission commitments, and multi-agent scheme execution (e.g., for robotics, IoT, or enterprise workflows).
4. **Interoperability and tooling:** JVM integration, external libraries, REST/MQTT/ROS bridges, and interactive inspectors make JaCaMo far easier to integrate into production software stacks today.

### Bottom line

- Use **Jason + JaCaMo** to **engineer and deploy** reactive, distributed multi-agent applications with rich shared environments (CArtAgO) and operational team/organization protocols (Moise).
- Use **Edoxa** for **native, statically typed, formally checkable** multi-agent systems where **legal reasoning, argumentation, normative validity/conflict resolution, and epistemic/doxastic semantics** are first-class citizens of the language.
- Conceptually, the two are complementary: Edoxa provides the formal *logic, argumentation, and jurisprudence* layer that JaCaMo lacks, while JaCaMo's CArtAgO artifact model and reactive plan-failure cycle are natural inspirations for future Edoxa extensions.


# Architecture of the Edoxa Language Stack {short="Edoxa Stack Architecture"}

This chapter summarizes the full Edoxa compiler, runtime, and standard-library stack in `../edoxalang/edoxac/` that operationalizes the findings above and underpins downstream applications such as the `edoxa/` neuro-symbolic constitutional agent.

## Compiler, Concurrency, and Standard Library Layers {serves="B K I T C" short="Compiler and Stdlib Stack"}

1. **Higher-Order Logic Core & LLVM Backend (`edoxac/src/`):** Compiles $\lambda$Prolog-style hereditary Harrop clauses [@MillerNadathur2012], higher-order $\lambda$-abstractions (`X\ ...`), and static Hindley--Milner `kind`/`type`/`func` declarations to native object files linked against the C++ runtime `libedoxart.a`.
2. **$\pi$-Calculus Concurrency (`builtin.edoxa`, `libedoxart.a`):** Typed synchronous channels (`channel A`, `!`, `?`), restriction (`new_channel`), `spawn`, and guarded choice (`+`) [@Milner1999] provide the process calculus for multi-agent interaction and `serve_agent` inbox loops.
3. **Normative & Modal Agent Libraries (`edoxac/lib/`):**
   - `agents.edoxa`: Atkinson value-based BDI state (`agent P`), certainty intervals $[-1.0, 1.0]$, `plan`, `options`, `deliberate`, `execute`, `pursue`.
   - `karo.edoxa` & `bratman.edoxa`: Dynamic mental-state actions (`karo_step`) and partial-plan refinement trees (`mind P`, `consistent`, `admissible`).
   - `cl.edoxa` & `hybrid.edoxa`: Linear-time `AGoal`/`PGoal`/`Intend` over finite runs (`clsat`) and named-moment timelines (`hsat`, `bel_at`).
   - `kelsen.edoxa` & `ihl.edoxa`: Kelsenian legal orders (`lorder`), OS1 deontic status, finite birelational IHL model checking (`kelsen_model`, `isat`, `ihl_problems`), and coupled multi-agent causal/epistemic IHL (`mkstate`, `joint_kelsen_model`, `comm_ihl_model`, indexed `[Ag]`/`<Ag:Act>` and `K_Ag` modalities).
   - `doxalogos.edoxa` & `conversation.edoxa`: Multi-agent doxastic-epistemic plausibility models (`dmodel`, `dknow`, `dbel`, `dcbel`, `dsafe`), KD45/`dox_problems` validation, Baltag--Smets belief revision (`radical_upgrade`, `conservative_upgrade`, `public_announce`), FIPA-ACL `inform` sincerity (`dox_speech_status`, `dox_comm_run`, `dox_comm_problems`), and graded-belief bridging (`plaus_from_agent`).


# Open items {.unnumbered .unlisted}

1. **Fix macOS SDK version flag in `edoxac/Makefile` / `tests/run.sh`.** *(Amended 2026-12-13: Resolved by relinking `edoxac` with the active workspace `EDOXAC_LIB_DIR`/`EDOXAC_RUNTIME_LIB` and `MacOSX.sdk`; `sh edoxac/tests/run.sh` passes `35 passed, 0 failed`.)*
2. **FIPA "strongly translatable" ontology morphisms.** Formalize explicit translation functors between distinct `kind` signatures (e.g., French/English `Fruit` in @VidalLopez2023, p. 85, and Spanish/English constitutional sorts in `edoxa/src/lexicon.edoxa`).
3. **OS for actions, and sanctions.** *(Amended 2026-12-17: the laws OS0--OS4 are realized for states of affairs in `kelsen.edoxa`, checked by `deontic_test.edoxa`.)* Norms about actions follow the same laws (`to_act`, `actions_test.edoxa`). Sanctions are triggered by delicts (`upon`, `sanctions`, `sanctions_test.edoxa`), and a course of conduct is judged as a whole (`conduct`, `complies_after`). Open: normative delegation, and the order of actions.


# References {.unnumbered .unlisted}

::: {#refs}
:::

```{=latex}
\appendix\setcounter{nbapp}{1}
```

# Notes {short="Notes"}

```{=latex}
\setcounter{secnumdepth}{1}\renewcommand{\thesection}{N\arabic{section}}
```

## Notational errata in TFLL resolved in Edoxa — 2026-12-13 {serves="L I K" short="TFLL Notational Errata"}

Eight notational slips in the published text of @VidalLopez2023 (`ANALYSIS.md`, lines 52--64) were resolved prior to formalization in `edoxac/lib/kelsen.edoxa` and `edoxac/lib/ihl.edoxa`:

1. **Swapped $\top/\bot$ (p. 81):** Corrected to $\top$ = true, $\bot$ = false (`itop`, `ibot`).
2. **Accessibility vs.\ equivalence in $\Box/\Diamond$ (p. 81):** Modal clauses quantify over accessibility $\prec_t$ (`acc`), not world equivalence $\sim$ (`same`).
3. **Order of execution in $\mathrm{Poss}_a\phi$ (p. 82):** Corrected to "there is a possible execution of $a$ *after which* $\phi$ holds" (`karo.edoxa`: `dia(X, F)`).
4. **Typo $M, u \models u$ (p. 82):** Corrected to $M, u \models \phi$.
5. **Adjoint direction for $\exists, \forall$ (p. 88):** $\exists$ is *left* adjoint to pullback $(\Delta f)^{-1}$ and $\forall$ is *right* adjoint.
6. **Geometric formula attribution (p. 80):** Attributed to @MacLaneMoerdijk1994 rather than @MascardiMartelliSterling2004.
7. **Garbled $Qp$ formula (p. 81):** Verified against @BraunerDePaiva2006 / @Brauner2011 as $Qp = \Diamond p \land \forall q(\Box(p \to q) \lor \Box(p \to \neg q))$ and evaluated semantically via `isingle`/`one_class`.
8. **Incomplete tuple $\mathcal{K} = \langle (N,<), \{D, \varnothing, R_n^{\mathfrak{a},\mathfrak{g}}, \nu\}\rangle$ (p. 82):** $D$ is fixed to one-step action-opportunity worlds (`kstep`), $\varnothing$ to empty world-identification (`Same = []`), and $g$ to agent nominals (`Nm -> "Nm:now"`).


## Verified Edoxa library and test inventory — 2026-12-13 {serves="C" short="Edoxa Library and Test Inventory"}

All paths are relative to `../edoxalang/edoxac/`:

- **Standard Library (`lib/`):** `builtin.edoxa`, `lists.edoxa`, `agents.edoxa`, `karo.edoxa`, `bratman.edoxa`, `kelsen.edoxa`, `hybrid.edoxa`, `cl.edoxa`, `ihl.edoxa`, `conversation.edoxa`, `doxalogos.edoxa`.
- **Verified Test Suites (`tests/`):** `kelsen_test.edoxa`, `ihl_test.edoxa`, `kmodel_test.edoxa`, `norms_test.edoxa`, `model_test.edoxa`, `multiagent_ihl_test.edoxa`, and `doxalogos_test.edoxa` (verified via `sh edoxac/tests/run.sh` against `tests/expected/*.out` and `tests/expected/*.err`).
