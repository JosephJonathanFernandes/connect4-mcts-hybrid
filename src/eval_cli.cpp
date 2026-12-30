#include "mcts.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    if (argc < 4) {
        std::cerr << "Usage: eval_cli <plain|tactical|hybrid> <time_ms> <seed> [ab_depth=4] [uct_c=1.414]\n";
        return 1;
    }

    const std::string agent_str = argv[1];
    const double time_ms = std::atof(argv[2]);
    const uint64_t seed = std::strtoull(argv[3], nullptr, 10);
    const int ab_depth = (argc >= 5) ? std::atoi(argv[4]) : 4;
    const double uct_c = (argc >= 6) ? std::atof(argv[5]) : 1.41421356237;

    c4::AgentType type = c4::AgentType::HYBRID;
    if (agent_str == "plain") type = c4::AgentType::PLAIN;
    else if (agent_str == "tactical") type = c4::AgentType::TACTICAL;
    else if (agent_str == "hybrid") type = c4::AgentType::HYBRID;
    else {
        std::cerr << "Unknown agent: " << agent_str << "\n";
        return 1;
    }

    std::string line;
    uint64_t idx = 0;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        c4::Bitboard pos;
        for (char ch : line) {
            if (ch >= '1' && ch <= '7') {
                pos.play(ch - '1');
            }
        }
        c4::MCTSConfig cfg;
        cfg.agent_type = type;
        cfg.ab_depth = ab_depth;
        cfg.uct_c = uct_c;
        cfg.seed = seed + idx * 1000003ULL;
        c4::MCTSAgent agent(cfg);
        c4::SearchStats stats;
        const int mv = agent.select_move(pos, time_ms, &stats);
        std::cout << mv << "\t" << stats.elapsed_ms << "\t" << stats.time_to_proof_ms
                  << "\t" << stats.simulations << "\t" << stats.real_rollouts << "\n";
        ++idx;
    }
    return 0;
}
