#include "astroparty/ai/ExactAssignmentSolver.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace astroparty::ai {

namespace {

constexpr double kTieTolerance = 1.0e-12;

void search(std::size_t agent, const std::vector<std::vector<std::optional<double>>>& utility,
            const std::vector<int>& capacities, std::vector<int>& usage, std::vector<std::size_t>& current,
            double currentUtility, ExactAssignmentResult& best, bool& found) {
    if (agent == utility.size()) {
        ++best.completeAssignmentsEvaluated;
        if (!found || currentUtility > best.totalUtility + kTieTolerance) {
            found = true;
            best.totalUtility = currentUtility;
            best.taskByAgent = current;
        }
        return;
    }

    for (std::size_t task = 0; task < capacities.size(); ++task) {
        if (!utility[agent][task].has_value()) {
            continue;
        }
        if (capacities[task] > 0 && usage[task] >= capacities[task]) {
            continue;
        }
        ++usage[task];
        current[agent] = task;
        search(agent + 1, utility, capacities, usage, current, currentUtility + *utility[agent][task], best, found);
        --usage[task];
    }
}

}  // namespace

ExactAssignmentResult solveExactAssignment(
    const std::vector<std::vector<std::optional<double>>>& utilityByAgentAndTask,
    const std::vector<int>& taskCapacity) {
    if (utilityByAgentAndTask.empty()) {
        return {};
    }
    if (taskCapacity.empty()) {
        throw std::invalid_argument("solveExactAssignment: at least one task is required");
    }
    for (const auto& row : utilityByAgentAndTask) {
        if (row.size() != taskCapacity.size()) {
            throw std::invalid_argument("solveExactAssignment: utility rows must match task capacity count");
        }
    }
    for (const int capacity : taskCapacity) {
        if (capacity < 0) {
            throw std::invalid_argument("solveExactAssignment: capacities must be non-negative");
        }
    }

    ExactAssignmentResult result;
    result.totalUtility = -std::numeric_limits<double>::infinity();
    std::vector<int> usage(taskCapacity.size(), 0);
    std::vector<std::size_t> current(utilityByAgentAndTask.size(), 0);
    bool found = false;
    search(0, utilityByAgentAndTask, taskCapacity, usage, current, 0.0, result, found);
    if (!found) {
        result.taskByAgent.clear();
    }
    return result;
}

}  // namespace astroparty::ai
