# Top Spin 4 — decompilation notes, reference models and extracted gameplay values

A self-contained snapshot of the public Top Spin 4 decompilation research, for agents and
developers working on Baseline. It explains how Top Spin 4 (Xbox 360, 2011) actually works:
ball physics, shot selection, aiming, timing, movement, animation selection and the runtime
engine around them.

**No disc image, executable, archive or other raw game file is in this folder.** It contains
Markdown notes, portable C reference models, decoded gameplay value tables (YAML/JSON/CSV),
extraction tools and a symbol map. Values are readable dumps, not game binaries.

## Provenance

| Snapshot | Upstream | Commit |
| --- | --- | --- |
| `decomp/` | [`g-guthrie/topspin4-decomp`](https://github.com/g-guthrie/topspin4-decomp) | `70fcd75` (11 Dec 2026) |
| `recomp/` | [`shaneomac1337/Top-Spin-4-Recomp`](https://github.com/shaneomac1337/Top-Spin-4-Recomp) | `85ff236` (7 Nov 2026) |

Target disc: title ID `54540859` (`TT-2137`), media ID `60819732`, version `0.0.0.3`.
The decomp hashes that identify the locked baseline are in `decomp/docs/targets.md`.

The upstream documentation is MIT-licensed; that licence does not cover *Top Spin 4* or any
material owned by 2K, Take-Two, PAM Development, Sony or Microsoft. Check the upstream
repository before republishing anything from here.

Paths in the upstream notes (`ref/gameplay/...`, `data/gameplay/...`, `tools/...`,
`docs/...`, `src/xbox360/drafts/...`) resolve inside `decomp/` with the upstream repository
layout preserved. Large parts of the upstream matching-decomp source tree, Ghidra project
files and `work/` build outputs are not copied; the snapshot includes the sections that
describe behaviour and let you reproduce the data extraction.

## Layout

```
topspin/
  README.md                  this index
  FINDINGS.md                short summary of the physics and animation findings
  decomp/
    docs/gameplay/           gameplay engine notes, one per work package + consolidated accounts
    docs/agents/             matching-decomp agent briefs and compiler/idiom notes
    docs/design/ docs/tuning/ docs/port/   retune research, port/asset maps and clip map
    docs/*.md                START_HERE, targets, havok, gameplay-map, disc/data formats, ...
    ref/gameplay/            portable C models: ball, movement, locomotion, anim selection,
                             clip fit, aim, timing, fatigue, rules, player, stats, AI
    src/xbox360/drafts/      readable C drafts for understood but not-yet-matching functions
    data/gameplay/           decoded tables: templates, graphs, animation rules/clips, root
                             motion, players, skills, aim tables, charge table, tunables/ ...
    tools/ts4data/           data extractors/decoders (arc, xbin, templates, anim rules, ...)
    tools/havok/             Havok 5.5 animation/skeleton decoders and glTF exporter
    tools/ts4_*.py tools/xiso.py tools/xdvdfs.py ...   disc/arc/XBin/asset extraction tools
    tests/                   unit tests (synthetic fixtures)
    config/54540859/         symbols.txt and symbols.seed.txt (named function map)
    UPSTREAM-AGENTS.md       upstream repository rules (game-data policy, evidence rules)
    README.md                upstream repository README (progress numbers may differ from
                             the commit snapshot; docs/START_HERE.md is canonical)
  recomp/
    docs/research/           disc/XEX/TU1 inspection, renderer, launcher, oracle notes
    docs/adr/                architecture decisions for the ReXGlue static-recomp port
    docs/agents/             native/codegen debugging notes
    README.md GLOSSARY.md TODO.md
```

## Start here (agents)

Read in this order depending on the question:

1. **Quick overview of the whole engine** — `decomp/docs/gameplay/GAMEPLAY.md` (one shot from
   pad to score, with real numbers and links). Then `FINDINGS.md` in this folder.
2. **Ball physics** — `decomp/docs/gameplay/ball-physics.md` (complete spec) and
   `gp4b.md` (exact solver + shot error), backed by `decomp/ref/gameplay/ball.c`,
   `data/gameplay/ball_templates.yaml` and `ball_trajectories.csv`.
3. **Shot from input** — `controls-and-shot-selection.md`, `input-to-shot.md`,
   `shot-to-template.md`, `decomp/ref/gameplay/shot_select.c`, `data/gameplay/shot_tree.yaml`,
   `aiming.md`, `decomp/ref/gameplay/aim.c`, `data/gameplay/aim_tables.yaml`.
4. **Timing, power, fatigue** — `timing-and-fatigue.md`,
   `decomp/ref/gameplay/timing.c`, `fatigue.c`, `data/gameplay/charge_table.yaml`.
5. **Movement and swing animation** — `movement-and-animation.md`, `gp7.md`,
   `stats-swing-clipfit.md`, `decomp/ref/gameplay/locomotion.c`, `anim_select.c`,
   `clip_fit.c`, `movement.c`, `swing_category.c`, plus
   `data/gameplay/animation_rules.yaml`, `animation_clips.yaml`, `root_motion.yaml`,
   `special_swings.yaml`.
6. **Havok clips, skeletons and data formats** — `decomp/docs/havok.md`,
   `decomp/docs/gameplay/df.md`, `decomp/tools/havok/`, `decomp/tools/ts4data/`.
7. **Stats, skills, AI and graphs** — `stats-coaches-career.md`, `traits-and-skills.md`,
   `movement-and-ai.md`, `ai-inputs.md`, `graphs-decoded.md`,
   `data/gameplay/graphs.yaml`, `player.yaml`, `traits_skills.yaml`.
8. **Tuning and editable values** — `TUNING.md`, `tunables-catalog.md`,
   `data/gameplay/tunables/`, `decomp/tools/ts4data/dump_tunables.py` and
   `patch_tunables.py`.
9. **What is still unknown** — `decomp/docs/gameplay/OPEN.md` (physics, animation and
   naming gaps, with what would settle each one).
10. **Decompilation workflow** — `decomp/docs/START_HERE.md`,
    `decomp/UPSTREAM-AGENTS.md`, `decomp/docs/agents/`, `decomp/docs/gameplay-map.md`,
    `decomp/config/54540859/symbols.txt`.

## Reproducing data locally

The tools are standard-library Python (3.10+). Point them at your own disc image or an
extracted folder; never commit the disc or raw extracted files.

* Extract with your own dump: `python3 decomp/tools/xiso.py list <iso>` then `extract`.
  Read archives directly: `python3 decomp/tools/ts4_arc.py Core.arc --iso <iso> --extract <hash>`.
* Gameplay tables are regenerated by the commands recorded at the top of each
  `decomp/data/gameplay/*.yaml`; the main scripts are in `decomp/tools/ts4data/`.
* Havok skeleton/clip decoding and glTF export: `decomp/tools/havok/` (see
  `decomp/docs/havok.md`; Baked_* archives are in the disc's Core/Global/CutScenes arcs).
* Tests: `cd decomp && python3 -m unittest discover -s tests` (synthetic inputs only).

## Note on Baseline

This snapshot is reference material for `/Users/james/git/game` (Baseline). It does not change
Baseline's own physics or animation code. `FINDINGS.md` records what is worth borrowing and
what deliberately differs — notably Baseline's integrated 240 Hz drag/spin/friction flight
versus Top Spin 4's closed-form constant-drift flight and pre-rolled In/Out/Net/Let outcome.
