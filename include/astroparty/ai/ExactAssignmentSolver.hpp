#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace astroparty::ai {

// Exact solution of a small capacitated assignment problem. Rows are agents,
// columns are tasks, nullopt is an infeasible edge, and taskCapacity[j] is
// the maximum number of agents allowed on task j (0 means unlimited).
// Tasks may remain unused. Deterministic row/column traversal provides stable
// tie-breaking without perturbing the declared utilities.
struct ExactAssignmentResult {
    std::vector<std::size_t> taskByAgent;
    double totalUtility = 0.0;
    std::uint64_t completeAssignmentsEvaluated = 0;
};

[[nodiscard]] ExactAssignmentResult solveExactAssignment(
    const std::vector<std::vector<std::optional<double>>>& utilityByAgentAndTask,
    const std::vector<int>& taskCapacity);

}  // namespace astroparty::ai
