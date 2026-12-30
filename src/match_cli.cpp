#include "mcts.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

c4::AgentType parse_type(const std::string& s) {
    if (s == "plain") return c4::AgentType::PLAIN;
    if (s == "tactical") return c4::AgentType::TACTICAL;
    return c4::AgentType::HYBRID;
}

// Plays one game from `opening` with agent A as first-to-move from `opening`, B as second.
// Returns 1.0 if A wins, 0.5 if draw, 0.0 if B wins.
double play_game(const std::string& opening,
                 c4::MCTSConfig cfg_a,
                 c4::MCTSConfig cfg_b,
                 double time_ms) {
    c4::Bitboard pos;
    for (char ch : opening) {
        if (ch >= '1' && ch <= '7') pos.play(ch - '1');
    }
    if (pos.is_previous_player_win()) return 0.0;
    if (pos.moves() >= c4::MAX_MOVES) return 0.5;

    bool turn_a = true;
    while (pos.moves() < c4::MAX_MOVES) {
        c4::MCTSAgent agent(turn_a ? cfg_a : cfg_b);
        const int mv = agent.select_move(pos, time_ms);
        pos.play(mv);
        if (pos.is_previous_player_win()) {
            return turn_a ? 1.0 : 0.0;
        }
        turn_a = !turn_a;
    }
    return 0.5;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 8) {
        std::cerr << "Usage: match_cli <agentA> <uctA> <abA> <agentB> <uctB> <abB> <time_ms> [seed=101]\n";
        return 1;
    }
    c4::MCTSConfig cfg_a{parse_type(argv[1]), std::atof(argv[2]), std::atoi(argv[3]), 0, 101};
    c4::MCTSConfig cfg_b{parse_type(argv[4]), std::atof(argv[5]), std::atoi(argv[6]), 0, 101};
    const double time_ms = std::atof(argv[7]);
    const uint64_t base_seed = (argc >= 9) ? std::strtoull(argv[8], nullptr, 10) : 101ULL;

    std::string line;
    uint64_t idx = 0;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        cfg_a.seed = base_seed + idx * 1009ULL;
        cfg_b.seed = base_seed + idx * 1009ULL + 500003ULL;
        const double s1 = play_game(line, cfg_a, cfg_b, time_ms);
        const double s2 = 1.0 - play_game(line, cfg_b, cfg_a, time_ms);
        std::cout << (0.5 * (s1 + s2)) << "\n";
        ++idx;
    }
    return 0;
}
