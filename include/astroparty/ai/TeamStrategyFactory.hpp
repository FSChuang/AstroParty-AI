#pragma once

#include <memory>
#include <string>

#include "astroparty/ai/TeamStrategy.hpp"

namespace astroparty::ai {

// Builds a team strategy by name. Shared by the headless and graphical
// entry points and experiment pipeline so every caller
// selects strategies the exact same way. Throws std::invalid_argument for
// any other name.
//
//   "strategic"  -- UtilityTeamStrategy: the original dynamic,
//                   recomputed-every-tick priority-rule/greedy assignment (see
//                   docs/ARCHITECTURE.md's "Team-level strategic AI"
//                   section). Unchanged since Milestone 3.
//   "baseline"   -- BaselineTeamStrategy: the simpler fixed-role-by-index
//                   opponent with a reactive Defender, used since
//                   Milestone 3 as the primary comparison point (see
//                   docs/ARCHITECTURE.md's "Baseline opponent" section).
//                   Unchanged.
//   "baseline-shooting" -- corrected baseline whose reactive Defender
//                   attacks intruders; "baseline" remains the historical
//                   non-shooting comparator for reproducibility.
//   "fixed"      -- FixedRoleTeamStrategy (Milestone 5): a literally fixed
//                   Collector/Defender/Interceptor assignment by ship
//                   index, never reassigned for strategic reasons.
//   "hysteresis" -- HysteresisTeamStrategy (Milestone 5): UtilityTeamStrategy's
//                   same priority logic, with Interceptor/Escort role
//                   commitment (a minimum hold duration plus a wider exit
//                   threshold) to resist threshold oscillation -- see
//                   docs/AI_EVALUATION.md.
//   "global"     -- GlobalAssignmentTeamStrategy: exact capacitated
//                   assignment under an explicit utility model and concrete
//                   task switching cost.
//   "global-no-switch" -- the otherwise identical zero-switch-cost ablation.
[[nodiscard]] std::shared_ptr<ITeamStrategy> makeTeamStrategyByName(const std::string& name);

}  // namespace astroparty::ai
