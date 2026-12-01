#pragma once

#include <optional>
#include <unordered_map>

#include "astroparty/ai/TeamStrategy.hpp"

namespace astroparty::ai {

// Small, interpretable utility model. Distances are normalized by the arena
// diagonal, so these values retain their meaning across generated maps with
// different dimensions. The switch penalty is applied only when the prior
// concrete task (including resource/ship ID) is still valid.
struct GlobalAssignmentConfig {
    double collectValue = 1.25;
    double defendValue = 0.45;
    double interceptValue = 1.45;
    double interceptUrgencyWeight = 1.25;
    double escortValue = 1.0;
    double escortUrgencyWeight = 0.8;
    double returnHomeValue = 3.0;
    double travelCostWeight = 0.85;
    double switchingPenalty = 0.35;
    int maxResourceTasks = 8;
};

// Builds concrete tasks, scores every feasible ship-task edge, and exactly
// maximizes total utility under task capacities. This optimizes the declared
// one-tick utility model, not the full game. With n ships and m tasks the
// worst-case search is O(m^n); n=3 and m is explicitly bounded here.
class GlobalAssignmentTeamStrategy final : public ITeamStrategy {
public:
    explicit GlobalAssignmentTeamStrategy(GlobalAssignmentConfig config = {});

    [[nodiscard]] std::vector<ShipGoal> assignGoals(const core::World& world, int teamId,
                                                      const std::vector<int>& teamShipIds) override;
    [[nodiscard]] StrategyDecisionStats lastDecisionStats() const noexcept override { return lastStats_; }

private:
    GlobalAssignmentConfig config_;
    std::unordered_map<int, TaskIdentity> previousTaskByShip_;
    std::optional<int> cachedTick_;
    int cachedTeamId_ = -1;
    std::vector<int> cachedShipIds_;
    std::vector<ShipGoal> cachedGoals_;
    StrategyDecisionStats lastStats_;
};

}  // namespace astroparty::ai
