#include "astroparty/ai/GlobalAssignmentTeamStrategy.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "astroparty/ai/ExactAssignmentSolver.hpp"
#include "astroparty/ai/TeamObservations.hpp"

namespace astroparty::ai {

namespace {

struct CandidateTask {
    TaskIdentity identity;
    ShipRole role = ShipRole::Defender;
    core::Vector2 targetPosition{};
    std::optional<int> targetShipId;
    int capacity = 1;        // 0 means unlimited.
    int requiredShipId = -1; // Return-home is feasible only for its carrier.
    double baseValue = 0.0;
    double urgency = 0.0;
};

double clampedUnit(double value) noexcept { return std::clamp(value, 0.0, 1.0); }

double arenaDiagonal(const core::World& world) noexcept {
    const core::Vector2 size = world.arenaSize();
    return std::max(1.0, std::sqrt(static_cast<double>(size.x) * size.x + static_cast<double>(size.y) * size.y));
}

std::optional<int> carriedResourceId(const core::World& world, int shipId) {
    for (const entities::Resource& resource : world.resources()) {
        if (resource.state() == entities::ResourceState::Carried && resource.carrierShipId() == shipId) {
            return resource.id();
        }
    }
    return std::nullopt;
}

std::optional<int> nearestEnemyTo(const core::World& world, int ownTeamId, core::Vector2 position) {
    return nearestAliveEnemyShipId(world, ownTeamId, position);
}

bool taskStillExists(const TaskIdentity& identity, const std::vector<CandidateTask>& tasks) {
    return std::any_of(tasks.begin(), tasks.end(), [&](const CandidateTask& task) { return task.identity == identity; });
}

std::vector<const entities::Resource*> selectAvailableResources(const core::World& world,
                                                                 const std::vector<int>& activeShipIds,
                                                                 int maximum) {
    struct RankedResource {
        const entities::Resource* resource;
        float nearestDistanceSquared;
    };
    std::vector<RankedResource> ranked;
    for (const entities::Resource& resource : world.resources()) {
        if (resource.state() != entities::ResourceState::AtSpawn) {
            continue;
        }
        float nearest = std::numeric_limits<float>::max();
        for (const int shipId : activeShipIds) {
            nearest = std::min(nearest, core::distanceSquared(
                                            world.ships()[static_cast<std::size_t>(shipId)].position(),
                                            resource.spawnPosition()));
        }
        ranked.push_back({&resource, nearest});
    }
    std::sort(ranked.begin(), ranked.end(), [](const RankedResource& left, const RankedResource& right) {
        if (left.nearestDistanceSquared != right.nearestDistanceSquared) {
            return left.nearestDistanceSquared < right.nearestDistanceSquared;
        }
        return left.resource->id() < right.resource->id();
    });
    if (static_cast<int>(ranked.size()) > maximum) {
        ranked.resize(static_cast<std::size_t>(maximum));
    }
    std::vector<const entities::Resource*> selected;
    selected.reserve(ranked.size());
    for (const RankedResource& item : ranked) {
        selected.push_back(item.resource);
    }
    return selected;
}

std::vector<CandidateTask> buildTasks(const core::World& world, int teamId,
                                      const std::vector<int>& activeShipIds,
                                      const GlobalAssignmentConfig& config) {
    const core::Vector2 home = homeRegionPosition(world, teamId).value_or(core::Vector2{});
    const double diagonal = arenaDiagonal(world);
    std::vector<CandidateTask> tasks;

    // A return task is concrete to both the carrier and its resource. Its
    // feasibility constraint makes returning mandatory for that carrier.
    for (const int shipId : activeShipIds) {
        if (const auto resourceId = carriedResourceId(world, shipId)) {
            tasks.push_back({{TeamTaskType::ReturnHome, *resourceId, shipId}, ShipRole::Collector, home,
                             std::nullopt, 1, shipId, config.returnHomeValue, 1.0});
        }
    }

    // One exclusive interception task per enemy carrier.
    for (const entities::Resource& resource : world.resources()) {
        if (resource.state() != entities::ResourceState::Carried) {
            continue;
        }
        const int carrierId = *resource.carrierShipId();
        if (world.teamIdOfShip(carrierId) == teamId) {
            continue;
        }
        const core::Vector2 carrierPosition = world.ships()[static_cast<std::size_t>(carrierId)].position();
        const double homeDistance = std::sqrt(static_cast<double>(core::distanceSquared(carrierPosition, home)));
        const double urgency = 1.0 - clampedUnit(homeDistance / diagonal);
        tasks.push_back({{TeamTaskType::InterceptShip, carrierId, resource.id()}, ShipRole::Interceptor,
                         carrierPosition, carrierId, 1, -1, config.interceptValue, urgency});
    }

    // One exclusive escort task per friendly carrier. The concrete task is
    // identified by the friendly carrier; targetShipId is the current threat
    // the existing unit combat controller can actually pursue.
    for (const entities::Resource& resource : world.resources()) {
        if (resource.state() != entities::ResourceState::Carried) {
            continue;
        }
        const int carrierId = *resource.carrierShipId();
        if (world.teamIdOfShip(carrierId) != teamId) {
            continue;
        }
        const core::Vector2 carrierPosition = world.ships()[static_cast<std::size_t>(carrierId)].position();
        const auto threatId = nearestEnemyTo(world, teamId, carrierPosition);
        if (!threatId) {
            continue;
        }
        const core::Vector2 threatPosition = world.ships()[static_cast<std::size_t>(*threatId)].position();
        const double threatDistance =
            std::sqrt(static_cast<double>(core::distanceSquared(carrierPosition, threatPosition)));
        const double urgency = 1.0 - clampedUnit(threatDistance / diagonal);
        tasks.push_back({{TeamTaskType::EscortShip, carrierId, *threatId}, ShipRole::Escort, threatPosition,
                         *threatId, 1, -1, config.escortValue, urgency});
    }

    for (const entities::Resource* resource :
         selectAvailableResources(world, activeShipIds, config.maxResourceTasks)) {
        tasks.push_back({{TeamTaskType::CollectResource, resource->id(), -1}, ShipRole::Collector,
                         resource->spawnPosition(), std::nullopt, 1, -1, config.collectValue, 0.0});
    }

    // Defense has unlimited capacity and guarantees every non-carrier has a
    // feasible fallback. It may therefore remain unused without forcing an
    // artificial one-to-one task covering constraint.
    tasks.push_back({{TeamTaskType::DefendHome, teamId, -1}, ShipRole::Defender, home,
                     std::nullopt, 0, -1, config.defendValue, 0.0});
    return tasks;
}

double taskUtility(const core::World& world, const entities::Ship& ship, const CandidateTask& task,
                   const GlobalAssignmentConfig& config) {
    const double distance =
        std::sqrt(static_cast<double>(core::distanceSquared(ship.position(), task.targetPosition))) /
        arenaDiagonal(world);
    double urgencyBonus = 0.0;
    if (task.identity.type == TeamTaskType::InterceptShip) {
        urgencyBonus = config.interceptUrgencyWeight * task.urgency;
    } else if (task.identity.type == TeamTaskType::EscortShip) {
        urgencyBonus = config.escortUrgencyWeight * task.urgency;
    }
    return task.baseValue + urgencyBonus - config.travelCostWeight * distance;
}

}  // namespace

GlobalAssignmentTeamStrategy::GlobalAssignmentTeamStrategy(GlobalAssignmentConfig config) : config_(config) {
    if (config_.maxResourceTasks <= 0 || config_.switchingPenalty < 0.0 || config_.travelCostWeight < 0.0) {
        throw std::invalid_argument("GlobalAssignmentConfig requires positive task bound and non-negative costs");
    }
}

std::vector<ShipGoal> GlobalAssignmentTeamStrategy::assignGoals(const core::World& world, int teamId,
                                                                  const std::vector<int>& teamShipIds) {
    const int tick = world.elapsedTicks();
    if (cachedTick_ == tick && cachedTeamId_ == teamId && cachedShipIds_ == teamShipIds) {
        return cachedGoals_;
    }
    const auto started = std::chrono::steady_clock::now();
    if (cachedTick_ && tick < *cachedTick_) {
        previousTaskByShip_.clear(); // World reset: prior-match commitments must not leak.
    }

    const core::Vector2 home = homeRegionPosition(world, teamId).value_or(core::Vector2{});
    std::vector<ShipGoal> goals(teamShipIds.size());
    std::vector<int> activeShipIds;
    std::vector<std::size_t> activeGoalIndices;
    for (std::size_t i = 0; i < teamShipIds.size(); ++i) {
        const int shipId = teamShipIds[i];
        if (!world.ships()[static_cast<std::size_t>(shipId)].isAlive()) {
            goals[i] = {ShipRole::Defender, home, std::nullopt, {TeamTaskType::Inactive, shipId, -1}};
            previousTaskByShip_.erase(shipId);
            continue;
        }
        activeShipIds.push_back(shipId);
        activeGoalIndices.push_back(i);
    }

    const std::vector<CandidateTask> tasks = buildTasks(world, teamId, activeShipIds, config_);
    std::vector<std::vector<std::optional<double>>> utilities(
        activeShipIds.size(), std::vector<std::optional<double>>(tasks.size(), std::nullopt));
    std::vector<int> capacities;
    capacities.reserve(tasks.size());
    for (const CandidateTask& task : tasks) {
        capacities.push_back(task.capacity);
    }

    for (std::size_t agent = 0; agent < activeShipIds.size(); ++agent) {
        const int shipId = activeShipIds[agent];
        const bool carrying = carriedResourceId(world, shipId).has_value();
        for (std::size_t taskIndex = 0; taskIndex < tasks.size(); ++taskIndex) {
            const CandidateTask& task = tasks[taskIndex];
            if (carrying && task.requiredShipId != shipId) {
                continue;
            }
            if (!carrying && task.requiredShipId >= 0) {
                continue;
            }
            double utility = taskUtility(world, world.ships()[static_cast<std::size_t>(shipId)], task, config_);
            const auto previous = previousTaskByShip_.find(shipId);
            if (previous != previousTaskByShip_.end() && previous->second != task.identity &&
                taskStillExists(previous->second, tasks)) {
                utility -= config_.switchingPenalty;
            }
            utilities[agent][taskIndex] = utility;
        }
    }

    const ExactAssignmentResult assignment = solveExactAssignment(utilities, capacities);
    if (assignment.taskByAgent.size() != activeShipIds.size()) {
        throw std::logic_error("GlobalAssignmentTeamStrategy produced no complete feasible assignment");
    }
    for (std::size_t agent = 0; agent < activeShipIds.size(); ++agent) {
        const CandidateTask& task = tasks[assignment.taskByAgent[agent]];
        goals[activeGoalIndices[agent]] = {task.role, task.targetPosition, task.targetShipId, task.identity};
        previousTaskByShip_[activeShipIds[agent]] = task.identity;
    }

    const auto elapsed = std::chrono::steady_clock::now() - started;
    lastStats_ = {static_cast<int>(tasks.size()), assignment.completeAssignmentsEvaluated,
                  static_cast<std::uint64_t>(
                      std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count())};
    cachedTick_ = tick;
    cachedTeamId_ = teamId;
    cachedShipIds_ = teamShipIds;
    cachedGoals_ = goals;
    return cachedGoals_;
}

}  // namespace astroparty::ai
