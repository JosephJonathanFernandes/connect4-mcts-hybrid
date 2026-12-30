import os
import random
import subprocess
import sys

COLS = 7
ROWS = 6

def mirror_seq(seq: str) -> str:
    return "".join(str(8 - int(c)) for c in seq)

def canonical_board_key(seq: str) -> tuple[int, int]:
    # Simulate 7x6 bitboard for seq and its mirror, return min(key, mirror_key)
    def sim(s: str) -> tuple[int, int]:
        cur = 0
        mask = 0
        for ch in s:
            col = int(ch) - 1
            cur ^= mask
            mask |= mask + (1 << (col * 7))
        return (cur, mask)
    return min(sim(seq), sim(mirror_seq(seq)))

def generate_random_seq(rng: random.Random, min_plies: int, max_plies: int) -> str | None:
    target = rng.randint(min_plies, max_plies)
    heights = [0] * COLS
    grid = [[0] * ROWS for _ in range(COLS)]
    seq = []
    player = 1

    def has_four(p: int) -> bool:
        for c in range(COLS - 3):
            for r in range(ROWS):
                if all(grid[c + i][r] == p for i in range(4)):
                    return True
        for c in range(COLS):
            for r in range(ROWS - 3):
                if all(grid[c][r + i] == p for i in range(4)):
                    return True
        for c in range(COLS - 3):
            for r in range(ROWS - 3):
                if all(grid[c + i][r + i] == p for i in range(4)):
                    return True
        for c in range(COLS - 3):
            for r in range(3, ROWS):
                if all(grid[c + i][r - i] == p for i in range(4)):
                    return True
        return False

    for _ in range(target):
        legal = [c for c in range(COLS) if heights[c] < ROWS]
        if not legal:
            return None
        col = rng.choice(legal)
        r = heights[col]
        heights[col] += 1
        grid[col][r] = player
        seq.append(str(col + 1))
        if has_four(player):
            return None
        player = 3 - player
    return "".join(seq)

def outcome_sign(score: int) -> int:
    if score > 0:
        return 1
    if score < 0:
        return -1
    return 0

def main():
    os.makedirs("data", exist_ok=True)
    rng = random.Random(20261231)

    seen_keys = set()
    candidates = []

    # Generate 7,000 unique midgame candidates (12-26 plies)
    while len(candidates) < 7000:
        seq = generate_random_seq(rng, 12, 26)
        if seq is None:
            continue
        key = canonical_board_key(seq)
        if key in seen_keys:
            continue
        seen_keys.add(key)
        candidates.append(seq)

    # Query c4solver.exe -a in batches
    input_data = "\n".join(candidates) + "\n"
    proc = subprocess.run(
        ["external/connect4/c4solver.exe", "-a"],
        input=input_data,
        text=True,
        capture_output=True,
        check=True,
    )

    tactical = []
    quiet = []

    for line in proc.stdout.splitlines():
        line = line.strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 8:
            continue
        seq = parts[0]
        scores = [int(x) for x in parts[1:]]
        legal_scores = [s for s in scores if s != -1000]
        if not legal_scores:
            continue
        s_max = max(legal_scores)
        best_out = outcome_sign(s_max)
        # Keep only harder positions: at least one legal move lowers the W/D/L outcome,
        # and at most 2 legal moves keep the best outcome.
        n_best = sum(1 for s in legal_scores if outcome_sign(s) == best_out)
        if not any(outcome_sign(s) < best_out for s in legal_scores) or n_best > 2:
            continue

        plies = len(seq)
        # Exclude positions with an immediate 1-ply winning move
        win_1ply = (43 - (plies + 1)) // 2
        if s_max >= win_1ply:
            continue
        win_thresh = (19 - plies // 2) if (plies % 2 == 0) else (20 - (plies + 1) // 2)
        trap_thresh = 19 - (plies + 1) // 2
        is_tactical = any(s >= win_thresh or s <= -trap_thresh for s in legal_scores)
        row = (seq, len(seq), best_out, "tactical" if is_tactical else "quiet", " ".join(parts[1:]))
        if is_tactical:
            tactical.append(row)
        else:
            quiet.append(row)

    rng.shuffle(tactical)
    rng.shuffle(quiet)

    # Split: 150 tune (up to 75 tactical + 75 quiet), >= 850 test
    n_tune_tac = min(75, len(tactical) // 5)
    n_tune_qui = min(75, len(quiet) // 5)
    tune_rows = tactical[:n_tune_tac] + quiet[:n_tune_qui]
    test_rows = tactical[n_tune_tac:n_tune_tac + 600] + quiet[n_tune_qui:n_tune_qui + 300]
    rng.shuffle(tune_rows)
    rng.shuffle(test_rows)

    def write_tsv(path: str, rows: list):
        with open(path, "w", encoding="utf-8") as f:
            f.write("seq\tplies\toutcome\tcategory\tscores\n")
            for seq, plies, out, cat, sc in rows:
                f.write(f"{seq}\t{plies}\t{out}\t{cat}\t{sc}\n")

    write_tsv("data/tune.tsv", tune_rows)
    write_tsv("data/test.tsv", test_rows)

    # Generate 60 separate match openings (6-10 plies), no duplicates/mirrors with tune/test
    openings = []
    while len(openings) < 60:
        seq = generate_random_seq(rng, 6, 10)
        if seq is None:
            continue
        key = canonical_board_key(seq)
        if key in seen_keys:
            continue
        seen_keys.add(key)
        openings.append(seq)
    with open("data/openings.tsv", "w", encoding="utf-8") as f:
        f.write("seq\tplies\n")
        for seq in openings:
            f.write(f"{seq}\t{len(seq)}\n")

    def summarize(name: str, rows: list):
        tac = sum(1 for r in rows if r[3] == "tactical")
        qui = sum(1 for r in rows if r[3] == "quiet")
        w = sum(1 for r in rows if r[2] == 1)
        d = sum(1 for r in rows if r[2] == 0)
        l = sum(1 for r in rows if r[2] == -1)
        plies = [r[1] for r in rows]
        print(f"{name}: total={len(rows)} (tactical={tac}, quiet={qui}) | W={w} D={d} L={l} | plies={min(plies)}..{max(plies)} (avg {sum(plies)/len(plies):.1f})")

    summarize("tune", tune_rows)
    summarize("test", test_rows)
    print(f"openings: total={len(openings)} (plies 6..10)")

    print("\nExample tactical positions:")
    for r in tactical[:2]:
        print(f"  seq={r[0]} plies={r[1]} outcome={r[2]} scores=[{r[4]}]")
    print("Example quiet positions:")
    for r in quiet[:2]:
        print(f"  seq={r[0]} plies={r[1]} outcome={r[2]} scores=[{r[4]}]")

if __name__ == "__main__":
    main()
