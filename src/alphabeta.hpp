#pragma once

#include "board.hpp"

#include <algorithm>
#include <array>

namespace c4 {

enum class ProofResult : int8_t {
    PROVEN_LOSS = -1,
    UNKNOWN = 0,
    PROVEN_WIN = 1
};

namespace detail {

constexpr std::array<int, COLS> MOVE_ORDER = {3, 2, 4, 1, 5, 0, 6};

inline ProofResult alphabeta_impl(const Bitboard& pos, int depth, int alpha, int beta) {
    // Check if current player has an immediate winning move
    for (int col : MOVE_ORDER) {
        if (pos.is_winning_move(col)) {
            return ProofResult::PROVEN_WIN;
        }
    }

    // If board is full (draw) or depth limit reached, we cannot prove a forced win/loss.
    if (pos.moves() >= MAX_MOVES || depth <= 1) {
        return ProofResult::UNKNOWN;
    }

    int best = -1; // -1 = PROVEN_LOSS, 0 = UNKNOWN, 1 = PROVEN_WIN
    for (int col : MOVE_ORDER) {
        if (!pos.can_play(col)) continue;
        Bitboard next = pos;
        next.play(col);
        // Negamax: negate child's result
        const ProofResult child = alphabeta_impl(next, depth - 1, -beta, -alpha);
        const int score = -static_cast<int>(child);
        if (score > best) best = score;
        if (best > alpha) alpha = best;
        if (alpha >= beta) break;
    }

    if (best == 1) return ProofResult::PROVEN_WIN;
    if (best == -1) return ProofResult::PROVEN_LOSS;
    return ProofResult::UNKNOWN;
}

inline ProofResult minimax_impl(const Bitboard& pos, int depth) {
    for (int col = 0; col < COLS; ++col) {
        if (pos.is_winning_move(col)) {
            return ProofResult::PROVEN_WIN;
        }
    }

    if (pos.moves() >= MAX_MOVES || depth <= 1) {
        return ProofResult::UNKNOWN;
    }

    bool all_lose = true;
    for (int col = 0; col < COLS; ++col) {
        if (!pos.can_play(col)) continue;
        Bitboard next = pos;
        next.play(col);
        const ProofResult child = minimax_impl(next, depth - 1);
        if (child == ProofResult::PROVEN_LOSS) {
            return ProofResult::PROVEN_WIN;
        }
        if (child == ProofResult::UNKNOWN) {
            all_lose = false;
        }
    }

    return all_lose ? ProofResult::PROVEN_LOSS : ProofResult::UNKNOWN;
}

} // namespace detail

inline ProofResult prove_alphabeta(const Bitboard& pos, int depth) {
    if (pos.is_previous_player_win()) return ProofResult::PROVEN_LOSS;
    if (depth <= 0 || pos.moves() >= MAX_MOVES) return ProofResult::UNKNOWN;
    return detail::alphabeta_impl(pos, depth, -1, 1);
}

inline ProofResult prove_minimax(const Bitboard& pos, int depth) {
    if (pos.is_previous_player_win()) return ProofResult::PROVEN_LOSS;
    if (depth <= 0 || pos.moves() >= MAX_MOVES) return ProofResult::UNKNOWN;
    return detail::minimax_impl(pos, depth);
}

} // namespace c4
