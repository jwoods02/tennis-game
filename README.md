# Baseline

A singles tennis game. The [Three.js prototype](web-prototype/) is playable now and serves as the gameplay reference for engine experiments. No production engine has been chosen.

## Play locally

Use Node 24 or newer and pnpm. From the repository root:

```sh
pnpm --dir web-prototype install --frozen-lockfile
pnpm --dir web-prototype dev --port 5173 --strictPort
```

Open [localhost:5173](http://localhost:5173/). Press Space to start. Move with WASD or the arrows. Hold Space to aim with those same keys, then release in the green. Press **4** to practise volleys or **3** to start a fresh rally session.

## Check the prototype

```sh
pnpm --dir web-prototype test
pnpm --dir web-prototype build
pnpm --dir web-prototype smoke
```

The smoke test needs the dev server on port 5173 and Google Chrome. The other checks run without a browser.

## Project notes

- [Vision](docs/vision.md) and [gameplay](docs/gameplay.md): what we're making and what the player controls.
- [Physics](docs/physics.md) and [animation](docs/animation.md): how a shot works and how to make it look convincing.
- [Playtesting](docs/playtesting.md): what changed after each test and how to interpret the local logs.
- [Engine research](docs/engine-research.md) and [roadmap](docs/roadmap.md): what to try next and how to decide.

Keep each playable version self-contained at the top level. Add `unreal-prototype/` or `unity-prototype/` when an experiment starts, with its own build instructions, dependencies and ignore rules. Keep shared findings in `docs/`. A new engine should never be required to run the web game.
