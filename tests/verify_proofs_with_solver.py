import subprocess
import sys

def main():
    rows = []
    with open("build/proven_nodes.tsv", "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            seq, pr = line.split("\t")
            rows.append((seq, int(pr)))

    if not rows:
        print("No proven nodes to verify!", file=sys.stderr)
        sys.exit(1)

    input_data = "\n".join(seq for seq, _ in rows) + "\n"
    proc = subprocess.run(
        ["external/connect4/c4solver.exe"],
        input=input_data,
        text=True,
        capture_output=True,
        check=True,
    )

    out_lines = [ln.strip() for ln in proc.stdout.splitlines() if ln.strip()]
    if len(out_lines) != len(rows):
        print(f"Line count mismatch: sent {len(rows)}, got {len(out_lines)}", file=sys.stderr)
        sys.exit(1)

    agreements = 0
    disagreements = 0
    skipped = 0

    for (seq, pr), out_ln in zip(rows, out_lines):
        parts = out_ln.split()
        if len(parts) < 2:
            skipped += 1
            continue
        score = int(parts[1])
        expected_ok = (pr == 1 and score > 0) or (pr == -1 and score < 0)
        if expected_ok:
            agreements += 1
        else:
            disagreements += 1
            if disagreements <= 5:
                print(f"DISAGREEMENT: seq={seq} mcts_proven={pr} solver_score={score}", file=sys.stderr)

    print("Solver oracle verification of MCTS PROVEN nodes:")
    print(f"  Total proven nodes : {len(rows)}")
    print(f"  Agreements         : {agreements}")
    print(f"  Disagreements      : {disagreements}")
    print(f"  Skipped            : {skipped}")

    if disagreements > 0 or skipped > 0:
        sys.exit(1)

if __name__ == "__main__":
    main()
