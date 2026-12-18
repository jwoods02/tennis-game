# Top Spin 4 findings — summary for Baseline

Snapshot of the research performed on 18 Dec 2026 against a verified retail ISO (SHA-256
`93f3436310632c59334fd5df0f2e7d7a8350e867ce7e354780c871dfbf8f3e5c`, matching the locked
decomp target). See `README.md` for the folder map and `decomp/docs/gameplay/` for the evidence.

## Physics in one page

* **Closed-form flight, not Havok.** Linear drag `k = T/a4` (T 0.04..0.0525, a4 = 0.06 ->
  k = 0.67..0.875 /s) toward a constant spin-drift vector plus gravity: `v' = -k(v - A/T) - g y`.
  Spin enters as three drift scalars (vertical/along/lateral); g = 9.81 m/s², ball radius 4.0 cm,
  max 5 bounces (values in `State.bin` / `Layoutall.bin`).
  Solved analytically: `p(t) = P0 + C(1 - e^-kt) + W_eff t` for each arc.
* **Templates choose the arc.** 37 shot template rows in `Settings.bin`, each with a primary
  solver kind (`DropTime`, `InitialSpeed`, `BounceSpeed`; `AverageSpeed` is a dead stub) and
  secondary blend (`Apogee` included). Flight time is solved by bisection to hit the target and
  clear the net, then quantised to whole 1/60 s ticks; the first bounce snaps to the chosen
  landing target.
* **Net is a curve** per |z|: 86.5 cm centre -> 87.8@100 -> 89.2@200 -> 91.0@300 -> 93.6@400 ->
  95.0@500 -> 97.0@600+ cm; clearance adds ball radius + 1 cm.
* **Bounce** is template-driven: speed loss from vertical spin, spin decay, elevation tilt
  weighted by `|5 spin_a|`, yaw kick from sidespin. Retail `no_sidespin=1` zeros lateral spin on
  every bounce.
* **In/Out/Net/Let is rolled before launch** from per-player error values computed by
  data-driven analyser graphs. An "Out" target is pushed 3 cm past the nearest line; an "In"
  target is clamped at least 75 cm past the net. Physics never decides in/out. This is the
  opposite of Baseline's simulation-determines-outcome principle.
* **Aim** comes from 25 AimingConfig tables, four zones x four quads, QuadEfficiency and
  DeepDeviation (0..310 cm).
* **Timing:** perfect release 20 frames (333 ms) before arrival; stepped quality curve; hold
  auto-commits 12 frames before contact; power ramps over 0..1.25 of 75 frames with tiers
  Finesse < 0.15, Medium 12-52 frames, Powerful >= 53.
* **Movement numbers from root motion:** rush 5.75 m/s, jog ~3.45 m/s, sidesteps ~1.8-3.4 m/s;
  standing start to 1 m: jog 29-41 frames, sprint 43-46 frames, sidesteps 56-62 frames;
  stops travel 22-153 cm in 41-72 frames; reversal overshoot 27-142 cm over 1.5-2.4 s; swing
  blocks movement until the clip's Out window (+36 frames groundstroke, +38 volley).

### Worth borrowing for Baseline

| Idea | Why it fits |
| --- | --- |
| Movement envelope benchmarks | TS4's measured start/stop/reversal times and distances are a realistic reference for Baseline movement presets. |
| Data-driven shot template table | Stroke x tier x situation templates with solver kinds + secondary blend give a tuning layer without touching code. |
| Explicit per-clip contact and exit windows | An `EventRacket` contact point plus "busy until Out event" is a clean animation/gameplay contract. |
| Root motion stored outside the clip | A 2-D root track per take lets clip fit sample where the racket will be at contact. |
| Input details | No stick smoothing (0.4 deadzone only), pre-hit freeze, simple power ramp. |

Not worth copying: TS4's simplified spin-drift flight (Baseline's drag + spin lift + friction
bounce is more physical), the net curve / 4 cm ball radius, and the pre-rolled in/out model.

## Animation engine

* **Two layers:** `AnimationsDB.bin` (3,184 records, qualifier masks, events, move sets,
  314x314 transition matrix, 128 transition rules, selection filter trees) and per-clip Havok
  packfiles. All three Havok codecs (spline, delta, wavelet) decode and export to glTF
  (`decomp/tools/havok/`).
* **Records (0x8C bytes):** FrameCount, SpeedCoef, Setup, Group/SubGroup, NoMirror (gameplay
  clips mirrorable), Tolerancy Up/Down read as fit box, AngleClamp, MaximumOccurrency,
  Id = crc32(name), annotations `EventRacket` (0x3B9AD22E) and `Preparation` (0x7F6C2523),
  segments and `TransitionEvent` list (0x28 bytes: CyclePosition, masks, Position, Duration,
  In/Out).
* **Swing clip selection** (`fn_886D3AD8`): filter by move set/qualifier masks, query lists,
  then arg-min squared geometric fit at warped EventRacket time against the target contact
  point (ball sample + court-frame racket offset; left-handers mirrored). Gates on contact
  window and x/z tolerance box; returns cost and stretch.
* **Contact timing** (`fn_886C72E0`): time-scale the clip so `EventRacket` lands on the planned
  contact frame. No runtime IK or skeletal retargeting; root motion is a 2-D track in
  AnimationsDB rotated by facing.
* **Transitions:** cross-fade bridging clips fixed at 30 clip frames; `Tr_*` clips chosen via
  transition matrix/rules; loop cycle via Cycle_In/Out events; busy signal = frames until first
  Out event.
* **Special swings** via qualifiers: Reach/lunge (193 clips), Spectacular (92), Dive volley
  (4, gates x>-600 cm, skill, ball>60 km/h, contact<45 frames), Fatality put-away (74, FlatPower/
  Finesse, power>0.15, |z|>=300 cm, not AI), Tweener (4), Smash (38), ReflexVolley, FollowNet,
  Miss lists, EOP, etc.
* **Still open** (see `decomp/docs/gameplay/OPEN.md`): sector angle rounding, root-motion
  mirroring, retarget angle tests, request byte +0x56, vivacity source of transition speed,
  undecoded functions `fn_886D5958`, `fn_886D4978`, `fn_886D81A0`, `fn_886DFDB0`, `fn_886E28C8`,
  unnamed hashes, sub-group 70, in-frame ordering, and dynamic gate frequencies (requires play
  data).
