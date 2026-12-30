#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace c4 {

constexpr int COLS = 7;
constexpr int ROWS = 6;
constexpr int MAX_MOVES = COLS * ROWS;

// Standard 7x6 bitboard layout with 1 sentinel bit above each column (7 bits/col, 49 bits used).
// Bit index for (col, row) where row=0 is bottom, row=5 is top: col * 7 + row.
class Bitboard {
public:
    Bitboard() = default;

    bool can_play(int col) const {
        return col >= 0 && col < COLS && ((mask_ & top_mask(col)) == 0);
    }

    void play(int col) {
        current_ ^= mask_;
        mask_ |= mask_ + bottom_mask(col);
        ++moves_;
    }

    // Returns true if the player who just moved (previous player) has 4 in a row.
    bool is_previous_player_win() const {
        const uint64_t prev = current_ ^ mask_;
        return has_alignment(prev);
    }

    // Returns true if playing `col` immediately wins for the current player.
    bool is_winning_move(int col) const {
        if (!can_play(col)) return false;
        const uint64_t pos = current_ | ((mask_ + bottom_mask(col)) & column_mask(col));
        return has_alignment(pos);
    }

    bool is_draw() const {
        return moves_ == MAX_MOVES && !is_previous_player_win();
    }

    int moves() const { return moves_; }
    uint64_t current() const { return current_; }
    uint64_t mask() const { return mask_; }

    static bool has_alignment(uint64_t pos) {
        // Horizontal
        uint64_t m = pos & (pos >> (ROWS + 1));
        if (m & (m >> (2 * (ROWS + 1)))) return true;

        // Vertical
        m = pos & (pos >> 1);
        if (m & (m >> 2)) return true;

        // Diagonal / (col+1, row+1 -> +8)
        m = pos & (pos >> (ROWS + 2));
        if (m & (m >> (2 * (ROWS + 2)))) return true;

        // Diagonal \ (col+1, row-1 -> +6)
        m = pos & (pos >> ROWS);
        if (m & (m >> (2 * ROWS))) return true;

        return false;
    }

private:
    uint64_t current_ = 0; // Stones of the player to move
    uint64_t mask_ = 0;    // All stones
    int moves_ = 0;

    static constexpr uint64_t top_mask(int col) {
        return uint64_t(1) << ((ROWS - 1) + col * (ROWS + 1));
    }

    static constexpr uint64_t bottom_mask(int col) {
        return uint64_t(1) << (col * (ROWS + 1));
    }

    static constexpr uint64_t column_mask(int col) {
        return ((uint64_t(1) << ROWS) - 1) << (col * (ROWS + 1));
    }
};

// Slow, explicit array-based board for ground-truth verification of Bitboard.
class ArrayBoard {
public:
    ArrayBoard() {
        for (auto& col : grid_) col.fill(0);
        heights_.fill(0);
    }

    bool can_play(int col) const {
        return col >= 0 && col < COLS && heights_[col] < ROWS;
    }

    void play(int col) {
        const int r = heights_[col]++;
        grid_[col][r] = current_player_;
        current_player_ = 3 - current_player_;
        ++moves_;
    }

    bool is_previous_player_win() const {
        const int prev_player = 3 - current_player_;
        return has_four(prev_player);
    }

    bool has_four(int player) const {
        // Horizontal
        for (int c = 0; c <= COLS - 4; ++c) {
            for (int r = 0; r < ROWS; ++r) {
                if (grid_[c][r] == player && grid_[c + 1][r] == player &&
                    grid_[c + 2][r] == player && grid_[c + 3][r] == player) {
                    return true;
                }
            }
        }
        // Vertical
        for (int c = 0; c < COLS; ++c) {
            for (int r = 0; r <= ROWS - 4; ++r) {
                if (grid_[c][r] == player && grid_[c][r + 1] == player &&
                    grid_[c][r + 2] == player && grid_[c][r + 3] == player) {
                    return true;
                }
            }
        }
        // Diagonal /
        for (int c = 0; c <= COLS - 4; ++c) {
            for (int r = 0; r <= ROWS - 4; ++r) {
                if (grid_[c][r] == player && grid_[c + 1][r + 1] == player &&
                    grid_[c + 2][r + 2] == player && grid_[c + 3][r + 3] == player) {
                    return true;
                }
            }
        }
        // Diagonal \ (col+1, row-1)
        for (int c = 0; c <= COLS - 4; ++c) {
            for (int r = 3; r < ROWS; ++r) {
                if (grid_[c][r] == player && grid_[c + 1][r - 1] == player &&
                    grid_[c + 2][r - 2] == player && grid_[c + 3][r - 3] == player) {
                    return true;
                }
            }
        }
        return false;
    }

    int moves() const { return moves_; }

private:
    std::array<std::array<int, ROWS>, COLS> grid_{};
    std::array<int, COLS> heights_{};
    int current_player_ = 1;
    int moves_ = 0;
};

} // namespace c4
