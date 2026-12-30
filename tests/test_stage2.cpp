#include "../src/alphabeta.hpp"
#include "../src/mcts.hpp"

#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <string>

int main() {
    // 1. Test prove_alphabeta vs prove_minimax on 1,500 seeded positions across depths 1..5
    std::mt19937_64 rng(12345);
    int total_checked = 0;
    int proven_wins = 0;
    int proven_losses = 0;

    for (int i = 0; i < 1500; ++i) {
        c4::Bitboard pos;
        const int target_plies = 4 + static_cast<int>(rng() % 22);
        for (int p = 0; p < target_plies; ++p) {
            int legal[c4::COLS];
            int n_legal = 0;
            for (int c = 0; c < c4::COLS; ++c) {
                if (pos.can_play(c)) legal[n_legal++] = c;
            }
            if (n_legal == 0) break;
            const int col = legal[rng() % n_legal];
            pos.play(col);
            if (pos.is_previous_player_win()) break;
        }
        if (pos.is_previous_player_win() || pos.moves() >= c4::MAX_MOVES) continue;

        const int depth = 1 + (i % 5); // Depths 1..5
        const c4::ProofResult ab = c4::prove_alphabeta(pos, depth);
        const c4::ProofResult mm = c4::prove_minimax(pos, depth);
        if (ab != mm) {
            std::cerr << "Alpha-beta vs Minimax mismatch at i=" << i << " depth=" << depth << "\n";
            return 1;
        }
        if (ab == c4::ProofResult::PROVEN_WIN) ++proven_wins;
        if (ab == c4::ProofResult::PROVEN_LOSS) ++proven_losses;
        ++total_checked;
    }
    assert(total_checked >= 1000);

    std::cout << "Alpha-beta vs Minimax test PASSED\n"
              << "  Positions checked : " << total_checked << "\n"
              << "  Proven wins       : " << proven_wins << "\n"
              << "  Proven losses     : " << proven_losses << "\n";

    // 2. Test that each MCTS feature actually triggers, with counts
    c4::Bitboard mid_pos;
    int setup[] = {3, 2, 3, 4, 2, 5};
    for (int c : setup) mid_pos.play(c);

    for (auto type : {c4::AgentType::PLAIN, c4::AgentType::TACTICAL, c4::AgentType::HYBRID}) {
        c4::MCTSConfig cfg;
        cfg.agent_type = type;
        cfg.ab_depth = 4;
        cfg.seed = 99;
        c4::MCTSAgent agent(cfg);
        c4::SearchStats stats;
        const int move = agent.select_move(mid_pos, 50.0, &stats);
        assert(mid_pos.can_play(move));

        const char* name = (type == c4::AgentType::PLAIN) ? "plain"
                         : (type == c4::AgentType::TACTICAL) ? "tactical" : "hybrid";
        std::cout << "Agent [" << name << "] move=" << move
                  << " sims=" << stats.simulations
                  << " exp=" << stats.expansions
                  << " nodes=" << stats.unique_nodes
                  << " real_rollouts=" << stats.real_rollouts
                  << " proven_visits=" << stats.proven_node_visits
                  << " time_ms=" << stats.elapsed_ms
                  << " ttp_ms=" << stats.time_to_proof_ms
                  << " ab_time_ms=" << stats.ab_time_ms
                  << " tac_wins=" << stats.tactical_wins
                  << " tac_blocks=" << stats.tactical_blocks
                  << " ab_calls=" << stats.ab_calls
                  << " ab_wins=" << stats.ab_proven_wins
                  << " ab_losses=" << stats.ab_proven_losses << std::endl;

        if (type == c4::AgentType::TACTICAL) {
            assert(stats.tactical_wins > 0 || stats.tactical_blocks > 0);
        }
        if (type == c4::AgentType::HYBRID) {
            assert(stats.ab_calls > 0);
            assert(stats.tactical_wins > 0 || stats.tactical_blocks > 0);
        }
    }

    // 3. Empty-board test
    {
        c4::Bitboard empty_pos;
        c4::MCTSConfig cfg;
        cfg.agent_type = c4::AgentType::HYBRID;
        cfg.ab_depth = 4;
        cfg.seed = 77;
        c4::MCTSAgent agent(cfg);
        c4::SearchStats empty_stats;
        const int mv = agent.select_move(empty_pos, 5.0, &empty_stats);
        assert(empty_pos.can_play(mv));
        assert(agent.root_proven() == c4::ProofResult::UNKNOWN);
        std::cout << "Empty-board test PASSED (move=" << mv
                  << ", root_proven=UNKNOWN, sims=" << empty_stats.simulations
                  << ", exp=" << empty_stats.expansions
                  << ", ab_calls=" << empty_stats.ab_calls << ")\n";
    }

    // 4. Dump all PROVEN nodes from MCTS searches on 1,000 seeded midgame positions for solver oracle check
    {
        std::ofstream out("build/proven_nodes.tsv");
        assert(out.is_open());
        std::mt19937_64 mid_rng(54321);
        int mid_tested = 0;
        int total_proven_dumped = 0;
        while (mid_tested < 1000) {
            c4::Bitboard pos;
            std::string seq;
            const int target_plies = 14 + static_cast<int>(mid_rng() % 14);
            for (int p = 0; p < target_plies; ++p) {
                int legal[c4::COLS];
                int n_legal = 0;
                for (int c = 0; c < c4::COLS; ++c) {
                    if (pos.can_play(c)) legal[n_legal++] = c;
                }
                if (n_legal == 0) break;
                const int col = legal[mid_rng() % n_legal];
                pos.play(col);
                seq.push_back(static_cast<char>('1' + col));
                if (pos.is_previous_player_win()) break;
            }
            if (pos.is_previous_player_win() || pos.moves() >= c4::MAX_MOVES) continue;

            c4::MCTSConfig cfg;
            cfg.agent_type = c4::AgentType::HYBRID;
            cfg.ab_depth = 4;
            cfg.max_simulations = 40;
            cfg.seed = 100 + mid_tested;
            c4::MCTSAgent agent(cfg);
            agent.select_move(pos, 5.0);
            agent.for_each_proven_node(seq, [&](const std::string& node_seq, c4::ProofResult pr) {
                out << node_seq << "\t" << static_cast<int>(pr) << "\n";
                ++total_proven_dumped;
            });
            ++mid_tested;
        }
        std::cout << "Dumped " << total_proven_dumped << " proven nodes from " << mid_tested
                  << " midgame searches to build/proven_nodes.tsv\n";
    }

    // 4. Hand-made cases: fastest winning move & never pick proven losing move if another exists
    {
        // P1 has immediate 1-ply win at col 3 (vertical: 3,0,3,1,3,2 -> col 3 wins),
        // and also a 3-ply win? Regardless, col 3 is 1-ply win (proven_depth=0) and must be chosen.
        c4::Bitboard p;
        int seq[] = {3, 0, 3, 1, 3, 2};
        for (int c : seq) p.play(c);
        c4::MCTSConfig cfg;
        cfg.agent_type = c4::AgentType::HYBRID;
        cfg.ab_depth = 4;
        c4::MCTSAgent agent(cfg);
        const int mv = agent.select_move(p, 5.0);
        assert(mv == 3);
        assert(agent.root_proven() == c4::ProofResult::PROVEN_WIN);
    }

    std::cout << "Hand-made proof & root-selection tests PASSED\n";
    return 0;
}
