#include "../src/board.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <vector>

namespace {

void test_explicit_wins() {
    // Horizontal
    {
        c4::Bitboard bb;
        c4::ArrayBoard ab;
        int seq[] = {0, 0, 1, 1, 2, 2, 3};
        for (int c : seq) {
            bb.play(c);
            ab.play(c);
        }
        assert(bb.is_previous_player_win());
        assert(ab.is_previous_player_win());
    }
    // Vertical
    {
        c4::Bitboard bb;
        c4::ArrayBoard ab;
        int seq[] = {0, 1, 0, 1, 0, 1, 0};
        for (int c : seq) {
            bb.play(c);
            ab.play(c);
        }
        assert(bb.is_previous_player_win());
        assert(ab.is_previous_player_win());
    }
    // Diagonal /
    {
        c4::Bitboard bb;
        c4::ArrayBoard ab;
        // P1 at (0,0), (1,1), (2,2), (3,3)
        int seq[] = {0, 1, 1, 2, 3, 2, 2, 3, 3, 5, 3};
        for (int c : seq) {
            bb.play(c);
            ab.play(c);
        }
        assert(bb.is_previous_player_win());
        assert(ab.is_previous_player_win());
    }
    // Diagonal \ (col+1, row-1)
    {
        c4::Bitboard bb;
        c4::ArrayBoard ab;
        // P1 at (0,3), (1,2), (2,1), (3,0)
        int seq[] = {3, 2, 2, 1, 0, 1, 1, 0, 0, 5, 0};
        for (int c : seq) {
            bb.play(c);
            ab.play(c);
        }
        assert(bb.is_previous_player_win());
        assert(ab.is_previous_player_win());
    }
}

} // namespace

int main() {
    test_explicit_wins();

    constexpr int NUM_POSITIONS = 1000000;
    std::mt19937_64 rng(42);

    int tested = 0;
    int wins_matched = 0;
    int wins_horiz = 0;
    int wins_vert = 0;
    int wins_diag_slash = 0;
    int wins_diag_backslash = 0;
    int games_played = 0;

    while (tested < NUM_POSITIONS) {
        c4::Bitboard bb;
        c4::ArrayBoard ab;
        ++games_played;

        while (tested < NUM_POSITIONS) {
            int legal[c4::COLS];
            int n_legal = 0;
            for (int c = 0; c < c4::COLS; ++c) {
                const bool bb_ok = bb.can_play(c);
                const bool ab_ok = ab.can_play(c);
                if (bb_ok != ab_ok) {
                    std::cerr << "can_play mismatch at col " << c << "\n";
                    return 1;
                }
                if (bb_ok) legal[n_legal++] = c;
            }
            if (n_legal == 0) break;

            const int col = legal[rng() % n_legal];
            const bool is_win_move = bb.is_winning_move(col);

            bb.play(col);
            ab.play(col);

            const bool bb_win = bb.is_previous_player_win();
            const bool ab_win = ab.is_previous_player_win();
            if (bb_win != ab_win) {
                std::cerr << "Win mismatch at tested=" << tested << "\n";
                return 1;
            }
            if (is_win_move != bb_win) {
                std::cerr << "is_winning_move mismatch at tested=" << tested << "\n";
                return 1;
            }
            if (bb_win) {
                ++wins_matched;
                const int prev_p = 3 - (ab.moves() % 2 == 1 ? 2 : 1); // 1 if odd moves, 2 if even
                // Check which direction(s) won in ArrayBoard
                // (A single move can occasionally complete two directions simultaneously)
                // We'll count each direction that has 4-in-a-row.
                (void)prev_p;
                // Actually let's check via Bitboard's bitmasks or ArrayBoard:
                const uint64_t prev = bb.current() ^ bb.mask();
                if ((prev & (prev >> 7)) & ((prev & (prev >> 7)) >> 14)) ++wins_horiz;
                if ((prev & (prev >> 1)) & ((prev & (prev >> 1)) >> 2)) ++wins_vert;
                if ((prev & (prev >> 8)) & ((prev & (prev >> 8)) >> 16)) ++wins_diag_slash;
                if ((prev & (prev >> 6)) & ((prev & (prev >> 6)) >> 12)) ++wins_diag_backslash;
            }
            ++tested;
            if (bb_win) break;
        }
    }

    std::cout << "Stage 1 Bitboard vs ArrayBoard test PASSED\n"
              << "  Positions tested   : " << tested << "\n"
              << "  Random games       : " << games_played << "\n"
              << "  Wins matched       : " << wins_matched << "\n"
              << "    Horizontal       : " << wins_horiz << "\n"
              << "    Vertical         : " << wins_vert << "\n"
              << "    Diagonal /       : " << wins_diag_slash << "\n"
              << "    Diagonal \\       : " << wins_diag_backslash << "\n";
    return 0;
}
