# Connect Four MCTS-Minimax Hybrid

Empirical study of whether adding a shallow alpha-beta check to UCT MCTS reduces blunders in Connect Four at equal time per move. MCTS-minimax hybrids are already studied (Baier & Winands); this repository claims no novelty.

See [RESULTS.md](RESULTS.md) for the full write-up, frozen settings, primary/secondary results, and limitations.

## Summary
- **Primary comparison (`hybrid` vs `tactical`, `test.tsv`, `N=848`, `200 ms` cap, seeds `[101, 102, 103]`)**:
  - `hybrid`: `8.22%` blunder rate (`avg_ms=140.43`, `early_stops=854/2544`, `sims/s=145,191`)
  - `tactical`: `9.47%` blunder rate (`avg_ms=144.11`, `early_stops=810/2544`, `sims/s=278,366`)
  - Difference: `-1.26 pp` (95% CI `[-2.44, -0.08] pp`, paired permutation `p = 0.0361`).
- **Colour-swapped matches (`openings.tsv`, `60` pairs = `120` games, `50 ms/move`)**:
  - `hybrid` vs `tactical`: `54.17%` (95% CI `[48.33%, 60.00%]`).

## Credits & Development Note
- **MCTS-Minimax Hybrids**: Baier & Winands.
- **Ground-Truth Oracle**: Pascal Pons' Connect Four solver (`external/connect4`, AGPL-3.0, not committed to this repository). `-1000` denotes an illegal column.
- **Development**: Much of the code was written with an AI coding agent, directed and verified through staged tests (1,000,000-position bitboard vs. array check, alpha-beta vs. minimax equivalence, solver-oracle proof verification, and a single frozen run on `test.tsv` at the 200 ms cap chosen after the `tune.tsv` pilot).
