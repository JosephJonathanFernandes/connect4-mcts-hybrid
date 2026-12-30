import math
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

    for budget_ms in [50.0, 200.0, 1000.0]:
        print(f"\n=== Tune (N={len(rows)}), budget={budget_ms} ms, seeds={seeds} ===")
        blunder_sets = {a: [] for a in ["plain", "tactical", "hybrid"]}
        for agent in ["plain", "tactical", "hybrid"]:
            tot_b = 0
            tot_n = 0
            tot_ms = 0.0
            for seed in seeds:
                proc = subprocess.run(
                    ["build/eval_cli.exe", agent, str(budget_ms), str(seed)],
                    input=seqs_input,
                    text=True,
                    capture_output=True,
                    check=True,
                )
                lines = [ln.strip() for ln in proc.stdout.splitlines() if ln.strip()]
                b_vec = []
                for (_, best_out, _, scores), out_ln in zip(rows, lines):
                    mv_s, el_s, *_ = out_ln.split("\t")
                    mv = int(mv_s)
                    tot_ms += float(el_s)
                    is_b = outcome_sign(scores[mv]) < best_out
                    b_vec.append(is_b)
                    if is_b:
                        tot_b += 1
                    tot_n += 1
                blunder_sets[agent].append(b_vec)
            print(f"  {agent:8s}: blunders={tot_b}/{tot_n} ({100.0*tot_b/tot_n:.1f}%), avg_ms={tot_ms/tot_n:.2f}")

        # Paired McNemar discordant rate between hybrid and tactical
        n_disc = 0
        n_pairs = 0
        for s_idx in range(len(seeds)):
            for bh, bt in zip(blunder_sets["hybrid"][s_idx], blunder_sets["tactical"][s_idx]):
                n_pairs += 1
                if bh != bt:
                    n_disc += 1
        p_disc = n_disc / n_pairs
        delta = 0.03
        # McNemar sample size for 80% power, alpha=0.05
        n_req = ((1.96 * math.sqrt(p_disc) + 0.8416 * math.sqrt(max(1e-9, p_disc - delta * delta))) ** 2) / (delta * delta)
        print(f"  Discordant (hybrid vs tactical): {n_disc}/{n_pairs} ({100*p_disc:.2f}%) -> McNemar N_req (3pp, 80% power) = {int(math.ceil(n_req))}")

if __name__ == "__main__":
    main()
