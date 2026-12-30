#pragma once

#include "alphabeta.hpp"
#include "board.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace c4 {

enum class AgentType {
    PLAIN,
    TACTICAL,
    HYBRID
};

struct MCTSConfig {
    AgentType agent_type = AgentType::HYBRID;
    double uct_c = 1.41421356237;
    int ab_depth = 4;
    int max_simulations = 0; // 0 = unlimited (time budget only)
    uint64_t seed = 42;
};

struct SearchStats {
    int simulations = 0;
    int real_rollouts = 0;
    int proven_node_visits = 0;
    int expansions = 0;
    int unique_nodes = 0;
    int ab_calls = 0;
    int ab_proven_wins = 0;
    int ab_proven_losses = 0;
    double ab_time_ms = 0.0;
    double time_to_proof_ms = -1.0;
    int tactical_wins = 0;
    int tactical_blocks = 0;
    double elapsed_ms = 0.0;
};

class MCTSAgent {
public:
    explicit MCTSAgent(MCTSConfig cfg) : cfg_(cfg), rng_(cfg.seed) {}

    int select_move(const Bitboard& root_pos, double time_limit_ms, SearchStats* stats = nullptr) {
        SearchStats local_stats;
        const auto start = std::chrono::steady_clock::now();

        nodes_.clear();
        nodes_.reserve(16384);
        nodes_.emplace_back(root_pos, -1, -1);

        if (cfg_.agent_type == AgentType::HYBRID) {
            run_ab_check(0, local_stats);
        }

        // If root is already proven, stop immediately
        while (true) {
            const auto now = std::chrono::steady_clock::now();
            const double elapsed = std::chrono::duration<double, std::milli>(now - start).count();
            if (nodes_[0].proven != ProofResult::UNKNOWN && local_stats.time_to_proof_ms < 0.0) {
                if (!nodes_[0].expanded) {
                    expand(0, local_stats);
                }
                local_stats.time_to_proof_ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
                local_stats.elapsed_ms = local_stats.time_to_proof_ms;
                break;
            }
            if ((elapsed >= time_limit_ms && local_stats.simulations > 0) ||
                (cfg_.max_simulations > 0 && local_stats.simulations >= cfg_.max_simulations)) {
                local_stats.elapsed_ms = elapsed;
                break;
            }

            run_iteration(local_stats);
            ++local_stats.simulations;
        }

        local_stats.unique_nodes = static_cast<int>(nodes_.size());
        if (stats) *stats = local_stats;
        return best_root_move();
    }

    ProofResult root_proven() const {
        return nodes_.empty() ? ProofResult::UNKNOWN : nodes_[0].proven;
    }

    template <typename Callback>
    void for_each_proven_node(const std::string& root_seq, Callback&& cb) const {
        if (nodes_.empty()) return;
        std::vector<std::string> seqs(nodes_.size());
        seqs[0] = root_seq;
        for (size_t i = 0; i < nodes_.size(); ++i) {
            if (i > 0) {
                seqs[i] = seqs[nodes_[i].parent] + std::to_string(nodes_[i].move_from_parent + 1);
            }
            if (nodes_[i].proven != ProofResult::UNKNOWN && !nodes_[i].terminal) {
                cb(seqs[i], nodes_[i].proven);
            }
        }
    }

private:
    struct Node {
        Bitboard pos;
        int parent = -1;
        int move_from_parent = -1;
        int visits = 0;
        double value_sum = 0.0; // From perspective of player who JUST moved to reach this node
        bool expanded = false;
        bool terminal = false;
        double terminal_value = 0.0; // From perspective of player who JUST moved
        ProofResult proven = ProofResult::UNKNOWN; // From perspective of player TO MOVE at this node
        int proven_depth = 0; // Plies to proven outcome (0 if terminal at this node)
        std::vector<int> children;

        Node(Bitboard p, int par, int m) : pos(p), parent(par), move_from_parent(m) {}
    };

    MCTSConfig cfg_;
    std::mt19937_64 rng_;
    std::vector<Node> nodes_;

    void run_ab_check(int node_idx, SearchStats& stats, bool propagate = true) {
        Node& n = nodes_[node_idx];
        if (n.terminal || n.proven != ProofResult::UNKNOWN) return;
        ++stats.ab_calls;
        const auto t0 = std::chrono::steady_clock::now();
        const ProofResult res = prove_alphabeta(n.pos, cfg_.ab_depth);
        const auto t1 = std::chrono::steady_clock::now();
        stats.ab_time_ms += std::chrono::duration<double, std::milli>(t1 - t0).count();
        if (res == ProofResult::PROVEN_WIN) {
            n.proven = ProofResult::PROVEN_WIN;
            n.proven_depth = cfg_.ab_depth;
            ++stats.ab_proven_wins;
            if (propagate) propagate_proof(n.parent);
        } else if (res == ProofResult::PROVEN_LOSS) {
            n.proven = ProofResult::PROVEN_LOSS;
            n.proven_depth = cfg_.ab_depth;
            ++stats.ab_proven_losses;
            if (propagate) propagate_proof(n.parent);
        }
    }

    void propagate_proof(int node_idx) {
        while (node_idx >= 0) {
            Node& n = nodes_[node_idx];
            if (n.proven != ProofResult::UNKNOWN || n.children.empty()) break;

            bool any_child_loses = false;
            bool all_children_win = true;
            int min_win_depth = std::numeric_limits<int>::max();
            int max_loss_depth = 0;
            for (int c_idx : n.children) {
                const ProofResult cp = nodes_[c_idx].proven;
                if (cp == ProofResult::PROVEN_LOSS) {
                    any_child_loses = true;
                    min_win_depth = std::min(min_win_depth, 1 + nodes_[c_idx].proven_depth);
                } else if (cp == ProofResult::PROVEN_WIN) {
                    max_loss_depth = std::max(max_loss_depth, 1 + nodes_[c_idx].proven_depth);
                } else {
                    all_children_win = false;
                }
            }

            if (any_child_loses) {
                n.proven = ProofResult::PROVEN_WIN;
                n.proven_depth = min_win_depth;
            } else if (all_children_win) {
                n.proven = ProofResult::PROVEN_LOSS;
                n.proven_depth = max_loss_depth;
            } else {
                break;
            }
            node_idx = n.parent;
        }
    }

    void expand(int node_idx, SearchStats& stats) {
        Node& n = nodes_[node_idx];
        if (n.expanded) return;
        n.expanded = true;
        ++stats.expansions;

        if (n.pos.is_previous_player_win()) {
            n.terminal = true;
            n.terminal_value = 1.0; // Previous player won
            n.proven = ProofResult::PROVEN_LOSS; // Current player lost
            propagate_proof(n.parent);
            return;
        }
        if (n.pos.moves() >= MAX_MOVES) {
            n.terminal = true;
            n.terminal_value = 0.5;
            return;
        }

        const Bitboard parent_pos = nodes_[node_idx].pos;
        for (int col = 0; col < COLS; ++col) {
            if (!parent_pos.can_play(col)) continue;
            Bitboard next = parent_pos;
            next.play(col);
            const int child_idx = static_cast<int>(nodes_.size());
            nodes_.emplace_back(next, node_idx, col);
            nodes_[node_idx].children.push_back(child_idx);

            if (next.is_previous_player_win()) {
                nodes_[child_idx].terminal = true;
                nodes_[child_idx].terminal_value = 1.0;
                nodes_[child_idx].proven = ProofResult::PROVEN_LOSS;
            } else if (next.moves() >= MAX_MOVES) {
                nodes_[child_idx].terminal = true;
                nodes_[child_idx].terminal_value = 0.5;
            } else if (cfg_.agent_type == AgentType::HYBRID) {
                run_ab_check(child_idx, stats, false);
            }
        }
        propagate_proof(node_idx);
    }

    int select_child(int node_idx) {
        const Node& n = nodes_[node_idx];
        // If any child is PROVEN_LOSS (meaning current player wins), pick it immediately
        for (int c_idx : n.children) {
            if (nodes_[c_idx].proven == ProofResult::PROVEN_LOSS) {
                return c_idx;
            }
        }

        const double log_parent = std::log(static_cast<double>(std::max(1, n.visits)));
        int best_child = n.children[0];
        double best_score = -std::numeric_limits<double>::infinity();

        for (int c_idx : n.children) {
            const Node& c = nodes_[c_idx];
            // Avoid proven-losing moves for current player (child PROVEN_WIN) unless all lose
            const double penalty = (c.proven == ProofResult::PROVEN_WIN) ? -1e6 : 0.0;
            if (c.visits == 0) {
                const double score = 1e9 + penalty;
                if (score > best_score) {
                    best_score = score;
                    best_child = c_idx;
                }
                continue;
            }
            const double exploit = c.value_sum / static_cast<double>(c.visits);
            const double explore = cfg_.uct_c * std::sqrt(log_parent / static_cast<double>(c.visits));
            const double score = exploit + explore + penalty;
            if (score > best_score) {
                best_score = score;
                best_child = c_idx;
            }
        }
        return best_child;
    }

    // Returns rollout outcome from perspective of the player who JUST moved to reach `pos`
    double rollout(Bitboard pos, SearchStats& stats) {
        if (pos.is_previous_player_win()) return 1.0;
        if (pos.moves() >= MAX_MOVES) return 0.5;

        bool flip = false; // false = player to move is opponent of `pos`'s previous player
        while (pos.moves() < MAX_MOVES) {
            int chosen = -1;
            if (cfg_.agent_type != AgentType::PLAIN) {
                // 1. Immediate win
                for (int col = 0; col < COLS; ++col) {
                    if (pos.is_winning_move(col)) {
                        chosen = col;
                        ++stats.tactical_wins;
                        break;
                    }
                }
                // 2. Immediate block (if opponent had a winning move on their turn)
                if (chosen == -1) {
                    // Check if any column would be a win for opponent if they could play
                    // Equivalent: flip current_ ^= mask_ temporarily? No, Bitboard::current_ is private.
                    // We can play a dummy? No, we can't mutate. Instead, we can check if opponent wins
                    // by checking if `pos` has a column where playing it blocks?
                    // Actually, let's check: in Connect4, a move `col` is a block if opponent playing `col`
                    // right now would win.
                    // Let's add a helper or check via Bitboard::has_alignment.
                    const uint64_t opp = pos.current() ^ pos.mask();
                    for (int col = 0; col < COLS; ++col) {
                        if (!pos.can_play(col)) continue;
                        const uint64_t col_mask = ((uint64_t(1) << ROWS) - 1) << (col * (ROWS + 1));
                        const uint64_t bot_mask = uint64_t(1) << (col * (ROWS + 1));
                        const uint64_t move_bit = (pos.mask() + bot_mask) & col_mask;
                        if (Bitboard::has_alignment(opp | move_bit)) {
                            chosen = col;
                            ++stats.tactical_blocks;
                            break;
                        }
                    }
                }
            }

            if (chosen == -1) {
                int legal[COLS];
                int n_legal = 0;
                for (int col = 0; col < COLS; ++col) {
                    if (pos.can_play(col)) legal[n_legal++] = col;
                }
                chosen = legal[rng_() % n_legal];
            }

            pos.play(chosen);
            flip = !flip;
            if (pos.is_previous_player_win()) {
                // If flip == true, the player who just won is the player to move at rollout start
                // (i.e. opponent of the player who just moved to reach `pos`), so return 0.0.
                return flip ? 0.0 : 1.0;
            }
        }
        return 0.5;
    }

    void run_iteration(SearchStats& stats) {
        int curr = 0;
        std::vector<int> path;
        path.push_back(0);

        while (nodes_[curr].expanded && !nodes_[curr].terminal && !nodes_[curr].children.empty()) {
            curr = select_child(curr);
            path.push_back(curr);
        }

        if (!nodes_[curr].expanded && !nodes_[curr].terminal) {
            expand(curr, stats);
            if (!nodes_[curr].children.empty()) {
                curr = select_child(curr);
                path.push_back(curr);
            }
        }

        double result = 0.5;
        if (nodes_[curr].terminal || nodes_[curr].proven != ProofResult::UNKNOWN) {
            ++stats.proven_node_visits;
            if (nodes_[curr].terminal) {
                result = nodes_[curr].terminal_value;
            } else {
                // proven == PROVEN_WIN means player TO MOVE wins -> player who JUST moved loses (0.0)
                result = (nodes_[curr].proven == ProofResult::PROVEN_WIN) ? 0.0 : 1.0;
            }
        } else {
            ++stats.real_rollouts;
            result = rollout(nodes_[curr].pos, stats);
        }

        // Backpropagate: `result` is from perspective of player who JUST moved to reach `curr`
        double v = result;
        for (int i = static_cast<int>(path.size()) - 1; i >= 0; --i) {
            Node& n = nodes_[path[i]];
            ++n.visits;
            n.value_sum += v;
            v = 1.0 - v;
        }
    }

    int best_root_move() const {
        const Node& root = nodes_[0];
        if (root.children.empty()) return -1;

        // If any child is PROVEN_LOSS (root wins), pick the fastest winning move (smallest proven_depth)
        int fastest_win_move = -1;
        int min_depth = std::numeric_limits<int>::max();
        for (int c_idx : root.children) {
            const Node& c = nodes_[c_idx];
            if (c.proven == ProofResult::PROVEN_LOSS && c.proven_depth < min_depth) {
                min_depth = c.proven_depth;
                fastest_win_move = c.move_from_parent;
            }
        }
        if (fastest_win_move != -1) return fastest_win_move;

        int best_move = -1;
        int best_visits = -1;
        for (int c_idx : root.children) {
            const Node& c = nodes_[c_idx];
            if (c.proven == ProofResult::PROVEN_WIN) continue;
            if (c.visits > best_visits) {
                best_visits = c.visits;
                best_move = c.move_from_parent;
            }
        }
        if (best_move != -1) return best_move;

        // All children are proven losing; pick the one with most visits
        best_move = nodes_[root.children[0]].move_from_parent;
        for (int c_idx : root.children) {
            if (nodes_[c_idx].visits > best_visits) {
                best_visits = nodes_[c_idx].visits;
                best_move = nodes_[c_idx].move_from_parent;
            }
        }
        return best_move;
    }
};

} // namespace c4
