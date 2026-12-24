# Acting under duty when the news is late or false

PhD project in artificial intelligence (multi-agent systems) · Draft of 24 December 2026

Supervisor: [name] · University: [name] · Start: [date] · Funding: [to be confirmed]

## The question

**How should a team that is bound by duties act when its information is late, missing or possibly false, and when is it worth spending time to find out?**

After an earthquake, rescuers are bound by rules. Mexican law requires the authorities to help at once; international guidelines ask teams to survey the whole area first. Such duties have deadlines, and they can pull against each other. Meanwhile roads close, the radio fails, and rumours spread.

This happened after the earthquake of 19 September 2017 in central Mexico. People there had to invent [their own ways to check news and discard outdated information](https://arxiv.org/abs/2007.05848), and that work seemed essential to coordinating relief.

A good plan must therefore weigh three things together: what the team wants to achieve, what it is obliged to do and by when, and how far it can trust what it has been told.

## The starting point

You would start from a working prototype, not from an empty page. It is written in Edoxa, a compiled logic programming language for agents developed in this project. It plans for several teams whose actions take time and whose duties have deadlines, and it plans again when something changes. Each team and the headquarters know only what they have seen or been told.

The main case has two teams and three towns in Puebla and Morelos. The towns, hospitals, travel times and damage come from 2017 data. The road closures, the rumours, and some durations and costs are assumed.

One result shows the kind of question we ask. A road closes at 5:25 with a team on it. All three towns are still helped, but the mission ends at different times:

| How the news travels | Mission ends |
|---|---|
| Headquarters are told at once | 13:35 |
| The team finds out and radios | 13:50 |
| The team finds out and has no radio | 15:05 |

The prototype is tested, but its main properties are not proved. Much of its recent code was written with an AI assistant. The version at the start of the PhD will be fixed and documented, so that your contribution is clearly your own.

## Where it fits

Each part of the question has been studied. In a first search we found no work that treats all the parts together.

| Topic | Example | What it covers |
|---|---|---|
| Planning with duties | [Shams et al. (2017)](https://arxiv.org/abs/1701.08306) | One agent; actions with durations; duties with deadlines and penalties |
| Duties under uncertainty | [Gasparini et al. (2018)](https://link.springer.com/article/10.1007/s10458-017-9372-x) | Several agents that see only part of the situation; violations ranked by severity; no deadlines or messages between agents |
| Unreliable communication | [Al-Husseini et al. (2026)](https://arxiv.org/abs/2603.11802) | Cooperating agents with uncertain communication; duties are not mentioned in the abstract |
| Exploring for the team | [Stadler et al. (2023)](https://ojs.aaai.org/index.php/ICAPS/article/view/27250) | Teams on a map where some routes may be blocked |
| Relief with uncertain roads | [Escribano Macias et al. (2020)](https://doi.org/10.1007/s00291-020-00602-z) | Drones that survey the roads while vehicles deliver aid |
| Duties and belief | [Engesser and Ciabattoni (2026)](https://arxiv.org/abs/2610.00668); [Cignarale (2026)](https://arxiv.org/abs/2605.26739) | Logics in which duties depend on what agents believe or know |

We are interested in **teams with timed duties, whose messages can be late, lost or false, and who can choose to go and find out**. Putting these parts together is not a contribution by itself: general models of planning under uncertainty can in principle express them by adding more states, at a high cost.

The contribution must come from treating duties, time and messages directly. That should give at least one of three things: new theory, results that can be proved, or larger problems that can be solved. Your first task is to test this claim with a full literature review, and to change the question if the claim does not hold.

## What you would work on

1. **Theory.** What does it mean to comply with a duty when you do not know whether it applies, or learn of it too late?
2. **Severity.** When may one duty be broken for the sake of another? Penalties that add up let many small violations outweigh a serious one. Ranking violations avoids this, but how should a ranking be weighed against goals and deadlines?
3. **Planning.** Can a planner be proved to find the best plan under such duties, and how large a problem can it handle?
4. **The worth of information.** When should a team leave its work to check a rumour or restore contact? Can it be right to break one duty in order to learn whether another applies?
5. **Disagreement.** What should teams do when they have heard different things?

The last two questions are open on purpose. They are where we expect you to take the project in your own direction.

## A possible plan

| Period | Work | Result |
|---|---|---|
| Year 1 | Literature review; formal definitions; independent reproduction of the prototype’s results | Survey or workshop paper; confirmed research question |
| Year 2 | Proofs of the main properties; comparison with answer set programming and with the norm-governed planner of Gasparini et al., on their harbour protection scenario as well as ours | Paper on the theory and the planner |
| Year 3 | The worth of information; larger scenarios, with advice from emergency services if we can arrange it | Paper on information and duties; thesis |

We would judge the work by its proofs, by comparison with other methods on shared problems, and by how the plans hold up when the assumed numbers change. The theory should not depend on Edoxa, and you may use other tools.

## Who we are looking for

You have, or will soon have, a master’s degree in computer science, artificial intelligence, logic, mathematics or a related field. You enjoy both proofs and programming, because the project needs both.

Experience with logic programming, planning or probability helps. Knowledge of Edoxa, law or disaster response is not expected. Reading Spanish would be useful for the Mexican sources.

## How to apply

Send your CV, your grades and one page on which of the five questions interests you most and how you would begin. Write to [contact] by [deadline].

## References

- Al-Husseini, M., Kochenderfer, M. J., Wray, K. H. (2026). [A Semi-Decentralized Approach to Multiagent Control](https://arxiv.org/abs/2603.11802). Preprint.
- Cignarale, G. (2026). [From Actions to Obligations: A Deontic Action Model Logic](https://arxiv.org/abs/2605.26739). Preprint.
- Engesser, T., Ciabattoni, A. (2026). [A Simple Doxastic Deontic Logic for Norm-Guided Decision Making](https://arxiv.org/abs/2610.00668). PRIMA 2026.
- Escribano Macias, J. J., et al. (2020). [Endogenous stochastic optimisation for relief distribution assisted with unmanned aerial vehicles](https://doi.org/10.1007/s00291-020-00602-z). OR Spectrum 42.
- Flores-Saviaga, C., Savage, S. (2020). [Fighting Disaster Misinformation in Latin America: The #19S Mexican Earthquake Case Study](https://arxiv.org/abs/2007.05848). Personal and Ubiquitous Computing.
- Gasparini, L., Norman, T. J., Kollingbaum, M. J. (2018). [Severity-sensitive norm-governed multi-agent planning](https://link.springer.com/article/10.1007/s10458-017-9372-x). Autonomous Agents and Multi-Agent Systems 32.
- Shams, Z., De Vos, M., Padget, J., Vasconcelos, W. W. (2017). [Practical Reasoning with Norms for Autonomous Software Agents](https://arxiv.org/abs/1701.08306). Engineering Applications of Artificial Intelligence 65.
- Stadler, M., Banfi, J., Roy, N. (2023). [Approximating the Value of Collaborative Team Actions for Efficient Multiagent Navigation in Uncertain Graphs](https://ojs.aaai.org/index.php/ICAPS/article/view/27250). ICAPS 2023.
