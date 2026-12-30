# Connect Four MCTS-Minimax Hybrid: Project Plan & Rules

## 1. Research Question
At equal time per move, does adding a shallow alpha-beta check to MCTS reduce blunders in Connect Four, and in which positions?
- MCTS-minimax hybrids are already studied (Baier and Winands). Claim no novelty.
- Report negative results as they are and never invent numbers.

## 2. Environment & Constraints
- **OS / Hardware**: CPU-only Windows laptop.
- **Languages**: C++17 for the engine, Python for analysis.
- **Compiler**: 64-bit MinGW-w64 (`C:\msys64\ucrt64\bin\g++.exe`, GCC `16.2.0`, `x86_64-w64-mingw32`) with `-std=c++17 -O3 -Wall -Wextra -Werror`. Build scripts prepend `C:\msys64\ucrt64\bin` to `PATH` for that session only (never modifying system `PATH`, never using `C:\MinGW`).
- **Repository**: Fresh repository at `c:\Users\Joseph\Desktop\projects\connect4-mcts-hybrid`. No code or data copied from earlier projects. Do not create a remote or push without asking.

## 3. Agents
All three agents share one codebase and differ only in these features:
1. **`plain`**: UCT MCTS with random rollouts.
2. **`tactical`**: UCT MCTS with rollouts that take an immediate win or block.
3. **`hybrid`**: UCT MCTS plus a shallow alpha-beta proof of forced wins and losses at chosen nodes.
   - **When the check runs**: Once upon node expansion (when a new node is created in the MCTS tree), and at the root if not yet checked.
   - **Depth**: Configurable `ab_depth` (default `4` plies, tunable on the tune set).
   - **Semantics**: Returns only `PROVEN_WIN`, `PROVEN_LOSS`, or `UNKNOWN` (reaching the depth limit is `UNKNOWN`, never a draw).
   - **Propagation**: One winning move (child is `PROVEN_LOSS`) proves a `PROVEN_WIN` for the parent; `PROVEN_LOSS` requires every legal child to be `PROVEN_WIN`.
   - **Early stop**: All three agents (`plain`, `tactical`, `hybrid`) propagate terminal proofs (`PROVEN_WIN` / `PROVEN_LOSS`) up the tree and stop immediately when the root becomes proven, recording `time_to_proof_ms` and actual `elapsed_ms` used. `hybrid` additionally runs shallow alpha-beta at newly expanded nodes.
- **Time cap**: All agents get the same time cap. Report actual time used, and how often early-stop happens.
- **Tactical vs. Quiet definition (solver-only)**: Using Pascal Pons' solver (`c4solver.exe -a`) scores `s_0..s_6` (`-1000` = illegal) at `plies` plies, with `win_thresh = 19 - plies // 2` (even `plies`) or `20 - (plies + 1) // 2` (odd `plies`), and `trap_thresh = 19 - (plies + 1) // 2`:
  - **`tactical`**: Any legal move wins within 5 plies (`s_c >= win_thresh`), or **any legal move is a trap** where the opponent can force a win within 5 plies from the resulting child (`s_c <= -trap_thresh`).
  - **`quiet`**: Not `tactical` (no legal move wins within 5 plies or allows a 5-ply opponent win), while at least one legal move lowers the win/draw/loss outcome.
   - **Rollout parity**: `hybrid` and `tactical` use the exact same rollout policy; the alpha-beta check is their only difference. Alpha-beta time counts against the move budget.

## 4. Ground Truth
- **Pascal Pons' solver** as a separate process in `external/` (AGPL-3.0, not committed, credited in `README.md`).
- `-1000` means an illegal column.

## 5. Correctness Requirements
- Build a slow array-based win checker first and compare the bitboard implementation against it on **1,000,000 random positions**, including both diagonals.
- Compile with `-Wall -Wextra -Werror`.
- Test that alpha-beta matches plain minimax.
- Test that each MCTS feature (`tactical` immediate win/block, `hybrid` alpha-beta proof) actually triggers, with counts.

## 6. Data & Evaluation Protocol
- Separate **tune** and **test** position sets, with no duplicates or mirrors.
- Before testing, define **"tactical"** and **"quiet"** positions from solver results at a fixed depth, independently of any agent.
- **Blunder** = a move that lowers the win/draw/loss outcome.
- Tune parameters on the **tune** set only, using the same effort for each agent. Freeze parameters, then run the **test** set once.
- Fix one primary comparison (**`hybrid` vs `tactical`**, blunder rate, **`200 ms` cap**, chosen after the `tune` pilot).
- **Unit of analysis**: The **position** is the unit of analysis. Average each agent's blunders over seeds per position, then use a paired permutation test over positions. Do not pool seeds into McNemar.
- **Tuning grid** (6 configurations per agent, equal effort; no further tuning rounds even if a winner is at the edge of the grid):
  - `plain`: `uct_c` in `{0.35, 0.5, 0.7, 1.0, 1.414, 2.0}`
  - `tactical`: `uct_c` in `{0.35, 0.5, 0.7, 1.0, 1.414, 2.0}`
  - `hybrid`: `(uct_c, ab_depth)` in `{(0.5, 2), (0.7, 2), (0.7, 4), (1.0, 4), (1.414, 4), (1.414, 2)}`
- **Tie-break rule**: Lowest blunder rate on `tune.tsv`; ties broken by lower average `elapsed_ms`, then default `uct_c = 1.414`.
- **Frozen settings** (selected from 6-config grid on `tune.tsv`):
  - `plain`: `uct_c = 0.500` (`12.65%` on tune)
  - `tactical`: `uct_c = 0.700` (`9.25%` on tune)
  - `hybrid`: `uct_c = 0.700`, `ab_depth = 2` (`9.73%` on tune)
- **Fixed test parameters**: Test seeds `[101, 102, 103]`; match time budget `50 ms` per move on `data/openings.tsv` (colour-swapped pairs).
- **Secondary analysis**: `tactical` vs `quiet` position breakdown.
- Report:
  - Blunder rate with paired tests
  - Match score with 95% CIs using colour-swapped pairs
  - Simulations per second and actual time used
- Use several seeds. Agents must use the same actual time.

## 7. Staged Execution Plan
Work in stages, show test output after each, and stop for approval:
1. **Stage 0 (Current)**: Initialize repo, verify 64-bit MinGW-w64, write `PLAN.md`, wait for approval.
2. **Stage 1**: Bitboard + slow array-based win checker + 1,000,000 random position verification.
3. **Stage 2**: Minimax / shallow alpha-beta equivalence test + MCTS (`plain`, `tactical`, `hybrid`) + feature trigger count tests.
4. **Stage 3**: Integrate Pascal Pons' solver in `external/` (uncommitted), generate & split tune/test datasets (no duplicates/mirrors), define tactical vs quiet positions.
5. **Stage 4**: Tune parameters on tune set with equal effort, freeze parameters.
6. **Stage 5**: Run frozen test set once (primary comparison: `hybrid` vs `tactical`, fixed time budget, multiple seeds, colour-swapped pairs) and run Python analysis.
