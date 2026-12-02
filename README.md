# Logos Ski

A downhill ski run for Logos Basecamp. The hill is snow, with piles you can ski through. Trees stand in small forests, with paths between them wide enough to ski, including a jump. A tree on the snow wipes you out. Lambda marks are bonuses, kept clear of the trees: a small one is worth some points, and a big one is worth several times more. Ramps launch you, and space is a hop. While you are in the air you pass over trees. Landing on a tree still wipes you out.

## Install in Basecamp

1. Settings → Package Repositories → Add a repository.
2. Paste this link:

```
https://raw.githubusercontent.com/uNexpectedR/logos-ski/main/logos-repo.json
```

3. In Package Manager, install **Logos Ski** (the newest version listed).
4. Open it from Apps Inspector.
5. To update, refresh that repository and install the newest version. The paste link stays the same.

The leaderboard lists a name and a score for everyone who plays. A saved score travels on Logos Delivery together with the recorded run, and every install replays that run before listing it, so a score can't be made up. A run that isn't seeded from public randomness (no internet) can be played but not saved.

## Controls

- Left / Right — steer
- Up — slow down
- Down — speed up
- Space — hop
- Shift+Left / Shift+Right — a short dash that way
- R — finish the run; again for a new one
- Click the slope if the keys do not respond

Hitting a tree on the snow wipes you out. You get back up. Collecting a lambda gives a boost, and its points count once your computer has found a small proof of work for it, usually within seconds. If a chaser reaches you, the run ends.

## Run locally

```bash
nix run
```

That launches this module in the Logos Basecamp standalone app.

## Making it easier or harder

The numbers that matter are named at the top of `core/src/ski.h`.

| To make it easier | Change |
|---|---|
| The chasers come later | raise `kAgentFrom`, `kOpsFrom` (metres) |
| They catch up more slowly | lower `kAgentGain`, `kOpsGain` |
| They are easier to dodge | lower `kAgentSide`, `kOpsSide` |
| More lambdas | raise `kLambdaPercent`; more big ones: `kBigPercent` |
| Lambdas are easier to catch | raise `kSmallReach`, `kBigReach` |
| A lambda saves you for longer | raise `kSmallBoost`, `kBigBoost` |
| Fewer trees | raise `kEmptyPercent` |

Go the other way for harder. Chasers gain on your own speed but not on a boost, so lambdas are how you get away, and the boost numbers matter most.

After a change:

1. Raise `kRulesVersion` by one. A recorded run only replays under the rules it was played with, so old scores leave the board.
2. Run `core/test/run.sh`. It prints how long a simple bot lasts and what it scores.
3. Build the verifier again (`verifier/build.sh`) and publish it: its hash changes with the rules.

## How it is built

The game is on [gamekit](https://github.com/vpavlin/gamekit), the Logos game SDK.

- `core/` — the rules (`src/ski.cpp`), the module, and `gk/`, a copy of the SDK
- `qml/` — the view: it draws what the core sends, and steers
- `verifier/` — the same rules as WebAssembly, so others can check a score

`core/test/run.sh` runs the tests; it needs a gamekit checkout next to this repository.
