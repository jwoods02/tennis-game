# Animation review: can the recordings play our rally?

*14 December 2026, measured at `4c623d0`.*

**This study predates the [live recorded rally](animation-plan.md#recorded-rally).** The earlier simulation made players start, stop and set up in ways that few recordings could match. Searching the recordings with one cut helps far more than adding recordings.

This page records the measurements behind that. The [Animation North Star](animation-north-star.md) has the design and [shot preparation](shot-preparation.md) the proposed controls.

## What was compared

- **Recordings:** all 93 full-resolution trials of the [court capture](court-capture.md) source, 763 strokes across 15 players. The game ships 15 of these trials as steps and three as continuous takes.
- **Game:** 217 balls James hit in 16 rally logs from 12 to 14 December.

Pelvis tracks are smoothed over about 0.1 s, so brief acceleration peaks read a little low. The recordings have no ball, so stroke times are estimated from peak hand speed.

## The game moves differently from the recorded players

| | Game | Recorded players |
| --- | --- | --- |
| Peak speed on a ball, median | 5.3 m/s | 3.3 m/s per trial, fastest 4.2 |
| Slower than 0.2 m/s at contact | 67% of balls | 3% of strokes |
| Speed at contact, median | 0.06 m/s | 0.84 m/s |
| Ground covered in 0.5 s from rest | 1.93 m | 1.33 m at best |
| Ground covered in 1 s from rest | 5.13 m | 3.45 m at best |
| Time to cover 2.9 m from rest | 0.65 s | 0.89 s at best |

The game's player sprints, stops dead and swings. The recorded players move through the ball.

The drill is gentler than a match, so 3.3 m/s is not a human ceiling. Match tracking of professional men gives these figures for the widest balls ([Armstrong et al., 2025](https://pmc.ncbi.nlm.nih.gov/articles/PMC11730432/), Table 1):

| | Game | Professionals |
| --- | --- | --- |
| Top speed | 6.4 m/s | 5.5–5.9 m/s |
| Average braking | 22 m/s² | 8.2–9.0 m/s² |
| Acceleration | 21.8 m/s² at the first step, about 13 on average up to top speed | 9.1–9.8 m/s² on average out of a turn |

Top speed is close. Braking is about two and a half times what a professional manages. Acceleration is higher too, though the two figures aren't measured the same way.

## How many balls the recordings can serve

A ball counts as covered when a recorded passage carries the body from where the player was at the opponent's hit to where they were at their own. It must end at a stroke on the correct side, within 25 cm, and start within 0.8 m/s of the player's velocity. Passages can be played 10–15% faster or slower.

| Search | Trials | Balls covered |
| --- | ---: | ---: |
| One unbroken passage | 15 | 18% |
| One unbroken passage | 93 | 31% |
| One cut between matching poses | 15 | 60% |
| One cut between matching poses | 93 | 69% |
| One cut, contact up to 250 ms earlier or later on the ball's flight | 15 | 67% |
| The same, with either wing allowed | 15 | 78% |

As a control, the same search was run on the movement of a recorded player left out of the library. Unbroken passages cover 84% of it with 15 trials and 91% with 93. One cut covers 94%.

**Read these as a ranking, not a forecast.** The test checks where the body travels and the pose at the cut. It does not check how a cut looks, the contact height or where the racket would be. The control comes from the same drill, which flatters it.

### Which balls fail

With one cut and 93 trials, rally balls split as follows.

| Ball | Balls | Covered |
| --- | ---: | ---: |
| Same wing as the previous shot | 81 | 62% |
| Other wing | 53 | 62% |
| 0.6–2.5 m towards the stroke side | 47 | 79% |
| More than 2.5 m towards the stroke side | 79 | 57% |
| Moving away from the stroke side | 6 | 0% |

[Shot preparation](shot-preparation.md#the-first-gap-we-know-about) names a second forehand in a row as the first gap. That holds for unbroken passages, because the drill alternates sides. Once one cut is allowed, the same wing is no harder than the other. Long runs and moving away from the stroke side are the weak spots.

## What the recordings lack

- **An opponent.** Balls were dropped into fixed zones to a metronome, every 2 s for men and 2.5 s for women ([Emmerson et al., 2026](https://journals.plos.org/plosone/article?id=10.1371/journal.pone.0345913)). No split step is timed to an opponent's hit.
- **Depth.** A trial covers a median 1.3 m forward and back, and at most 2.2 m. In professional matches about 30% of movements are short and backward ([Armstrong, 2025](https://api.research-repository.uwa.edu.au/ws/portalfiles/portal/583885825/THESIS_-_DOCTOR_OF_PHILOSOPHY_-_ARMSTRONG_Cameron_Robert_-_2025.pdf)).
- **A racket.** The five points on each hand are too noisy to give a racket face. The palm direction they define changes by a median 5° between samples near contact.
- **Still feet.** A planted forefoot drifts a median 1.9 cm, and 45% drift more than 2.1 cm. Some of that is real pivoting.
- **Volleys, short balls and returns.** Each trial has one serve.

## Method

For each trial we scale the body to the athlete's 82.77 cm leg, smooth the hip midpoint and take strokes at peaks of hand speed relative to the pelvis. A cut joins two passages where a 25-value description of the ankles, hands, hip and shoulder lines and velocity differs by less than a recorded player changes in 100 ms.

[coverage.py](../unreal-prototype/Scripts/coverage.py) repeats the 15-trial rows. It counts a ball when any match qualifies, where this page took only the best-scoring match, so it reports 20% and 64% for the first two. It also checks the path between the two ends, which this page did not. The [animation plan](animation-plan.md#step-1-results) has those results.
