import subprocess
import sys

def is_tactical(plies: int, scores: list[int]) -> bool:
    legal = [s for s in scores if s != -1000]
    t = (43 - (plies + 4)) // 2
    return any(s >= t or s <= -t for s in legal)

def main():
    # Hand-checked positions:
    # 1. Immediate 1-ply win for P1: 121212 (col 1 has 3 P1 stones, col 1 wins on ply 7)
    # 2. Trap position: 4444432 -> let's query c4solver.exe -a on both and verify threshold
    cases = [
        ("121212", True, "immediate 1-ply win"),
        ("4444", False, "early quiet position (no 4-ply win/loss)"),
    ]
    inp = "\n".join(c[0] for c in cases) + "\n"
    proc = subprocess.run(
        ["external/connect4/c4solver.exe", "-a"],
        input=inp,
        text=True,
        capture_output=True,
        check=True,
    )
    for (seq, expected, desc), line in zip(cases, proc.stdout.splitlines()):
        parts = line.strip().split()
        scores = [int(x) for x in parts[1:]]
        got = is_tactical(len(seq), scores)
        assert got == expected, f"Failed {desc}: seq={seq} got={got} expected={expected} scores={scores}"
        print(f"OK [{desc}]: seq={seq} plies={len(seq)} tactical={got}")

    # 3. Synthetic trap check: plies=16 -> T = (43 - 20)//2 = 11.
    #    Best move is +4 (quiet), one trap move is -11 (opponent wins in 4 plies) -> tactical=True.
    assert is_tactical(16, [4, 2, -11, 0, 1, -2, 3]) is True
    #    If worst move is -10 (> -11), no 4-ply win/loss -> tactical=False.
    assert is_tactical(16, [4, 2, -10, 0, 1, -2, 3]) is False
    print("OK [synthetic trap threshold]: T=11 at plies=16")

if __name__ == "__main__":
    main()
