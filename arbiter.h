// =============================================================================
// arbiter.h  -  Combines the rule layer and the AI model into ONE final answer.
// Two safety guarantees:
//   1. The final risk is NEVER lower than the rule-based risk (safety floor).
//   2. The AI can raise the risk by at most ONE level above the rule-based risk
//      (so a wrong AI cannot create a huge false alarm on its own).
// =============================================================================
#pragma once
#include "cabin_types.h"

namespace cabin {

RiskLevel arbitrate(RiskLevel rule_level, RiskLevel ai_level, bool ai_valid);

}  // namespace cabin
