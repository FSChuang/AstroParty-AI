#include "astroparty/ai/TeamControllerFactory.hpp"

#include "astroparty/ai/TeamShipController.hpp"
#include "astroparty/ai/TeamStrategyFactory.hpp"

namespace astroparty::ai {

TeamControllerSet makeTeamControllerSet(const core::World& world, const std::string& team0StrategyName,
                                        const std::string& team1StrategyName) {
    std::vector<int> team0Ships;
    std::vector<int> team1Ships;
    for (std::size_t i = 0; i < world.ships().size(); ++i) {
        (world.teamIdOfShip(static_cast<int>(i)) == 0 ? team0Ships : team1Ships).push_back(static_cast<int>(i));
    }

    TeamControllerSet result;
    result.strategies[0] = makeTeamStrategyByName(team0StrategyName);
    result.strategies[1] = makeTeamStrategyByName(team1StrategyName);

    result.controllers.resize(world.ships().size());
    for (const int shipId : team0Ships) {
        result.controllers[static_cast<std::size_t>(shipId)] =
            std::make_unique<TeamShipController>(result.strategies[0], 0, team0Ships);
    }
    for (const int shipId : team1Ships) {
        result.controllers[static_cast<std::size_t>(shipId)] =
            std::make_unique<TeamShipController>(result.strategies[1], 1, team1Ships);
    }
    return result;
}

std::vector<std::unique_ptr<input::IShipController>> makeTeamControllers(const core::World& world,
                                                                           const std::string& team0StrategyName,
                                                                           const std::string& team1StrategyName) {
    return makeTeamControllerSet(world, team0StrategyName, team1StrategyName).controllers;
}

}  // namespace astroparty::ai
