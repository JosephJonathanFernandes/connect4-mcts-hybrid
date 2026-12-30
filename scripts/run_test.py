import math
import random
import subprocess

def outcome_sign(score: int) -> int:
    if score > 0:
        return 1
    if score < 0:
        return -1
    return 0

def paired_perm_test(diffs: list[float], n_perm: int = 10000, seed: int = 123) -> float:
    rng = random.Random(seed)
    obs = abs(sum(diffs) / len(diffs))
    ge = 0
    for _ in range(n_perm):
        s = sum(d if rng.random() < 0.5 else -d for d in diffs) / len(diffs)
        if abs(s) >= obs - 1e-12:
            ge += 1
    return (ge + 1) / (n_perm + 1)

def bootstrap_ci(vals: list[float], n_boot: int = 5000, seed: int = 456) -> tuple[float, float]:
    rng = random.Random(seed)
    n = len(vals)
    means = []
    for _ in range(n_boot):
        s = sum(vals[rng.randrange(n)] for _ in range(n)) / n
        means.append(s)
    means.sort()
    return means[int(0.025 * n_boot)], means[int(0.975 * n_boot)]

def main():
    rows = []
    with open("data/test.tsv", "r", encoding="utf-8") as f:
        f.readline()
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) < 5:
                continue
            rows.append((parts[0], int(parts[2]), parts[3], [int(x) for x in parts[4].split()]))

    seqs_input = "\n".join(r[0] for r in rows) + "\n"
    seeds = [101, 102, 103]
    budget_ms = 200.0

    frozen = {
        "plain": (0.500, 4),
        "tactical": (0.700, 4),
        "hybrid": (0.700, 2),
    }

    results = {}
    for agent, (uct_c, ab_depth) in frozen.items():
        pos_b = [0.0] * len(rows)
        tot_ms = 0.0
        tot_sims = 0
        early_stops = 0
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
                mv_s, el_s, ttp_s, sims_s, _ = out_ln.split("\t")
                mv = int(mv_s)
                tot_ms += float(el_s)
                tot_sims += int(sims_s)
                tot_runs += 1
                if float(ttp_s) >= 0.0:
                    early_stops += 1
                if outcome_sign(scores[mv]) < best_out:
                    pos_b[i] += 1.0 / len(seeds)
        results[agent] = {
            "pos_b": pos_b,
            "rate": sum(pos_b) / len(rows),
            "avg_ms": tot_ms / tot_runs,
            "sims_per_s": tot_sims / (tot_ms / 1000.0),
            "early_stops": early_stops,
            "tot_runs": tot_runs,
        }

    # Primary comparison: hybrid vs tactical
    diffs = [h - t for h, t in zip(results["hybrid"]["pos_b"], results["tactical"]["pos_b"])]
    mean_diff = sum(diffs) / len(diffs)
    ci_lo, ci_hi = bootstrap_ci(diffs)
    p_val = paired_perm_test(diffs)

    print("=== PRIMARY COMPARISON: hybrid vs tactical on test.tsv (N=848, 200 ms, seeds=[101,102,103]) ===")
    print(f"  hybrid   blunder_rate = {100*results['hybrid']['rate']:.2f}% (avg_ms={results['hybrid']['avg_ms']:.2f}, early_stops={results['hybrid']['early_stops']}/{results['hybrid']['tot_runs']}, sims/s={results['hybrid']['sims_per_s']:.0f})")
    print(f"  tactical blunder_rate = {100*results['tactical']['rate']:.2f}% (avg_ms={results['tactical']['avg_ms']:.2f}, early_stops={results['tactical']['early_stops']}/{results['tactical']['tot_runs']}, sims/s={results['tactical']['sims_per_s']:.0f})")
    print(f"  diff (hybrid - tactical) = {100*mean_diff:+.2f} pp, 95% CI [{100*ci_lo:+.2f}, {100*ci_hi:+.2f}] pp, paired perm p = {p_val:.4f}")

    print("\n=== SECONDARY: plain & tactical/quiet breakdown ===")
    print(f"  plain    blunder_rate = {100*results['plain']['rate']:.2f}% (avg_ms={results['plain']['avg_ms']:.2f}, early_stops={results['plain']['early_stops']}/{results['plain']['tot_runs']}, sims/s={results['plain']['sims_per_s']:.0f})")
    for cat in ["tactical", "quiet"]:
        idx = [i for i, r in enumerate(rows) if r[2] == cat]
        h_r = sum(results["hybrid"]["pos_b"][i] for i in idx) / len(idx)
        t_r = sum(results["tactical"]["pos_b"][i] for i in idx) / len(idx)
        p_r = sum(results["plain"]["pos_b"][i] for i in idx) / len(idx)
        c_diffs = [results["hybrid"]["pos_b"][i] - results["tactical"]["pos_b"][i] for i in idx]
        c_p = paired_perm_test(c_diffs)
        print(f"  [{cat:8s}, N={len(idx)}]: hybrid={100*h_r:.2f}%, tactical={100*t_r:.2f}%, plain={100*p_r:.2f}% | diff(h-t)={100*(h_r-t_r):+.2f} pp, p={c_p:.4f}")

    # Secondary: colour-swapped matches on openings.tsv (50 ms/move)
    openings = []
    with open("data/openings.tsv", "r", encoding="utf-8") as f:
        f.readline()
        for line in f:
            s = line.strip().split("\t")[0]
            if s:
                openings.append(s)
    op_input = "\n".join(openings) + "\n"
    m_proc = subprocess.run(
        ["build/match_cli.exe", "hybrid", "0.700", "2", "tactical", "0.700", "4", "50.0", "101"],
        input=op_input,
        text=True,
        capture_output=True,
        check=True,
    )
    pair_scores = [float(ln.strip()) for ln in m_proc.stdout.splitlines() if ln.strip()]
    mean_sc = sum(pair_scores) / len(pair_scores)
    m_lo, m_hi = bootstrap_ci(pair_scores)
    print(f"\n=== SECONDARY: Colour-swapped match hybrid vs tactical (N={len(pair_scores)} pairs = {2*len(pair_scores)} games, 50 ms/move) ===")
    print(f"  hybrid match score = {100*mean_sc:.2f}% (95% CI [{100*m_lo:.2f}%, {100*m_hi:.2f}%])")

if __name__ == "__main__":
    main()
