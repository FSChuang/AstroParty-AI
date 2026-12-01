#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "astroparty/ai/TeamStrategy.hpp"
#include "astroparty/headless/TeamMatchResult.hpp"
#include "astroparty/input/ShipController.hpp"

namespace astroparty::diagnostics {

// Parameters for the "low progress" (informally, "stuck") detector.
//
// A ship in this game accelerates continuously and can never stop, so a
// low INSTANTANEOUS velocity never happens except right after a respawn --
// velocity alone cannot distinguish "purposefully circling near a target"
// from "genuinely failing to make progress." Schema v2 therefore measures
// objective progress: for windowTicks consecutive alive ticks on the same
// concrete task, distance(goal, ship) at the oldest sample minus distance at
// the newest must be at least minObjectiveProgress. Death, respawn waiting,
// missing goals, and task changes reset the window. The original net-
// displacement counter remains serialized as lowProgressTicks solely for
// M5 data compatibility and is not used by the M6 analysis.
struct StuckDetectionConfig {
    int windowTicks = 120;             // 2 seconds at the default 60 Hz tick rate.
    float minNetDisplacement = 50.0f;  // World units the window must cover to NOT count as low progress.
    float minObjectiveProgress = 25.0f; // Required reduction in goal distance over one uninterrupted window.
};

// Per-ship counters accumulated over one match. All are precise, cumulative
// event counts for the ship's entire ShipGoal-level operation:
//
// - shotsFired: edge-triggered (ShipAction::shoot transitioning false ->
//   true), i.e. actual bullets fired, not ticks spent holding the button.
//   Combat success is intentionally not inferred from
//   core::World::shipsDestroyed(), which counts deaths suffered by each
//   team and does not attribute a kill to a shooter.
// - obstacleCollisionEvents: edge-triggered (the ship transitions from not
//   touching any obstacle to touching one). This project's physics has no
//   ship-vs-ship collision at all (see core::Collisions.hpp) -- the only
//   collision a ship can have with solid geometry is against an obstacle,
//   so that is what this counts.
// - lowProgressTicks: legacy M5 net-displacement metric.
// - objectiveLowProgressTicks: schema-v2 objective-relative metric above.
// - roleChanges: ticks where this ship's ai::ShipRole (from its team
//   strategy's assignGoals()) differs from the immediately preceding
//   tick's role. The very first tick is never counted as a change.
struct ShipDiagnostics {
    int shotsFired = 0;
    int obstacleCollisionEvents = 0;
    int lowProgressTicks = 0;
    // Schema-v2 metric: counted only while alive with a stable meaningful
    // goal, when distance-to-goal improves by less than
    // minObjectiveProgress across windowTicks samples.
    int objectiveLowProgressTicks = 0;
    int activeGoalTicks = 0;
    int roleChanges = 0;
    int taskChanges = 0;
};

struct TeamDiagnostics {
    // Indexed by position within the team (0, 1, 2 for a 3-ship team),
    // matching the order of the teamShipIds passed to runInstrumentedTeamMatch.
    std::vector<ShipDiagnostics> ships;

    // One sample per resource this team successfully delivered (not
    // dropped): ticks elapsed between that resource being picked up and
    // delivered. Empty if the team delivered nothing.
    std::vector<int> deliveryLatenciesTicks;
    int duplicateResourceTargetAssignments = 0;
    int distinctTasksCovered = 0;
    int decisionSamples = 0;
    std::uint64_t candidateTaskSamples = 0;
    std::uint64_t assignmentsEvaluated = 0;
    std::uint64_t decisionTimeNanoseconds = 0;
};

struct MatchDiagnostics {
    std::array<TeamDiagnostics, 2> teams;
    std::uint64_t matchRuntimeNanoseconds = 0;

    [[nodiscard]] std::string toJsonString() const;
};

// Runs a complete Team Resource Battle match exactly like
// headless::runTeamMatch, additionally instrumenting it tick-by-tick to
// produce a MatchDiagnostics. `team0Strategy`/`team1Strategy` must be the
// exact shared instances owned by the supplied TeamShipControllers; they are
// consulted once before controller decisions, and stateful strategies reuse
// that decision through their same-tick cache. pass nullptr for a team not
// driven by a shared ai::ITeamStrategy.
// All other parameters and preconditions match runTeamMatch.
[[nodiscard]] std::pair<headless::TeamMatchResult, MatchDiagnostics> runInstrumentedTeamMatch(
    core::World& world, std::vector<std::unique_ptr<input::IShipController>>& controllers, int maxTicks,
    std::shared_ptr<ai::ITeamStrategy> team0Strategy, std::shared_ptr<ai::ITeamStrategy> team1Strategy,
    StuckDetectionConfig stuckConfig = {});

}  // namespace astroparty::diagnostics
