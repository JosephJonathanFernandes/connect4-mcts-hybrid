import subprocess

def outcome_sign(score: int) -> int:
    if score > 0:
        return 1
    if score < 0:
        return -1
    return 0

def main():
    rows = []
    with open("data/tune.tsv", "r", encoding="utf-8") as f:
        f.readline()
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) < 5:
                continue
            rows.append((parts[0], int(parts[2]), parts[3], [int(x) for x in parts[4].split()]))

    seqs_input = "\n".join(r[0] for r in rows) + "\n"
    seeds = [42, 43, 44]
    budget_ms = 200.0

    grid = {
        "plain": [(0.7, 4), (1.0, 4), (1.41421356237, 4), (2.0, 4)],
        "tactical": [(0.7, 4), (1.0, 4), (1.41421356237, 4), (2.0, 4)],
        "hybrid": [(0.7, 4), (1.0, 4), (1.41421356237, 4), (1.41421356237, 2)],
    }

    for agent, configs in grid.items():
        print(f"\n=== Tuning {agent} on tune.tsv (N={len(rows)}, budget={budget_ms} ms, seeds={seeds}) ===")
        best = None
        for uct_c, ab_depth in configs:
            pos_blunders = [0.0] * len(rows)
            tot_ms = 0.0
            tot_runs = 0
            for seed in seeds:
                proc = subprocess.run(
                    ["build/eval_cli.exe", agent, str(budget_ms), str(seed), str(ab_depth), str(uct_c)],
                    input=seqs_input,
                    text=True,
                    capture_output=True,
                    check=True,
                )
                lines = [ln.strip() for ln in proc.stdout.splitlines() if ln.strip()]
                for i, ((_, best_out, _, scores), out_ln) in enumerate(zip(rows, lines)):
                    mv_s, el_s, *_ = out_ln.split("\t")
                    mv = int(mv_s)
                    tot_ms += float(el_s)
                    tot_runs += 1
                    if outcome_sign(scores[mv]) < best_out:
                        pos_blunders[i] += 1.0 / len(seeds)
            mean_b = sum(pos_blunders) / len(rows)
            avg_ms = tot_ms / tot_runs
            print(f"  uct_c={uct_c:.3f}, ab_depth={ab_depth}: blunder_rate={100*mean_b:.2f}%, avg_ms={avg_ms:.2f}")
            cand = (mean_b, avg_ms, uct_c, ab_depth)
            if best is None or cand < best:
                best = cand
        print(f"  --> FROZEN {agent}: uct_c={best[2]:.3f}, ab_depth={best[3]} (blunder_rate={100*best[0]:.2f}%, avg_ms={best[1]:.2f})")

if __name__ == "__main__":
    main()
