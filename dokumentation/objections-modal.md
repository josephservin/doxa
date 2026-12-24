# Objections to a Presumptive Argument Scheme, in Modal Logic

*Source:* K. Atkinson, T. Bench-Capon and P. McBurney, "Attacks on a
Presumptive Argument Scheme in Multi-Agent Systems: pre-conditions in terms of
beliefs and desires", Department of Computer Science, University of Liverpool
([langsyntax/](../langsyntax/)).

In this document an *objection* is what the paper calls an *attack* (Dung's term for
the relation between arguments), so as not to confuse it with an *argument*.

This document has two parts:

- **Part I** gives the paper's definitions and objections in Markdown with
  LaTeX. The formal content is reproduced exactly, in the paper's own
  notation. The short prose is paraphrased. The critical questions and the
  "Argument" sentences are kept as written.
- **Part II** rewrites every definition and every objection in modal logic,
  with the belief, desire and intention operators of Bratman's theory. It
  uses the suggestions of [dizzyideas.md](dizzyideas.md): graded,
  possibilistic belief $\mathbf{B}^{\geq r}$; *assumable* read as the dual
  $\Diamond$; a deterministic action modality $[a]$ with frame axioms;
  explicit completion in place of negation as failure; and nominals for the
  paper's times $t$.

**Part III** compares both with the implementation in
[atkinson/atkinson.edoxa](../atkinson/atkinson.edoxa).

---

## Contents

- [Part I. The paper](#part-i-the-paper)
  - [1. Introduction](#1-introduction)
  - [2. Definitions](#2-definitions)
  - [3. Objections](#3-objections)
- [Part II. The definitions in modal logic](#part-ii-the-definitions-in-modal-logic)
  - [4. The language](#4-the-language)
  - [5. Definitions 1 to 6 in modal logic](#5-definitions-1-to-6-in-modal-logic)
  - [6. Intention, after Bratman](#6-intention-after-bratman)
  - [7. The objections in modal logic](#7-the-objections-in-modal-logic)
  - [8. The objections as Bratman's constraints on intention](#8-the-objections-as-bratmans-constraints-on-intention)
  - [9. Semantics](#9-semantics)
- [Part III. Comparison with Edoxa](#part-iii-comparison-with-edoxa)

---

# Part I. The paper

## 1. Introduction

The paper sets out the pre-conditions, and the form of the argument, for a
presumptive argument scheme about action that the authors presented earlier
(Atkinson, Bench-Capon & McBurney, CMNA 2004; Greenwood, Bench-Capon &
McBurney, ICAIL 2003). The scheme lets participants in a dialogue argue about
the justification of a proposed course of action. The formalism given here is
meant to be used to program autonomous agents that reason and argue about
practical action.

## 2. Definitions

**Definition 1 (The beliefs of an agent).** The beliefs of an agent $J$ are
a four-tuple $\langle W_J, A_J, D_J, V_J \rangle$, where

- $W_J$ represents the beliefs of agent $J$ about the world;
- $A_J$ represents the beliefs of agent $J$ about actions;
- $D_J$ represents the beliefs about the desires of agent $J$;
- $V_J$ represents the beliefs about the values of agent $J$.

**Definition 2 (Beliefs about the world).** The beliefs about the world of
agent $J$ are a set of triples $\langle p, \mathit{cert}^J_p, t \rangle$,
where $p$ is a proposition, $-1 \leq \mathit{cert}^J_p \leq 1$, and $t$ is a
time.

This is read as: $J$ has certainty $\mathit{cert}^J_p$ about $p$ at time
$t$. If $\mathit{cert}^J_p = -1$, $J$ believes $p$ to be definitely false;
if $\mathit{cert}^J_p = 1$, definitely true; if $\mathit{cert}^J_p = 0$, $J$
has no opinion about the truth of $p$.

$M$ is the set of all agents in the system and $T$ the set of all times.
$P$ is the set of all $p$ such that
$\langle p, \mathit{cert}^J_p, t \rangle \in W_J$ for some agent $J \in M$
and some time $t \in T$.

**Definition 3 (Beliefs about actions).** The beliefs about actions of agent
$J$ are a set of triples $\langle a, \mathit{Pre}^J_a, \mathit{Post}^J_a \rangle$,
where $a$ is an action, $\mathit{Pre}^J_a$ is a set of pairs
$\langle p, \mathit{threshold}^J_p \rangle$, and $\mathit{Post}^J_a$ is a set
of pairs $\langle p, \mathit{truth}^J_p \rangle$, with
$-1 \leq \mathit{threshold}^J_p \leq 1$ and $-1 \leq \mathit{truth}^J_p \leq 1$.

- $\mathit{Pre}^J_a$ is the set of preconditions for $a$ recognised by $J$.
  $J$ believes that $a$ can be performed at $t$ if all elements of
  $\mathit{Pre}^J_a$ are satisfied with respect to $W_J$ at $t$.
- $\langle p, \mathit{threshold}^J_p \rangle$ is **satisfied** with respect
  to $W_J$ if $\langle p, \mathit{cert}^J_p, t \rangle \in W_J$ and: if
  $\mathit{threshold}^J_p > 0$, then $\mathit{cert}^J_p \geq \mathit{threshold}^J_p$;
  if $\mathit{threshold}^J_p < 0$, then $\mathit{cert}^J_p \leq \mathit{threshold}^J_p$.
- $J$ believes that if $a$ is performed at $t$, then for all
  $\langle p, \mathit{truth}^J_p \rangle \in \mathit{Post}^J_a$,
  $\langle p, \mathit{truth}^J_p, t+1 \rangle$ will be an element of $W_J$.
- $W^a_J$ is the state of the world that $J$ believes will result from
  performing $a$.
- $J$ may **assume** that $a$ can be performed at $t$ if all elements of
  $\mathit{Pre}^J_a$ can be assumed satisfied with respect to $W_J$ at $t$.
  $\langle p, \mathit{threshold}^J_p \rangle$ **can be assumed satisfied**
  if $\langle p, \mathit{cert}^J_p, t \rangle \in W_J$ and: if
  $\mathit{threshold}^J_p > 0$, then $\mathit{cert}^J_p \geq 0$; if
  $\mathit{threshold}^J_p < 0$, then $\mathit{cert}^J_p \leq 0$.

$A$ is the set of all actions $a$ such that
$\langle a, \mathit{Pre}^J_a, \mathit{Post}^J_a \rangle \in A_J$ for some
agent $J \in M$.

**Definition 4 (Desires of an agent).** The desires of agent $J$ are a set of
pairs $\langle d, \mathit{Cond}^J_d \rangle$, where $d$ is a desire and
$\mathit{Cond}^J_d$ is a set of pairs $\langle p, \mathit{threshold}^J_p \rangle$.
$J$ believes that $d$ is satisfied at $t$ if $\mathit{Cond}^J_d$ is satisfied
with respect to $W_J$ at $t$. Satisfaction and assumed satisfaction of
$\mathit{Cond}^J_d$ are as for $\mathit{Pre}^J_a$.

$D$ is the set of all desires $d$ such that
$\langle d, \mathit{Cond}^J_d \rangle \in D_J$ for some agent $J \in M$.

**Definition 5 (Values of an agent).** The values of agent $J$ are a set of
triples $\langle v, d, \mathit{prom}^J_v \rangle$, where $v$ is a value, $d$
is a desire, and $-1 \leq \mathit{prom}^J_v \leq 1$ is the degree to which the
satisfaction of $d$ promotes $v$.

$V$ is the set of all values $v$ such that
$\langle v, d, \mathit{prom}^J_v \rangle \in V_J$ for some agent $J \in M$.

**Definition 6 (Satisfaction, and the presumptive argument).**

- $\mathrm{sat}_A(\mathit{Formula}, W_J)$ is true if $\mathit{Formula}$ can be
  assumed to be satisfied with respect to $W_J$.
- $\mathrm{sat}_S(\mathit{Formula}, W_J)$ is true if $\mathit{Formula}$ is
  satisfied with respect to $W_J$.

$J$ has a **presumptive argument for action $a$ at time $t$** if there is an
$\langle a, \mathit{Pre}^J_a, \mathit{Post}^J_a \rangle \in A_J$ such that

- $\mathrm{sat}_A(\mathit{Pre}^J_a, J)$ at $t$;
- $\mathrm{sat}_A(\mathit{Cond}^J_d, J)$ at $t+1$, and $\mathit{Cond}^J_d$
  will be satisfied at $t+1$ with respect to $W_J$;
- there is a $\langle v, d, \mathit{prom}^J_v \rangle$ such that
  $\mathit{prom}^J_v > 0$.

The **position** is expressed as:

> In circumstances $r$, where each $r \in R$ is the first term in each element
> of $\mathit{Pre}^J_a$,
> performing action $a$,
> will result in $s$, where each $s \in S$ is the first term in each element of
> $\mathit{Post}^J_a$,
> which will realise $d$,
> which promotes $v$.

## 3. Objections

The position of agent $J$ can be objected to by an agent $K \in M$ with beliefs
$\langle W_K, A_K, D_K, V_K \rangle$, using the objections below, under the
stated pre-conditions. In each objection, $a$, $d$ and $v$ are the action,
desire and value of $J$'s position; $b$ is an alternative action; $e$ an
alternative desire; $w$ an alternative value.

### CQ1: Are the believed circumstances true?

| Objection | Pre-conditions for $K$ to make the objection | Argument |
|---|---|---|
| 1a | $\mathrm{sat}_A(\mathit{Pre}^K_a, W_K)$ and not $\mathrm{sat}_S(\mathit{Pre}^K_a, W_K)$ | $p$ may not be true. |
| 1b | not $\mathrm{sat}_A(\mathit{Pre}^K_a, W_K)$ | $p$ is not true. |

### CQ2: Assuming the circumstances are true, does the action have the stated consequences?

| Objection | Pre-conditions | Argument |
|---|---|---|
| 2a | $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and not $\mathrm{sat}_S(\mathit{Post}^K_a, W_K)$ | action $a$ may not have the desired consequences. |
| 2b | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ | action $a$ will not have the desired consequences. |
| 2c | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and for no $\langle d, \mathit{Cond}^K_d \rangle$ does $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ hold | action $a$ will not have the desired consequences. |
| 2d | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ and $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v \leq 0$ | action $a$ will not have the desired consequences. |
| 2e | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ and $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v < 0$ | action $a$ will not have the desired consequences. |
| 2f | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ and there is a $w \neq v$ with $\langle w, d, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ | action $a$ will not have the desired consequences. |
| 2g | not $\mathrm{sat}_A(\mathit{Post}^K_a, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ and there is a $w \neq v$ with $\langle w, d, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w < 0$ | action $a$ will not have the desired consequences. |

### CQ3: Assuming the circumstances are true and the action has the stated consequences, will the action bring about the desired goal?

| Objection | Pre-conditions | Argument |
|---|---|---|
| 3a | for no $\langle d, \mathit{Cond}^K_d \rangle$ does $\mathrm{sat}_A(\mathit{Cond}^K_d, W^a_K)$ hold | the state of affairs resulting from performing the action will not bring about the goal. |
| 3b | as 3a, and for some $e \neq d$, $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$ | as 3a. |
| 3c | as 3b, and $\langle v, e, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v > 0$ | as 3a. |
| 3d | as 3b, and $\langle v, e, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v < 0$ | as 3a. |
| 3e | as 3b, and there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ | as 3a. |
| 3f | as 3b, and there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w < 0$ | as 3a. |

### CQ4: Does the goal realise the value intended?

| Objection | Pre-conditions | Argument |
|---|---|---|
| 4a | $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v \leq 0$ | the goal may not promote the value. |
| 4b | $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v < 0$ | the goal will not promote the value. |
| 4c | $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v \leq 0$ and there is a $w \neq v$ with $\langle w, d, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ | the goal will not promote the value. |
| 4d | $\langle v, d, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v \leq 0$ and there is a $w \neq v$ with $\langle w, d, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w < 0$ | the goal will not promote the value. |

### CQ5 to CQ7: Alternatives

| Objection | Source CQ | Pre-conditions | Argument |
|---|---|---|---|
| 5 | CQ5: Are there alternative ways of realising the same consequences? | $\mathrm{sat}_A(\mathit{Pre}^K_b, W_K)$ and $\mathrm{sat}_A(\mathit{Post}^K_a, W^b_K)$ and $b \neq a$ | there is an alternative action which will realise the same consequences. |
| 6 | CQ6: Are there alternative ways of realising the same goal? | $\mathrm{sat}_A(\mathit{Pre}^K_b, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_d, W^b_K)$ and $b \neq a$ | there is an alternative action which will realise the same goal. |
| 7a | CQ7: Are there alternative ways of promoting the same values? | $\mathrm{sat}_A(\mathit{Pre}^K_b, W_K)$ and for some $e \neq d$, $\mathrm{sat}_A(\mathit{Cond}^K_e, W^b_K)$ and $b \neq a$ and $\langle v, e, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v > 0$ | there is an alternative action, leading to an alternative goal, which will promote the value. |
| 7b | CQ7 | $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$, $e \neq d$, and $\langle v, e, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v > 0$ | action $a$ has a side effect which satisfies an alternative goal, which promotes the value. |

### CQ8 to CQ10: Side effects

| Objection | Source CQ | Pre-conditions | Argument |
|---|---|---|---|
| 8 | CQ8: Does doing $A$ have a side effect which demotes the value $V$? | $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$, $e \neq d$, and $\langle v, e, \mathit{prom}^K_v \rangle$ and $\mathit{prom}^K_v < 0$ | action $a$ has a side effect which satisfies an alternative goal, which demotes the value. |
| 9 | CQ9: Does doing $A$ have a side effect which demotes some other value? | $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$, $e \neq d$, and there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w < 0$ | action $a$ has a side effect which satisfies an alternative goal, which demotes some other value. |
| 10 | CQ10: Would doing $A$ promote some other value? | $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$, $e \neq d$, and there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ | action $a$ has a side effect which satisfies an alternative goal, which promotes some other value. |

### CQ11: Does doing $A$ preclude some other action which would promote some other value?

| Objection | Pre-conditions | Argument |
|---|---|---|
| 11a | $\mathrm{sat}_A(\mathit{Pre}^K_a, W_K)$ and $\mathrm{sat}_A(\mathit{Cond}^K_e, W^b_K)$, $e \neq d$, and there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ and not $\mathrm{sat}_A(\mathit{Pre}^K_a, W^b_K)$ and not $\mathrm{sat}_A(\mathit{Pre}^K_b, W^a_K)$ | doing action $a$ precludes some other action which would promote some other value. |
| 11b | there is a $w \neq v$ with $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ and for no $\langle e, \mathit{Cond}^K_e \rangle$ does $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$ hold | there is some other goal, which promotes some other value, but the goal is not derivable from the state of affairs $s$. |
| 11c | there is no $e$, $\langle e, \mathit{Cond}^K_e \rangle$, such that for $w \neq v$, $\langle w, e, \mathit{prom}^K_w \rangle$ and $\mathit{prom}^K_w > 0$ and $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$ | if there is some other goal, which promotes some other value, then this goal is not derivable from the state of affairs $s$. |

### CQ12 to CQ16: Possibility and legitimacy

| Objection | Source CQ | Pre-conditions | Argument |
|---|---|---|---|
| 12 | Are the believed circumstances possible? | it is not the case that $\langle a, \mathit{Pre}^K_a, \mathit{Post}^K_a \rangle \in A_K$ | $r$ is not a possible state of affairs. |
| 13 | Is it possible to do action $A$? | for some $\langle p, \mathit{cert}^J_p, t \rangle \in \mathit{Pre}^J_a$, $\langle p, \mathit{cert}^K_p, t \rangle \notin W_K$ | action $a$ is not a possible action. |
| 14 | Is the situation $S$, believed by agent $J$ to result from doing $A$, a possible state of affairs? | for some $\langle p, \mathit{cert}^J_p, t \rangle \in \mathit{Post}^J_a$, $\langle p, \mathit{cert}^K_p, t \rangle \notin W^a_K$ | $s$ is not a possible state of affairs. |
| 15 | Are the particular aspects of $S$ represented by $G$ possible? | $\langle d, \mathit{Cond}^K_d \rangle \notin D_K$ | $g$ is not a possible goal. |
| 16 | Is the value proposed indeed a legitimate value? | $\langle v, d, \mathit{prom}^K_v \rangle \notin V_K$ | $v$ is not a possible value. |

---

# Part II. The definitions in modal logic

## 4. The language

### 4.1 Symbols

- Agents $J, K \in M$; times $t \in T$; propositions $p \in P$; actions
  $a, b \in A$; desires $d, e \in D$; values $v, w \in V$.
- Each time $t$ is also a **nominal**: $@_t\,\varphi$ says that $\varphi$
  holds at time $t$ (hybrid logic; module `hybrid`, chapter 9 of
  [edoxalang.md](edoxalang.md)).
- For a pair $\langle p, \theta \rangle$ with $\theta \neq 0$, its
  **literal** is
  $$\ell(p, \theta) = \begin{cases} p & \text{if } \theta > 0 \\ \neg p & \text{if } \theta < 0 \end{cases}$$
  and its **strength** is $\lvert \theta \rvert$.

### 4.2 Operators

| Operator | Reading | Logic |
|---|---|---|
| $\mathbf{B}^{\geq r}_J\,\varphi$, $\mathbf{B}^{> r}_J\,\varphi$ | $J$ believes $\varphi$ with strength at least (more than) $r$, for $0 < r \leq 1$ | graded, possibilistic (Section 9) |
| $\mathbf{B}_J\,\varphi := \mathbf{B}^{\geq 1}_J\,\varphi$ | $J$ is certain of $\varphi$ | KD45 |
| $\Diamond_J\,\varphi := \neg\mathbf{B}^{>0}_J\,\neg\varphi$ | $\varphi$ is consistent with $J$'s beliefs: $J$ may assume it | dual of $\mathbf{B}^{>0}_J$ |
| $\Diamond^{\theta}_J\,\varphi := \neg\mathbf{B}^{>\theta}_J\,\neg\varphi$ | $J$ may assume $\varphi$ at caution $\theta$ ([dizzyideas.md](dizzyideas.md)); $\Diamond_J = \Diamond^{0}_J$ | graded dual |
| $[a]_J\,\varphi$, $\langle a \rangle_J\,\varphi$ | after $J$ does $a$, $\varphi$ | deterministic dynamic logic |
| $\mathbf{D}_J\,\varphi$ | $J$ desires $\varphi$ | non-normal (Section 6) |
| $\mathbf{I}_J(\delta)$, $\mathbf{I}_J(a \mid \delta)$ | $J$ intends the end $\delta$; $J$ intends to do $a$ as a means to $\delta$ | primitive, non-normal (Section 6) |
| $\mathbf{Aw}_J\,p$ | $J$ is aware of $p$: $p$ is in $J$'s vocabulary | awareness |
| $\mathrm{Able}_J(a)$ | $a$ is one of $J$'s actions (KARO's ability $\mathbf{A}$) | atom |
| $\mathrm{Des}_J(d)$ | $d$ is one of $J$'s desires | atom |
| $\mathrm{prom}_J(v, d) \bowtie x$, with ${\bowtie} \in \{<, \leq, =, \geq, >\}$ | the degree to which satisfying $d$ promotes $v$, for $J$ | rigid atoms |
| $\mathrm{link}_J(v, d)$ | $J$ relates $d$ and $v$ at all | atom |

$\mathbf{B}$, $\mathbf{D}$ and $\mathbf{I}$ are **three distinct primitive
operators**. Bratman holds that intention is a distinct attitude, not
reducible to belief and desire (Meyer, Broersen & Herzig 2012, §2). This is
unlike Cohen and Levesque, where $\mathbf{I}$ is defined
(module `cl`, chapter 10 of [edoxalang.md](edoxalang.md)).

### 4.3 Abbreviations

For a set $C$ of pairs $\langle p, \theta \rangle$:

$$\mathrm{sat}^S_J(C) \;:=\; \bigwedge_{\langle p, \theta \rangle \in C} \mathbf{B}^{\geq \lvert\theta\rvert}_J\,\ell(p, \theta)
\qquad\qquad
\mathrm{sat}^A_J(C) \;:=\; \bigwedge_{\langle p, \theta \rangle \in C} \Diamond_J\,\ell(p, \theta)$$

The goal formula of a desire $d$, for $J$, is
$$\gamma^J_d \;:=\; \bigwedge_{\langle p, \theta\rangle \in \mathit{Cond}^J_d} \ell(p, \theta).$$

For a set of postconditions $\mathit{Post}$, its set of conditions is
$\mathrm{cond}(\mathit{Post}) := \{\langle p, x \rangle \in \mathit{Post} \mid x \neq 0\}$,
read with $x$ as the threshold.

The exact grade of a belief is
$$\mathbf{B}^{=x}_J\,p \;:=\; \begin{cases}
\mathbf{B}^{\geq x}_J\,p \wedge \neg\mathbf{B}^{>x}_J\,p & \text{if } x > 0 \\
\mathbf{B}^{\geq \lvert x\rvert}_J\,\neg p \wedge \neg\mathbf{B}^{>\lvert x\rvert}_J\,\neg p & \text{if } x < 0 \\
\neg\mathbf{B}^{>0}_J\,p \wedge \neg\mathbf{B}^{>0}_J\,\neg p & \text{if } x = 0
\end{cases}$$

## 5. Definitions 1 to 6 in modal logic

### Definition 1 (The beliefs of an agent)

The four-tuple $\langle W_J, A_J, D_J, V_J \rangle$ becomes four groups of
formulas, all believed by $J$:

| Component | Modal reading |
|---|---|
| $W_J$ | the graded beliefs $\mathbf{B}^{\geq r}_J$ about propositions (Definition 2) |
| $A_J$ | the action modalities $[a]_J$, with preconditions and effects (Definition 3) |
| $D_J$ | the desires $\mathbf{D}_J\,\gamma^J_d$ (Definition 4) |
| $V_J$ | the value atoms $\mathrm{prom}_J(v, d) \bowtie x$ (Definition 5) |

The paper speaks of *beliefs about* desires and values. With positive and
negative introspection, the agent's desires and value links are believed
whenever they hold:
$$\mathbf{D}_J\,\varphi \rightarrow \mathbf{B}_J\,\mathbf{D}_J\,\varphi
\qquad
\neg\mathbf{D}_J\,\varphi \rightarrow \mathbf{B}_J\,\neg\mathbf{D}_J\,\varphi$$
and the same for $\mathrm{prom}_J$ and $\mathrm{link}_J$.

### Definition 2 (Beliefs about the world)

A triple $\langle p, c, t \rangle \in W_J$ becomes
$$@_t\,\mathbf{Aw}_J\,p \;\wedge\; @_t\,\mathbf{B}^{=c}_J\,p .$$

| Certainty | Modal formula at $t$ |
|---|---|
| $c = 1$ | $\mathbf{B}_J\,p$ |
| $c = -1$ | $\mathbf{B}_J\,\neg p$ |
| $0 < c < 1$ | $\mathbf{B}^{\geq c}_J\,p \wedge \neg\mathbf{B}^{>c}_J\,p$ |
| $c = 0$ (no opinion) | $\neg\mathbf{B}^{>0}_J\,p \wedge \neg\mathbf{B}^{>0}_J\,\neg p$, that is, $\Diamond_J\,p \wedge \Diamond_J\,\neg p$ |

$P$, the propositions some agent is aware of at some time, is
$\{p \mid @_t\,\mathbf{Aw}_J\,p \text{ for some } J \in M,\ t \in T\}$.

**Completion.** $W_J$ lists every proposition $J$ is aware of. What it does
not list is excluded explicitly:
$$@_t\,\neg\mathbf{Aw}_J\,p \quad \text{for every } p \text{ with no triple } \langle p, \cdot, t\rangle \in W_J .$$
In Edoxa this is negation as failure. Modal logic is monotonic, so it must be
an axiom ([dizzyideas.md](dizzyideas.md), §1, P5).

### Definition 3 (Beliefs about actions)

For each $\langle a, \mathit{Pre}^J_a, \mathit{Post}^J_a \rangle \in A_J$:

1. **Ability:** $\mathrm{Able}_J(a)$, and $\neg\mathrm{Able}_J(b)$ for every
   other action $b$ (completion).
2. **Performability.**
   - $J$ *believes* that $a$ can be performed at $t$:
     $@_t\,\mathrm{sat}^S_J(\mathit{Pre}^J_a)$.
   - $J$ *may assume* that $a$ can be performed at $t$:
     $@_t\,\mathrm{sat}^A_J(\mathit{Pre}^J_a)$.

   Since $\Diamond_J\,\ell = \neg\mathbf{B}^{>0}_J\,\neg\ell$, a condition with
   $\theta > 0$ can be assumed exactly when $\mathit{cert}^J_p \geq 0$, and one
   with $\theta < 0$ exactly when $\mathit{cert}^J_p \leq 0$, as the paper
   requires.
3. **Effects.** For every $\langle p, x \rangle \in \mathit{Post}^J_a$:
   $$@_t\,[a]_J\,\mathbf{B}^{=x}_J\,p .$$
   The time step is the action: if $J$ does $a$ at $t$, then
   $@_t\,[a]_J\,\varphi \leftrightarrow @_{t+1}\,\varphi$.
4. **Determinism:** $\langle a \rangle_J\,\varphi \leftrightarrow [a]_J\,\varphi$.
   $W^a_J$ is the unique belief state reached by $[a]_J$. A formula
   "$\varphi$ with respect to $W^a_J$" is $[a]_J\,\varphi$.
5. **Frame axioms.** For every $q$ that $a$ does not affect, and every grade
   $r$ of the finite set $G$ of grades in use (Section 9):
   $$\mathbf{B}^{\geq r}_J\,q \rightarrow [a]_J\,\mathbf{B}^{\geq r}_J\,q
   \qquad
   \mathbf{B}^{\geq r}_J\,\neg q \rightarrow [a]_J\,\mathbf{B}^{\geq r}_J\,\neg q$$
   with the same for $\mathbf{B}^{>r}_J$ and their negations.

In the paper, the preconditions say when $J$ believes the action can be
done. They do not restrict $[a]_J$. Whether $a$ can be done is the
proposition $\mathrm{sat}^S_J(\mathit{Pre}^J_a)$, or
$\mathrm{sat}^A_J(\mathit{Pre}^J_a)$, about the current state.

### Definition 4 (Desires of an agent)

For each $\langle d, \mathit{Cond}^J_d \rangle \in D_J$:
$$\mathrm{Des}_J(d) \qquad \mathbf{D}_J\,\gamma^J_d$$
with $\neg\mathrm{Des}_J(e)$ for every other $e$ (completion).

- $J$ believes $d$ is satisfied at $t$: $@_t\,\mathrm{sat}^S_J(\mathit{Cond}^J_d)$.
- $J$ may assume $d$ is satisfied at $t$: $@_t\,\mathrm{sat}^A_J(\mathit{Cond}^J_d)$.

### Definition 5 (Values of an agent)

For each $\langle v, d, x \rangle \in V_J$:
$$\mathrm{link}_J(v, d) \wedge \mathrm{prom}_J(v, d) = x$$
with $\neg\mathrm{link}_J(w, e)$ for every other pair (completion).

The comparisons used by the objections are then rigid atoms:
$\mathrm{prom}_J(v, d) > 0$ ($d$ promotes $v$), $\mathrm{prom}_J(v, d) < 0$
($d$ demotes $v$), $\mathrm{prom}_J(v, d) \leq 0$. Each is false when
$\neg\mathrm{link}_J(v, d)$.

### Definition 6 (Satisfaction, and the presumptive argument)

$$\mathrm{sat}_S(C, W_J) \;\equiv\; \mathrm{sat}^S_J(C)
\qquad
\mathrm{sat}_A(C, W_J) \;\equiv\; \mathrm{sat}^A_J(C)
\qquad
\mathrm{sat}_X(C, W^a_J) \;\equiv\; [a]_J\,\mathrm{sat}^X_J(C)$$

In the model class of Section 9, both are exact on conjunctions:
$\mathrm{sat}^S_J(C)$ is $\mathbf{B}^{\geq r}_J$ of the conjunction when all
thresholds equal $r$, and $\mathrm{sat}^A_J(C) \leftrightarrow \Diamond_J \bigwedge_{\langle p,\theta\rangle \in C}\ell(p,\theta)$
for literals over distinct propositions ([dizzyideas.md](dizzyideas.md),
"Graded beliefs").

**The presumptive argument** of $J$ for $a$, for the desire $d$ and the
value $v$, at $t$:
$$@_t\,\mathrm{AS1}_J(a, d, v) \;:=\;
@_t\Big(\mathrm{Able}_J(a) \;\wedge\; \mathrm{sat}^A_J(\mathit{Pre}^J_a) \;\wedge\; \mathrm{Des}_J(d) \;\wedge\; [a]_J\big(\mathrm{sat}^A_J(\mathit{Cond}^J_d) \wedge \mathrm{sat}^S_J(\mathit{Cond}^J_d)\big) \;\wedge\; \mathrm{prom}_J(v, d) > 0\Big)$$

Since $\mathrm{sat}^S_J(C) \rightarrow \mathrm{sat}^A_J(C)$ (axiom D), the
middle conjunct reduces to $[a]_J\,\mathrm{sat}^S_J(\mathit{Cond}^J_d)$.

**The position** is the tuple $\langle R, a, S, d, v \rangle$ with
$R = \{p \mid \langle p, \theta \rangle \in \mathit{Pre}^J_a\}$ and
$S = \{p \mid \langle p, x \rangle \in \mathit{Post}^J_a\}$. Its content
is
$$\mathrm{sat}^A_J(\mathit{Pre}^J_a) \;\wedge\; [a]_J\Big(\textstyle\bigwedge_{\langle p, x\rangle \in \mathit{Post}^J_a}\mathbf{B}^{=x}_J\,p\Big) \;\wedge\; [a]_J\,\mathrm{sat}^S_J(\mathit{Cond}^J_d) \;\wedge\; \mathrm{prom}_J(v, d) > 0 .$$

What the argument concludes is the subject of the next section.

## 6. Intention, after Bratman

### 6.1 What the argument concludes

AS1 is an argument about **what to do**. In Bratman's terms, it is a
proposal to form an intention: to do $a$ as a means to the end $d$. It is
*presumptive*. It holds unless it is defeated by an objection, and unless the
new intention fails the filter of admissibility:
$$@_t\,\mathrm{AS1}_J(a, d, v) \;\wedge\; @_t\,\mathrm{Adm}_J(a \mid d) \;\mathrel{|\!\sim}\; @_t\,\mathbf{I}_J(a \mid d)$$

Here $\mathrel{|\!\sim}$ is defeasible consequence: the conclusion stands
unless an accepted objection (Section 7) defeats the argument in the
argumentation framework.

### 6.2 The operators of desire and intention

Following Bratman (as summarised by Meyer, Broersen & Herzig 2012, §2):

- **Desire** is a pro-attitude that merely *influences* conduct. Desires
  can conflict: $\mathbf{D}_J\,\varphi \wedge \mathbf{D}_J\,\neg\varphi$ is
  consistent, so $\mathbf{D}$ has **no** axiom D. In
  [dizzyideas.md](dizzyideas.md) desire was KD. This is the correction
  Bratman's theory requires.
- **Intention** is a pro-attitude that *controls* conduct. It comes in
  two forms: an intention for an end, $\mathbf{I}_J(\delta)$, and an
  intention to do $a$ as a means to an end, $\mathbf{I}_J(a \mid \delta)$.
  The second is how intentions form plans, with ends embedding means.

### 6.3 Bratman's properties of intention, as axioms

**(BI1) Intentions are adopted desires.**
$$\mathbf{I}_J(\delta) \rightarrow \mathrm{Des}_J(\delta)$$

**(BI2) Means serve ends.** This is the hierarchy of plans:
$$\mathbf{I}_J(a \mid \delta) \rightarrow \mathbf{I}_J(\delta)$$

**(BI3) Means-end coherence.** The agent may assume that the means can be
done and that they lead to the end:
$$\mathbf{I}_J(a \mid \delta) \rightarrow \mathrm{sat}^A_J(\mathit{Pre}^J_a) \wedge \neg[a]_J\,\neg\mathrm{sat}^A_J(\mathit{Cond}^J_\delta)$$

**(BI4) Consistency, the filter of admissibility.** "It should be possible
to do all that I intend in a world in which my beliefs are true." For the
intentions $\mathbf{I}_J(a_1 \mid \delta_1), \ldots, \mathbf{I}_J(a_n \mid \delta_n)$,
in the order they are held, define
$$\mathrm{Cons}_J\big((a_1 \mid \delta_1), \ldots, (a_n \mid \delta_n)\big) \;:=\;
\big\langle \mathrm{sat}^S_J(\mathit{Pre}^J_{a_1})?\,;\, a_1\,;\, \ldots\,;\, \mathrm{sat}^S_J(\mathit{Pre}^J_{a_n})?\,;\, a_n \big\rangle_J\, \bigwedge_{i=1}^{n} \mathrm{sat}^S_J(\mathit{Cond}^J_{\delta_i})$$
where $\varphi?$ is the test of dynamic logic. Every set of intentions held
is consistent in this sense, and a new intention is **admissible** when it
keeps the set consistent:
$$\mathrm{Adm}_J(b \mid \varepsilon) \;:=\; \mathrm{Cons}_J\big((a_1 \mid \delta_1), \ldots, (a_n \mid \delta_n), (b \mid \varepsilon)\big)$$

**(BI5) No closure under expected side effects (the dentist).** If $J$
intends $a$ for $\delta$ and expects $a$ to bring about $\psi$, it does not
follow that $J$ intends $\psi$:
$$\mathbf{I}_J(a \mid \delta) \wedge \mathbf{B}_J\,[a]_J\,\psi \;\not\vdash\; \mathbf{I}_J(\psi)$$
So $\mathbf{I}$ is not a normal modality. It is interpreted with neighbourhoods
(Section 9). It is consistent: $\neg\big(\mathbf{I}_J(\varphi) \wedge \mathbf{I}_J(\neg\varphi)\big)$.

**(BI6) Inertia, and the three reasons to abandon an intention.** An
intention persists from $t$ to $t+1$ unless its end is believed achieved,
or believed impossible:
$$@_t\,\mathbf{I}_J(\delta) \wedge @_{t+1}\,\neg\mathbf{I}_J(\delta) \;\rightarrow\;
@_{t+1}\big(\mathrm{sat}^S_J(\mathit{Cond}^J_\delta) \vee \mathrm{Imp}_J(\delta)\big)$$
The means go with their end. This is the third reason, abandoning an
intention to which the means are instrumental:
$$@_{t+1}\,\neg\mathbf{I}_J(\delta) \rightarrow @_{t+1}\,\neg\mathbf{I}_J(a \mid \delta)$$
Here $\delta$ is **believed impossible** when it is not believed now, and
no plan of at most $n$ of $J$'s actions reaches it:
$$\mathrm{Imp}_J(\delta) \;:=\; \neg\mathrm{sat}^S_J(\mathit{Cond}^J_\delta) \;\wedge \bigwedge_{\sigma \in \Sigma^n_J} [\sigma]_J\,\neg\mathrm{sat}^S_J(\mathit{Cond}^J_\delta)$$
where $\Sigma^n_J$ is the set of programs
$\mathrm{sat}^S_J(\mathit{Pre}^J_{c_1})?\,;\, c_1\,;\, \ldots\,;\, \mathrm{sat}^S_J(\mathit{Pre}^J_{c_k})?\,;\, c_k$
with $k \leq n$ and $\mathrm{Able}_J(c_i)$. In Edoxa, $n = 6$, the bound of
`plan`.

**(BI7) Intentions are high-level and refined.** $\mathbf{I}_J(a \mid \delta)$
may name an abstract action $a$, refined later into
$\mathbf{I}_J(a_1 \mid a), \ldots, \mathbf{I}_J(a_k \mid a)$ by a method.
Methods are not part of the paper. They are the `method` items of agent
blocks (module `bratman`, chapter 7 of [edoxalang.md](edoxalang.md)).

## 7. The objections in modal logic

Every pre-condition is a formula of $K$'s operators, evaluated at the time
$t$ of the position. Nothing in it refers to $J$'s mind, except the parts of
the position that $J$ has stated: $a$, $d$, $v$, $R$, $S$, and the claimed
conditions $\mathit{Pre}^J_a$ and $\mathit{Post}^J_a$.

To read the objections, note that:
- $K$'s view of $J$'s goal is $\gamma^K_d$, $K$'s own condition for the
  desire $d$;
- $K$'s view of the outcome of $a$ is $[a]_K$, the state $W^a_K$.

### 7.1 A reading of the consequences in CQ2 and CQ5

In objections 2a to 2g and 5, the paper writes
$\mathrm{sat}_X(\mathit{Post}^K_a, W_K)$. Taken literally, this asks whether
$K$'s own postconditions of $a$ hold *now*, before $a$ is done. CQ2 asks
whether the action has *the stated consequences*. So these objections are read
here as asking whether $J$'s stated consequences,
$\mathrm{cond}(\mathit{Post}^J_a)$, hold in $K$'s view of the outcome:
$$\mathrm{Post}^A_K := [a]_K\,\mathrm{sat}^A_K\big(\mathrm{cond}(\mathit{Post}^J_a)\big)
\qquad
\mathrm{Post}^S_K := [a]_K\,\mathrm{sat}^S_K\big(\mathrm{cond}(\mathit{Post}^J_a)\big)$$
This is also how [atkinson/atkinson.edoxa](../atkinson/atkinson.edoxa) implements
them. The literal reading is obtained by replacing
$\mathrm{cond}(\mathit{Post}^J_a)$ with $\mathrm{cond}(\mathit{Post}^K_a)$
and dropping $[a]_K$.

### 7.2 CQ1: Are the believed circumstances true?

| Objection | Pre-condition, in modal logic |
|---|---|
| 1a | $\mathrm{sat}^A_K(\mathit{Pre}^K_a) \wedge \neg\mathrm{sat}^S_K(\mathit{Pre}^K_a)$: $K$ may assume the circumstances, but does not believe them |
| 1b | $\neg\mathrm{sat}^A_K(\mathit{Pre}^K_a)$: some circumstance $\ell$ is believed false, $\mathbf{B}^{>0}_K\,\neg\ell$ |

### 7.3 CQ2: Does the action have the stated consequences?

| Objection | Pre-condition, in modal logic |
|---|---|
| 2a | $\mathrm{Post}^A_K \wedge \neg\mathrm{Post}^S_K$ |
| 2b | $\neg\mathrm{Post}^A_K$ |
| 2c | $\neg\mathrm{Post}^A_K \wedge \neg\exists e\; [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e)$ |
| 2d | $\neg\mathrm{Post}^A_K \wedge [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_d) \wedge \mathrm{prom}_K(v, d) \leq 0$ |
| 2e | $\neg\mathrm{Post}^A_K \wedge [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_d) \wedge \mathrm{prom}_K(v, d) < 0$ |
| 2f | $\neg\mathrm{Post}^A_K \wedge [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_d) \wedge \exists w \neq v\; \mathrm{prom}_K(w, d) > 0$ |
| 2g | $\neg\mathrm{Post}^A_K \wedge [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_d) \wedge \exists w \neq v\; \mathrm{prom}_K(w, d) < 0$ |

$\exists w$ ranges over the finite set $V$ of values, so it abbreviates a
finite disjunction. The same holds for $\exists e$ over $D$ and $\exists b$
over $A$ below.

In 2c, $e$ ranges over *all* of $K$'s desires, as in the paper's "for no
$\langle d, \mathit{Cond}^K_d \rangle$": after $a$, none of $K$'s goals can be
assumed. In 2d to 2g, $d$ is the desire of $J$'s position. Because $[a]_K$ is
deterministic, 2c is equivalent to
$\neg\mathrm{Post}^A_K \wedge \bigwedge_{e}\,[a]_K\,\neg\mathrm{sat}^A_K(\mathit{Cond}^K_e)$.
`atkinson.edoxa` computes it with `goal_possible`.

### 7.4 CQ3: Will the action bring about the desired goal?

The paper's "for no $\langle d, \mathit{Cond}^K_d \rangle$" is read as: for
the desire $d$ of the position, under $K$'s own condition for it.

| Objection | Pre-condition, in modal logic |
|---|---|
| 3a | $[a]_K\,\neg\mathrm{sat}^A_K(\mathit{Cond}^K_d)$ |
| 3b | $[a]_K\,\neg\mathrm{sat}^A_K(\mathit{Cond}^K_d) \wedge \exists e \neq d\; [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e)$ |
| 3c | 3b with $\mathrm{prom}_K(v, e) > 0$ |
| 3d | 3b with $\mathrm{prom}_K(v, e) < 0$ |
| 3e | 3b with $\exists w \neq v\; \mathrm{prom}_K(w, e) > 0$ |
| 3f | 3b with $\exists w \neq v\; \mathrm{prom}_K(w, e) < 0$ |

Since $[a]_K$ is deterministic, $[a]_K\,\neg\varphi \leftrightarrow \neg[a]_K\,\varphi$:
3a says that $a$ does not reach a state in which $K$ may assume $J$'s goal.

### 7.5 CQ4: Does the goal realise the value intended?

| Objection | Pre-condition, in modal logic |
|---|---|
| 4a | $\mathrm{link}_K(v, d) \wedge \mathrm{prom}_K(v, d) \leq 0$ |
| 4b | $\mathrm{link}_K(v, d) \wedge \mathrm{prom}_K(v, d) < 0$ |
| 4c | $\mathrm{link}_K(v, d) \wedge \mathrm{prom}_K(v, d) \leq 0 \wedge \exists w \neq v\; \mathrm{prom}_K(w, d) > 0$ |
| 4d | $\mathrm{link}_K(v, d) \wedge \mathrm{prom}_K(v, d) \leq 0 \wedge \exists w \neq v\; \mathrm{prom}_K(w, d) < 0$ |

### 7.6 CQ5 to CQ7: Alternatives

| Objection | Pre-condition, in modal logic |
|---|---|
| 5 | $\exists b \neq a\; \big(\mathrm{Able}_K(b) \wedge \mathrm{sat}^A_K(\mathit{Pre}^K_b) \wedge [b]_K\,\mathrm{sat}^A_K(\mathrm{cond}(\mathit{Post}^J_a))\big)$ |
| 6 | $\exists b \neq a\; \big(\mathrm{Able}_K(b) \wedge \mathrm{sat}^A_K(\mathit{Pre}^K_b) \wedge [b]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_d)\big)$ |
| 7a | $\exists b \neq a\; \exists e \neq d\; \big(\mathrm{sat}^A_K(\mathit{Pre}^K_b) \wedge [b]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(v, e) > 0\big)$ |
| 7b | $\exists e \neq d\; \big([a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(v, e) > 0\big)$ |

### 7.7 CQ8 to CQ10: Side effects

| Objection | Pre-condition, in modal logic |
|---|---|
| 8 | $\exists e \neq d\; \big([a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(v, e) < 0\big)$ |
| 9 | $\exists e \neq d\; \exists w \neq v\; \big([a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(w, e) < 0\big)$ |
| 10 | $\exists e \neq d\; \exists w \neq v\; \big([a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(w, e) > 0\big)$ |

### 7.8 CQ11: Does doing $a$ preclude another action?

| Objection | Pre-condition, in modal logic |
|---|---|
| 11a | $\exists b\; \exists e \neq d\; \exists w \neq v\; \big(\mathrm{sat}^A_K(\mathit{Pre}^K_a) \wedge [b]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e) \wedge \mathrm{prom}_K(w, e) > 0 \wedge [b]_K\,\neg\mathrm{sat}^A_K(\mathit{Pre}^K_a) \wedge [a]_K\,\neg\mathrm{sat}^A_K(\mathit{Pre}^K_b)\big)$ |
| 11b | $\exists e\; \exists w \neq v\; \big(\mathrm{prom}_K(w, e) > 0 \wedge [a]_K\,\neg\mathrm{sat}^A_K(\mathit{Cond}^K_e)\big)$ |
| 11c | $\neg\exists e\; \exists w \neq v\; \big(\mathrm{prom}_K(w, e) > 0 \wedge [a]_K\,\mathrm{sat}^A_K(\mathit{Cond}^K_e)\big)$ |

### 7.9 CQ12 to CQ16: Possibility and legitimacy

These objections are about what is *absent* from $K$'s beliefs, so they need
the completion axioms of Section 5.

| Objection | Pre-condition, in modal logic |
|---|---|
| 12 | $\neg\mathrm{Able}_K(a)$ |
| 13 | $\exists \langle p, \theta \rangle \in \mathit{Pre}^J_a\; \neg\mathbf{Aw}_K\,p$ |
| 14 | $\exists \langle p, x \rangle \in \mathit{Post}^J_a\; [a]_K\,\neg\mathbf{Aw}_K\,p$ |
| 15 | $\neg\mathrm{Des}_K(d)$ |
| 16 | $\neg\mathrm{link}_K(v, d)$ |

The paper writes the elements of $\mathit{Pre}^J_a$ in objection 13 as triples
$\langle p, \mathit{cert}^J_p, t \rangle$, although Definition 3 makes them
pairs $\langle p, \mathit{threshold}^J_p \rangle$. Only $p$ matters to the
objection. Awareness is what separates objection 13 from objection 1b: a proposition
of certainty $0$ is one $K$ has no opinion about, while a proposition $K$ is
not aware of is not in its vocabulary at all.

## 8. The objections as Bratman's constraints on intention

Read with Section 6, each critical question tests one of Bratman's
conditions for forming the intention $\mathbf{I}_J(a \mid d)$, as $K$ sees
them.

| Critical questions | What they test | Bratman |
|---|---|---|
| CQ1 (1a, 1b) | whether the means can be done | means-end coherence (BI3): $\mathrm{sat}^A(\mathit{Pre}_a)$ |
| CQ2, CQ3 (2a to 3f) | whether the means lead to the end | means-end coherence (BI3): $[a]\,\mathrm{sat}(\mathit{Cond}_d)$ |
| CQ4 (4a to 4d) | whether the end is worth pursuing | the end as a desire (BI1), grounded in values |
| CQ5, CQ6, CQ7a | whether other means, or other ends, are better | deliberation among options. Inertia (BI6) means these objections have force only **before** the intention is formed, or as a reason to reconsider it |
| CQ7b, CQ8, CQ9, CQ10 | the side effects of $a$ | the side effects are **expected**, $\mathbf{B}_K[a]_K\,\mathrm{sat}(\mathit{Cond}_e)$, not intended (BI5). They bear on whether $a$ should be intended; adopting $a$ does not make $J$ intend them |
| CQ11 (11a) | whether $a$ precludes another worthwhile action $b$ | **the filter of admissibility** (BI4): 11a holds exactly when $(a \mid d)$ and $(b \mid e)$ are not consistent in either order: $\neg\mathrm{Cons}_K((a \mid d), (b \mid e)) \wedge \neg\mathrm{Cons}_K((b \mid e), (a \mid d))$, with respect to $\mathrm{sat}^A$ |
| CQ12 to CQ16 | whether the action, the propositions, the goal and the value exist for $K$ at all | the vocabulary of the agent: ability, awareness, desire and value, under completion |

**Example: the dentist.** Suppose $J$ intends to visit the dentist,
$\mathbf{I}_J(\mathit{visit} \mid \mathit{healthy})$, and believes
$\mathbf{B}_J[\mathit{visit}]_J\,\mathit{pain}$. By (BI5), $J$ does not
intend pain. An agent $K$ can still make objection 8 if
$\mathrm{prom}_K(\mathit{comfort}, \mathit{no\_pain}) > 0$ and
$[\mathit{visit}]_K\,\mathrm{sat}^A_K(\gamma^K_{\mathit{pain}})$ with
$\mathrm{prom}_K(\mathit{comfort}, \mathit{pain}) < 0$. The side effect is a
reason against the intention, not part of it.

## 9. Semantics

### 9.1 Graded belief, possibilistically

Following [dizzyideas.md](dizzyideas.md) ("Graded beliefs"), a certainty
$c \in [-1, 1]$ is read as two necessity degrees:
$$N^t_J(p) = \max(c, 0) \qquad N^t_J(\neg p) = \max(-c, 0)$$

At each time $t$, $J$'s beliefs are a possibility distribution $\pi^t_J$
over the valuations $u$ of $P$, with $\max_u \pi^t_J(u) = 1$. It is the
*least specific* distribution compatible with $W_J$ at $t$:
$$\pi^t_J(u) \;=\; \min\Big(\{1\} \cup \{\,1 - N^t_J(\ell) \;\mid\; \ell \in \{p, \neg p\},\ u \not\models \ell\,\}\Big)$$
Necessity and possibility of a formula are
$$N^t_J(\varphi) = 1 - \sup\{\pi^t_J(u) \mid u \not\models \varphi\}
\qquad
\Pi^t_J(\varphi) = \sup\{\pi^t_J(u) \mid u \models \varphi\}$$
and the graded operators are interpreted by
$$t \models \mathbf{B}^{\geq r}_J\,\varphi \iff N^t_J(\varphi) \geq r
\qquad
t \models \mathbf{B}^{>r}_J\,\varphi \iff N^t_J(\varphi) > r$$
Equivalently, $\mathbf{B}^{\geq r}_J$ is the box of the sphere
$R^r_J = \{u \mid \pi^t_J(u) > 1 - r\}$. The spheres are nested, so each
$\mathbf{B}^{\geq r}_J$ is a normal KD modality, and
$\mathbf{B}^{\geq s}_J\,\varphi \rightarrow \mathbf{B}^{\geq r}_J\,\varphi$
for $r \leq s$.

So that the frame axioms are finitely many, the grades are restricted to the
finite set $G$ of the certainties, thresholds and truth values that occur in
the agents' beliefs, together with their absolute values.

**Assumable.** $t \models \Diamond_J\,\varphi$ iff $\Pi^t_J(\varphi) = 1$
iff $N^t_J(\neg\varphi) = 0$. For a literal this is exactly the paper's
assumed satisfaction: $\mathit{cert} \geq 0$ for a positive threshold, and
$\mathit{cert} \leq 0$ for a negative one. The graded
$\Diamond^{\theta}_J\,\varphi$ is $\Pi^t_J(\varphi) \geq 1 - \theta$: for
$\theta > 0$, a more credulous agent may assume more. This is the caution
$\theta$ of [dizzyideas.md](dizzyideas.md), and $\theta = 0$ gives the paper.

**Exactness.** In this model class (least specific distributions, literals
over distinct propositions), $N(\varphi \wedge \psi) = \min(N\varphi, N\psi)$,
$N(p \vee q) = \max(N p, N q)$ and $\Pi(p \wedge q) = \min(\Pi p, \Pi q)$. So
literal-by-literal satisfaction is exact. It is not valid as a general
axiom schema.

### 9.2 Actions, desires, intentions and awareness

- **Actions.** $[a]_J$ maps the belief state at $t$ to the belief state at
  $t+1$ in which the effects of $\mathit{Post}^J_a$ have their new grades
  and all other grades are unchanged. This is a function, so it is
  deterministic, and the frame axioms are valid.
- **Desire and intention.** These are neighbourhood functions
  $\mathcal{N}^D_J$ and $\mathcal{N}^I_J$, which assign to each time a set
  of sets of valuations: $t \models \mathbf{D}_J\,\varphi$ iff
  $\lVert\varphi\rVert \in \mathcal{N}^D_J(t)$, and likewise for
  $\mathbf{I}_J$. No closure condition is imposed on them, so neither
  operator is closed under consequence (BI5). $\mathcal{N}^I_J(t)$ contains
  no two disjoint sets, which makes intentions pairwise consistent.
  $\mathcal{N}^D_J(t)$ has no such condition, so desires may conflict. This
  is the neighbourhood semantics of the BDI-stit logics in Meyer, Broersen &
  Herzig (2012, §4.1).
- **Awareness and the atoms.** $\mathbf{Aw}_J$ is a set of propositions for
  each agent and time. $\mathrm{Able}_J$, $\mathrm{Des}_J$, $\mathrm{link}_J$
  and $\mathrm{prom}_J$ are rigid: they do not change with time.
- **Time.** The times are the moments of a timeline, and the nominal $t$
  names one of them. $@_t\,\varphi$ evaluates $\varphi$ at that moment, as
  in module `hybrid`.

### 9.3 The finite fragment is decidable

The objections quantify only over the finite sets $M$, $A$, $D$, $V$ and $P$.
The grades come from the finite set $G$, and actions are deterministic. So
every pre-condition is a finite formula, which is evaluated on one finite
model per agent. This is model checking, which always terminates. It is the
check suggested in [dizzyideas.md](dizzyideas.md) ("Checking the
translation", option a). A proof that this translation agrees with the Edoxa
implementation for every agent (option b) would need a proof assistant such
as Abella or Lean.

---

# Part III. Comparison with Edoxa

[atkinson/atkinson.edoxa](../atkinson/atkinson.edoxa) implements the paper in Edoxa.
Its `holds/6` gives the pre-condition of each objection. The differences:

| Point | Paper | `atkinson.edoxa` |
|---|---|---|
| Objections implemented | 30 | 30: 2c, 3b, 11b and 11c follow the table of Section 3 (11c: see below) |
| 2d, 4a | $\mathit{prom} \leq 0$, which overlaps with 2e, 4b ($< 0$) | $\mathit{prom} = 0$, so that 2d and 2e (and 4a and 4b) are disjoint |
| 2a, 2b, 2d to 2g, 5 | $\mathrm{sat}_X(\mathit{Post}^K_a, W_K)$ | $J$'s stated consequences in $W^a_K$ (the reading of Section 7.1) |
| 3a to 3f, AS1 | the goal holds after $a$ | the goal holds after $a$ **and did not hold before** (`brings_about`) |
| 3c to 3f | 3b's conditions with the value conditions | `realises_instead`: the goal is not possible after $a$ and another desire $e$ is brought about |
| 13, 14 | $\langle p, \cdot, t\rangle \notin W_K$ | $p$ has no entry in $K$'s beliefs (`has_belief`), which is awareness in Section 7.9 |
| Negative conditions | $\notin$, "for no", "not" | negation as failure; the completion axioms of Section 5 in modal logic |
| Time | $t$, $t+1$ | the belief state before and after `after`; named moments only in module `hybrid` |
| Intention | not in the paper | `agents` (`intend`, `execute`), `bratman` (BI1 to BI7), and the AS1 argument as a proposal for an intention in Section 6.1 |

2c, 3b, 11b and 11c are clauses of `holds/6` that follow the table of Section 3.
They are tested on a small example, [atkinson/objections.edoxa](../atkinson/objections.edoxa).
In *Pierson v. Post* and the diet example, 3b and 11b add objections but change no
ruling; 11c fires only in the diet example, and 2c in neither.

11c needs a reading. The table's condition, "there is no $e$ such that $w \neq v$,
$\mathit{prom}^K_w > 0$ and $\mathrm{sat}_A(\mathit{Cond}^K_e, W^a_K)$", is true
when $K$ has no goal that promotes another value at all. Then 11c would be an
objection to every position, which is not what its argument says: "*if* there is
some other goal, which promotes some other value, then this goal is not
derivable". `atkinson.edoxa` therefore reads the conditional with its antecedent true:
$K$ has some goal that promotes a value other than $v$, and none of them can be
assumed after $a$. 11c then implies 11b.
