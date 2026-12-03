#include "intelligence/DecisionEngine.h"

#include <cmath>

namespace esheep {

Verdict DecisionEngine::decide(double score, int examples, PermissionLevel level, bool authorisedBefore)
{
    if (!std::isfinite(score)) {
        return Verdict::Observe;
    }
    Verdict wanted = Verdict::Observe;
    if (score >= actThreshold && examples >= minExamplesToAct) {
        wanted = Verdict::Act;
    } else if (score >= askThreshold) {
        wanted = Verdict::Ask;
    }

    if (wanted == Verdict::Act
        && PermissionPolicy::decide(level, Action::MoveFile, authorisedBefore) != Decision::Allow) {
        wanted = Verdict::Ask;
    }
    if (wanted == Verdict::Ask && PermissionPolicy::decide(level, Action::ShowSuggestion) == Decision::Deny) {
        wanted = Verdict::Observe;
    }
    return wanted;
}

const char *DecisionEngine::name(Verdict v)
{
    switch (v) {
    case Verdict::Observe:
        return "observe";
    case Verdict::Ask:
        return "ask";
    case Verdict::Act:
        return "act";
    }
    return "observe";
}

} // namespace esheep
