#include <doctest/doctest.h>

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

#include "astroparty/ai/ExactAssignmentSolver.hpp"
#include "astroparty/ai/GlobalAssignmentTeamStrategy.hpp"
#include "astroparty/ai/TeamControllerFactory.hpp"
#include "astroparty/ai/TeamStrategy.hpp"
#include "astroparty/core/GameMode.hpp"
#include "astroparty/core/MapDefinition.hpp"
#include "astroparty/core/SimulationConfig.hpp"
#include "astroparty/core/World.hpp"

using astroparty::ai::GlobalAssignmentConfig;
using astroparty::ai::GlobalAssignmentTeamStrategy;
using astroparty::ai::ShipGoal;
using astroparty::ai::TeamTaskType;
using astroparty::core::GameMode;
using astroparty::core::HomeRegion;
using astroparty::core::MapDefinition;
using astroparty::core::ShipAction;
using astroparty::core::ShipSpawnPoint;
using astroparty::core::SimulationConfig;
using astroparty::core::Vector2;
using astroparty::core::World;

namespace {

MapDefinition buildMap(std::vector<Vector2> resources = {{400.0f, 500.0f}, {600.0f, 500.0f},
                                                          {500.0f, 650.0f}}) {
    MapDefinition map;
    map.name = "global_assignment_test";
    map.arenaSize = {1000.0f, 1000.0f};
    map.shipSpawns = {
        ShipSpawnPoint{{500.0f, 500.0f}, 90.0f, 0}, ShipSpawnPoint{{200.0f, 400.0f}, 90.0f, 0},
        ShipSpawnPoint{{200.0f, 600.0f}, 90.0f, 0}, ShipSpawnPoint{{900.0f, 400.0f}, 270.0f, 1},
        ShipSpawnPoint{{900.0f, 500.0f}, 270.0f, 1}, ShipSpawnPoint{{900.0f, 600.0f}, 270.0f, 1},
    };
    map.homeRegions = {HomeRegion{0, {80.0f, 500.0f}, 60.0f}, HomeRegion{1, {920.0f, 500.0f}, 60.0f}};
    map.resourceSpawnPoints = std::move(resources);
    return map;
}

SimulationConfig teamConfig() {
    SimulationConfig config;
    config.mode = GameMode::TeamResourceBattle;
    config.winningScore = 100;
    config.maxMatchTicks = 0;
    return config;
}

std::vector<ShipAction> noActions() { return std::vector<ShipAction>(6); }

}  // namespace

TEST_SUITE("ExactAssignmentSolver") {
    TEST_CASE("selects the known global optimum rather than row-wise greedy choices") {
        using Utility = std::optional<double>;
        const std::vector<std::vector<Utility>> utility{{9.0, 8.0, 1.0}, {8.5, 1.0, 0.0}, {0.0, 7.0, 6.0}};
        const auto result = astroparty::ai::solveExactAssignment(utility, {1, 1, 1});

        REQUIRE(result.taskByAgent.size() == 3);
        CHECK(result.taskByAgent == std::vector<std::size_t>{1, 0, 2});
        CHECK(result.totalUtility == doctest::Approx(22.5));
    }

    TEST_CASE("matches an independent brute-force oracle and leaves tasks unused") {
        using Utility = std::optional<double>;
        const std::vector<std::vector<Utility>> utility{{3.0, 2.0, std::nullopt, 0.0},
                                                         {2.5, 4.0, 1.0, 0.0},
                                                         {1.0, 1.5, 5.0, 0.0}};
        const std::vector<int> capacity{1, 1, 1, 0};
        double oracle = -std::numeric_limits<double>::infinity();
        for (std::size_t a = 0; a < 4; ++a) {
            for (std::size_t b = 0; b < 4; ++b) {
                for (std::size_t c = 0; c < 4; ++c) {
                    if (!utility[0][a] || !utility[1][b] || !utility[2][c]) continue;
                    if ((a == b && capacity[a] == 1) || (a == c && capacity[a] == 1) ||
                        (b == c && capacity[b] == 1)) continue;
                    oracle = std::max(oracle, *utility[0][a] + *utility[1][b] + *utility[2][c]);
                }
            }
        }
        const auto result = astroparty::ai::solveExactAssignment(utility, capacity);
        CHECK(result.totalUtility == doctest::Approx(oracle));
        CHECK(result.completeAssignmentsEvaluated > 0);
    }
}

TEST_SUITE("GlobalAssignmentTeamStrategy") {
    TEST_CASE("assigns three ships to three distinct resource task instances") {
        World world(teamConfig(), buildMap());
        GlobalAssignmentTeamStrategy strategy;
        const std::vector<ShipGoal> goals = strategy.assignGoals(world, 0, {0, 1, 2});

        std::vector<int> resourceIds;
        for (const ShipGoal& goal : goals) {
            REQUIRE(goal.task.type == TeamTaskType::CollectResource);
            resourceIds.push_back(goal.task.primaryTargetId);
        }
        std::sort(resourceIds.begin(), resourceIds.end());
        CHECK(std::adjacent_find(resourceIds.begin(), resourceIds.end()) == resourceIds.end());
        CHECK(strategy.lastDecisionStats().assignmentsEvaluated > 0);
    }

    TEST_CASE("a carrier has only the feasible return-home assignment") {
        MapDefinition map = buildMap({{500.0f, 500.0f}, {700.0f, 500.0f}});
        World world(teamConfig(), map);
        world.step(noActions(), world.config().fixedDeltaSeconds());
        REQUIRE(world.resources()[0].carrierShipId() == 0);

        GlobalAssignmentTeamStrategy strategy;
        const std::vector<ShipGoal> goals = strategy.assignGoals(world, 0, {0, 1, 2});
        CHECK(goals[0].task.type == TeamTaskType::ReturnHome);
        CHECK(goals[0].targetPosition == map.homeRegions[0].position);
    }

    TEST_CASE("an enemy carrier produces a concrete urgent intercept task") {
        MapDefinition map = buildMap({{850.0f, 500.0f}});
        map.shipSpawns[4].position = map.resourceSpawnPoints[0];
        World world(teamConfig(), map);
        world.step(noActions(), world.config().fixedDeltaSeconds());
        REQUIRE(world.resources()[0].carrierShipId() == 4);

        GlobalAssignmentTeamStrategy strategy;
        const std::vector<ShipGoal> goals = strategy.assignGoals(world, 0, {0, 1, 2});
        CHECK(std::any_of(goals.begin(), goals.end(), [](const ShipGoal& goal) {
            return goal.task.type == TeamTaskType::InterceptShip && goal.task.primaryTargetId == 4;
        }));
    }

    TEST_CASE("switching cost resists a tiny preference reversal while zero-cost ablation switches") {
        World world(teamConfig(), buildMap({{400.0f, 500.0f}, {600.0f, 500.0f}}));
        GlobalAssignmentTeamStrategy regular;
        GlobalAssignmentConfig zeroConfig;
        zeroConfig.switchingPenalty = 0.0;
        GlobalAssignmentTeamStrategy zeroCost(zeroConfig);

        const auto regularFirst = regular.assignGoals(world, 0, {0});
        const auto zeroFirst = zeroCost.assignGoals(world, 0, {0});
        REQUIRE(regularFirst[0].task.primaryTargetId == 0);
        REQUIRE(zeroFirst[0].task.primaryTargetId == 0);

        world.step(noActions(), world.config().fixedDeltaSeconds()); // Ship 0 moves slightly toward resource 1.
        const auto regularSecond = regular.assignGoals(world, 0, {0});
        const auto zeroSecond = zeroCost.assignGoals(world, 0, {0});
        CHECK(regularSecond[0].task.primaryTargetId == 0);
        CHECK(zeroSecond[0].task.primaryTargetId == 1);
    }

    TEST_CASE("same-tick calls are deterministic and do not re-run state transitions") {
        World world(teamConfig(), buildMap());
        GlobalAssignmentTeamStrategy strategy;
        const auto first = strategy.assignGoals(world, 0, {0, 1, 2});
        const auto stats = strategy.lastDecisionStats();
        const auto second = strategy.assignGoals(world, 0, {0, 1, 2});
        REQUIRE(first.size() == second.size());
        for (std::size_t i = 0; i < first.size(); ++i) {
            CHECK(first[i].task == second[i].task);
        }
        CHECK(strategy.lastDecisionStats().assignmentsEvaluated == stats.assignmentsEvaluated);
    }

    TEST_CASE("a resource that disappears is never retained as a stale collection task") {
        MapDefinition map = buildMap({{400.0f, 500.0f}, {600.0f, 500.0f}});
        map.shipSpawns[2].position = map.resourceSpawnPoints[0];
        World world(teamConfig(), map);
        GlobalAssignmentTeamStrategy strategy;
        const auto before = strategy.assignGoals(world, 0, {0});
        REQUIRE(before[0].task.type == TeamTaskType::CollectResource);
        REQUIRE(before[0].task.primaryTargetId == 0);

        world.step(noActions(), world.config().fixedDeltaSeconds());
        REQUIRE(world.resources()[0].state() == astroparty::entities::ResourceState::Carried);
        const auto after = strategy.assignGoals(world, 0, {0});
        const bool retainedDisappearedResource =
            after[0].task.type == TeamTaskType::CollectResource && after[0].task.primaryTargetId == 0;
        CHECK_FALSE(retainedDisappearedResource);
    }

    TEST_CASE("death clears a task and respawn receives a fresh valid assignment") {
        SimulationConfig config = teamConfig();
        config.respawnDelayTicks = 5;
        MapDefinition map = buildMap({{300.0f, 800.0f}});
        map.shipSpawns[0] = ShipSpawnPoint{{500.0f, 500.0f}, 90.0f, 0};
        map.shipSpawns[3] = ShipSpawnPoint{{700.0f, 500.0f}, 270.0f, 1};
        World world(config, map);
        GlobalAssignmentTeamStrategy strategy;
        REQUIRE(strategy.assignGoals(world, 0, {0})[0].task.type != TeamTaskType::Inactive);

        std::vector<ShipAction> actions = noActions();
        actions[3].shoot = true;
        world.step(actions, world.config().fixedDeltaSeconds());
        for (int tick = 0; tick < 60 && world.ships()[0].isAlive(); ++tick) {
            world.step(noActions(), world.config().fixedDeltaSeconds());
        }
        REQUIRE_FALSE(world.ships()[0].isAlive());
        CHECK(strategy.assignGoals(world, 0, {0})[0].task.type == TeamTaskType::Inactive);

        for (int tick = 0; tick < config.respawnDelayTicks + 1 && !world.ships()[0].isAlive(); ++tick) {
            world.step(noActions(), world.config().fixedDeltaSeconds());
        }
        REQUIRE(world.ships()[0].isAlive());
        CHECK(strategy.assignGoals(world, 0, {0})[0].task.type != TeamTaskType::Inactive);
    }

    TEST_CASE("controller bundle exposes the exact stateful strategy instance driving its ships") {
        World world(teamConfig(), buildMap());
        auto controllerSet = astroparty::ai::makeTeamControllerSet(world, "global", "baseline");
        REQUIRE(controllerSet.strategies[0]->lastDecisionStats().assignmentsEvaluated == 0);

        (void)controllerSet.controllers[0]->decide(world, 0);

        CHECK(controllerSet.strategies[0]->lastDecisionStats().assignmentsEvaluated > 0);
    }
}
