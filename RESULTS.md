# Results: Shallow Alpha-Beta Checks in Connect Four MCTS

## 1. Research Question
At equal time per move, does adding a shallow alpha-beta check to UCT MCTS reduce blunders in Connect Four, and in which positions?

MCTS-minimax hybrids are already studied (Baier & Winands). This repository claims no novelty.

## 2. Method & Frozen Settings
- **Agents** (sharing one C++17 codebase in `src/mcts.hpp` and `src/alphabeta.hpp`):
  - `plain`: UCT MCTS with uniform random rollouts.
  - `tactical`: UCT MCTS with rollouts that take an immediate win or block.
  - `hybrid`: UCT MCTS with the same tactical rollout policy, plus a shallow alpha-beta proof (`PROVEN_WIN`, `PROVEN_LOSS`, or `UNKNOWN`) run once on newly expanded nodes and at the root.
- **Early-stop rule**: All three agents propagate terminal proofs up the tree and stop immediately if the root becomes proven, recording actual `elapsed_ms` used.
- **Time cap**: `200.0 ms` per position (chosen after the `tune.tsv` pilot).
- **Frozen settings** (selected from 6 configurations per agent on `data/tune.tsv`, `N=137`, `200 ms`, seeds `[42, 43, 44]`):
  - `plain`: `uct_c = 0.500` (`12.65%` tune blunder rate)
  - `tactical`: `uct_c = 0.700` (`9.25%` tune blunder rate)
  - `hybrid`: `uct_c = 0.700`, `ab_depth = 2` (`9.73%` tune blunder rate)
- **Test set**: `data/test.tsv` (`N=848`: `600` tactical, `248` quiet; `692` wins, `156` draws, `0` losses; `12..26` plies, avg `16.6`), evaluated once with seeds `[101, 102, 103]`. Position is the unit of analysis (blunders averaged over the 3 seeds per position).

## 3. Primary Result (`hybrid` vs `tactical` on `test.tsv`)
- **`hybrid`**: **`8.22%`** blunder rate (`avg_ms = 140.43`, `early_stops = 854/2544`, `sims/s = 145,191`)
- **`tactical`**: **`9.47%`** blunder rate (`avg_ms = 144.11`, `early_stops = 810/2544`, `sims/s = 278,366`)
- **Difference (`hybrid - tactical`)**: **`-1.26 pp`**, 95% bootstrap CI **`[-2.44, -0.08] pp`**, paired permutation **`p = 0.0361`**.

## 4. Secondary Results
- **`plain`** (`test.tsv`): **`10.93%`** blunder rate (`avg_ms = 146.49`, `early_stops = 776/2544`, `sims/s = 199,249`).
- **By position category** (solver-defined before testing):
  - `tactical` (`N=600`): `hybrid = 3.61%`, `tactical = 4.67%`, `plain = 4.94%` | `diff(hybrid - tactical) = -1.06 pp`, `p = 0.0294`.
  - `quiet` (`N=248`): `hybrid = 19.35%`, `tactical = 21.10%`, `plain = 25.40%` | `diff(hybrid - tactical) = -1.75 pp`, `p = 0.3362`.
- **Colour-swapped matches** (`data/openings.tsv`, `N=60` pairs = `120` games, `50 ms/move`):
  - `hybrid` vs `tactical` match score: **`54.17%`** (95% CI **`[48.33%, 60.00%]`**).

## 5. Limitations
- **Small effect**: The `-1.26 pp` difference is smaller than the `3 pp` effect the test set was sized for, and the 95% CI `[-2.44, -0.08] pp` nearly touches zero.
- **No clear match gain**: The `54.17%` match score has a 95% CI (`[48.33%, 60.00%]`) that includes `50%`.
- **No "which positions" conclusion**: `tactical` positions showed a statistically significant difference (`p = 0.0294`) while `quiet` positions did not (`p = 0.3362`), yet `quiet` positions had the larger point estimate (`-1.75 pp` vs `-1.06 pp`); this does not establish a difference between categories.
- **Single setting & filtered positions**: Evaluated at one time cap (`200 ms`, chosen after the `tune` pilot) on midgame positions filtered to have $\le 2$ outcome-preserving moves and no 1-ply wins.
- **Tuning grid edges**: `hybrid` (`ab_depth = 2`) was at the lower depth edge of the tuning grid.

## 6. Credits
- **MCTS-Minimax Hybrids**: Baier, H., & Winands, M. H. M. (prior work; no novelty claimed).
- **Ground-Truth Oracle**: Pascal Pons' Connect Four solver (`external/connect4`, AGPL-3.0, not committed).
