#include "../src/alphabeta.hpp"
#include "../src/board.hpp"

#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main() {
    std::ifstream f1("data/tune.tsv");
    std::ifstream f2("data/test.tsv");
    assert(f1.is_open() && f2.is_open());

    int checked = 0;
    int tac_count = 0;
    int qui_count = 0;
    int trap_count = 0;

    auto process_file = [&](std::ifstream& f) {
        std::string line;
        std::getline(f, line); // header
        while (checked < 1000 && std::getline(f, line)) {
            if (line.empty()) continue;
            std::istringstream iss(line);
            std::string seq, cat;
            int plies, out;
            iss >> seq >> plies >> out >> cat;

            c4::Bitboard pos;
            for (char ch : seq) {
                if (ch >= '1' && ch <= '7') pos.play(ch - '1');
            }

            // Exact ply bound:
            // - Any legal move wins within 5 plies: prove_minimax(pos, 5) == PROVEN_WIN
            // - Any legal move is a trap (child is PROVEN_WIN for opponent within 4 plies):
            //   prove_minimax(child, 4) == PROVEN_WIN
            bool mm_tactical = (c4::prove_minimax(pos, 5) == c4::ProofResult::PROVEN_WIN);
            bool has_trap = false;
            for (int col = 0; col < c4::COLS; ++col) {
                if (!pos.can_play(col)) continue;
                c4::Bitboard child = pos;
                child.play(col);
                if (c4::prove_minimax(child, 5) == c4::ProofResult::PROVEN_WIN) {
                    has_trap = true;
                    mm_tactical = true;
                }
            }
            if (has_trap) ++trap_count;

            const bool solver_tactical = (cat == "tactical");
            if (mm_tactical != solver_tactical) {
                std::cerr << "Tactical bound mismatch at seq=" << seq
                          << " plies=" << plies
                          << " solver=" << solver_tactical
                          << " minimax=" << mm_tactical << "\n";
                return false;
            }
            if (solver_tactical) ++tac_count;
            else ++qui_count;
            ++checked;
        }
        return true;
    };

    if (!process_file(f1)) return 1;
    if (!process_file(f2)) return 1;

    std::cout << "Tactical bound vs plain minimax PASSED\n"
              << "  Positions checked : " << checked << "\n"
              << "  Tactical          : " << tac_count << " (with real traps: " << trap_count << ")\n"
              << "  Quiet             : " << qui_count << "\n";
    return 0;
}
