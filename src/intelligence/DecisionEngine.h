#pragma once

#include "security/PermissionPolicy.h"

namespace esheep {

// What to do with a learned pattern right now.
enum class Verdict {
    Observe, // keep watching; suggest nothing
    Ask,     // suggest it and wait for the user's approval
    Act,     // move matching files without asking
};

// Turns a pattern's score into a verdict, then lets PermissionPolicy have the
// last word:
//   score < 0.6                       -> Observe
//   0.6 <= score < 0.9                -> Ask
//   score >= 0.9 and examples >= 10   -> Act, only if the policy allows the
//                                        move without asking; otherwise Ask
// Ask becomes Observe when the policy denies showing suggestions.
class DecisionEngine {
public:
    static constexpr double askThreshold = 0.6;
    static constexpr double actThreshold = 0.9;
    static constexpr int minExamplesToAct = 10;

    // examples: the number of user verdicts (accepts + rejects).
    // authorisedBefore: the user granted automation for this pattern.
    static Verdict decide(double score, int examples, PermissionLevel level, bool authorisedBefore);

    static const char *name(Verdict v); // "observe", "ask", "act"
};

} // namespace esheep
