#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "astroparty/core/Vector2.hpp"
#include "astroparty/core/World.hpp"

namespace astroparty::ai {

enum class ShipRole { Collector, Defender, Interceptor, Escort };

// Stable semantic identity for a concrete team task. Unlike ShipRole, this
// distinguishes collecting resource 2 from collecting resource 4, which is
// essential when charging switching costs and measuring duplicate targets.
enum class TeamTaskType { Unspecified, Inactive, CollectResource, ReturnHome, DefendHome, InterceptShip, EscortShip };

struct TaskIdentity {
    TeamTaskType type = TeamTaskType::Unspecified;
    int primaryTargetId = -1;
    int secondaryTargetId = -1;

    [[nodiscard]] bool operator==(const TaskIdentity&) const noexcept = default;
};

struct StrategyDecisionStats {
    int candidateTasks = 0;
    std::uint64_t assignmentsEvaluated = 0;
    std::uint64_t decisionTimeNanoseconds = 0;
};

// What one ship should be trying to do this tick, as decided by a team
// strategy and handed to TeamShipController, which turns it into an actual
// ShipAction via the unit behaviors in UnitBehaviors.hpp.
//
// This is the entire information flow between the two layers: a strategy
// never produces a ShipAction itself, and a controller never decides roles
// itself -- see docs/ARCHITECTURE.md's "Team-level strategic AI" section.
struct ShipGoal {
    ShipGoal() = default;
    ShipGoal(ShipRole roleValue, core::Vector2 targetPositionValue, std::optional<int> targetShipIdValue,
             TaskIdentity taskValue = {})
        : role(roleValue),
          targetPosition(targetPositionValue),
          targetShipId(targetShipIdValue),
          task(taskValue) {}

    ShipRole role = ShipRole::Defender;
    core::Vector2 targetPosition{};
    // Set for Interceptor (the enemy carrier to stop) and Escort (the
    // friendly carrier to protect); unset for Collector and Defender, whose
    // target is a place, not a ship.
    std::optional<int> targetShipId;
    TaskIdentity task;
};

// Decides, each tick, what every ship on one team should be trying to do.
//
// Implementations observe `world` through its public const accessors --
// nothing here is privileged or hidden from a baseline implementation, so a
// strategic AI and a baseline AI genuinely compete on equal information
// (see docs/ARCHITECTURE.md's "Baseline opponent" section). Implementations
// return goals only; they never mutate `world` or any ship directly.
class ITeamStrategy {
public:
    virtual ~ITeamStrategy() = default;

    // Returns one goal per ship ID in `teamShipIds`, in the same order.
    [[nodiscard]] virtual std::vector<ShipGoal> assignGoals(const core::World& world, int teamId,
                                                              const std::vector<int>& teamShipIds) = 0;

    // Populated by strategies that perform an explicit optimization. Kept
    // optional-by-convention (all zeros) so historical strategies retain a
    // minimal interface and their behavior remains unchanged.
    [[nodiscard]] virtual StrategyDecisionStats lastDecisionStats() const noexcept { return {}; }
};

}  // namespace astroparty::ai
