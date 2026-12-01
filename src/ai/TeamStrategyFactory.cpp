#include "astroparty/ai/TeamStrategyFactory.hpp"

#include <stdexcept>

#include "astroparty/ai/BaselineTeamStrategy.hpp"
#include "astroparty/ai/FixedRoleTeamStrategy.hpp"
#include "astroparty/ai/GlobalAssignmentTeamStrategy.hpp"
#include "astroparty/ai/HysteresisTeamStrategy.hpp"
#include "astroparty/ai/UtilityTeamStrategy.hpp"

namespace astroparty::ai {

std::shared_ptr<ITeamStrategy> makeTeamStrategyByName(const std::string& name) {
    if (name == "strategic") {
        return std::make_shared<UtilityTeamStrategy>();
    }
    if (name == "baseline") {
        return std::make_shared<BaselineTeamStrategy>();
    }
    if (name == "baseline-shooting") {
        return std::make_shared<BaselineTeamStrategy>(true);
    }
    if (name == "fixed") {
        return std::make_shared<FixedRoleTeamStrategy>();
    }
    if (name == "hysteresis") {
        return std::make_shared<HysteresisTeamStrategy>();
    }
    if (name == "global") {
        return std::make_shared<GlobalAssignmentTeamStrategy>();
    }
    if (name == "global-no-switch") {
        GlobalAssignmentConfig config;
        config.switchingPenalty = 0.0;
        return std::make_shared<GlobalAssignmentTeamStrategy>(config);
    }
    throw std::invalid_argument("Unknown team strategy '" + name +
                                 "': expected 'strategic', 'baseline', 'baseline-shooting', 'fixed', "
                                 "'hysteresis', 'global', or 'global-no-switch'");
}

}  // namespace astroparty::ai
