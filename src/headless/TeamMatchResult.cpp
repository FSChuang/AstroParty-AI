#include "astroparty/headless/TeamMatchResult.hpp"

#include <nlohmann/json.hpp>

namespace astroparty::headless {

namespace {

const char* outcomeToString(TeamMatchResultOutcome outcome) {
    switch (outcome) {
        case TeamMatchResultOutcome::TeamWon:
            return "TeamWon";
        case TeamMatchResultOutcome::Draw:
            return "Draw";
        case TeamMatchResultOutcome::Timeout:
            return "Timeout";
    }
    return "Timeout";  // Unreachable for a valid enum value; keeps -Wreturn-type satisfied.
}

const char* terminationReasonToString(TeamMatchTerminationReason reason) {
    switch (reason) {
        case TeamMatchTerminationReason::ScoreLimit:
            return "ScoreLimit";
        case TeamMatchTerminationReason::TimeLimitDecision:
            return "TimeLimitDecision";
        case TeamMatchTerminationReason::TimeLimitDraw:
            return "TimeLimitDraw";
        case TeamMatchTerminationReason::ExternalRunnerTimeout:
            return "ExternalRunnerTimeout";
    }
    return "ExternalRunnerTimeout";
}

}  // namespace

std::string TeamMatchResult::toJsonString() const {
    nlohmann::json json;
    json["schemaVersion"] = 2;
    json["outcome"] = outcomeToString(outcome);
    json["terminationReason"] = terminationReasonToString(terminationReason);
    json["winningTeamId"] = winningTeamId ? nlohmann::json(*winningTeamId) : nlohmann::json(nullptr);
    json["ticksElapsed"] = ticksElapsed;
    json["teamScores"] = teamScores;
    json["resourcesCollected"] = resourcesCollected;
    json["shipsDestroyed"] = shipsDestroyed;
    return json.dump(2);
}

}  // namespace astroparty::headless
