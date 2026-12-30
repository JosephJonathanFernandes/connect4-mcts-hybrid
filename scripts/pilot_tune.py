import subprocess
import sys

def outcome_sign(score: int) -> int:
    if score > 0:
        return 1
    if score < 0:
        return -1
    return 0

def main():
    rows = []
    with open("data/tune.tsv", "r", encoding="utf-8") as f:
        header = f.readline()
        for line in f:
            parts = line.strip().split("\t")
            if len(parts) < 5:
                continue
            seq, plies, out, cat, scores_str = parts[0], int(parts[1]), int(parts[2]), parts[3], parts[4]
            scores = [int(x) for x in scores_str.split()]
            rows.append((seq, out, cat, scores))

    seqs_input = "\n".join(r[0] for r in rows) + "\n"

    for budget_ms in [1.0, 5.0, 15.0]:
        print(f"\n=== Pilot on tune (N={len(rows)}), budget={budget_ms} ms ===")
        for agent in ["plain", "tactical", "hybrid"]:
            proc = subprocess.run(
                ["build/eval_cli.exe", agent, str(budget_ms), "42"],
                input=seqs_input,
                text=True,
                capture_output=True,
                check=True,
            )
            lines = [ln.strip() for ln in proc.stdout.splitlines() if ln.strip()]
            blunders = 0
            early_stops = 0
            total_ms = 0.0
            for (seq, best_out, cat, scores), out_ln in zip(rows, lines):
                mv_s, el_s, ttp_s, sims_s, rr_s = out_ln.split("\t")
                mv = int(mv_s)
                total_ms += float(el_s)
                if float(ttp_s) >= 0.0:
                    early_stops += 1
                if outcome_sign(scores[mv]) < best_out:
                    blunders += 1
            rate = 100.0 * blunders / len(rows)
            avg_ms = total_ms / len(rows)
            print(f"  {agent:8s}: blunders={blunders}/{len(rows)} ({rate:.1f}%), avg_ms={avg_ms:.2f}, early_stops={early_stops}")

if __name__ == "__main__":
    main()
