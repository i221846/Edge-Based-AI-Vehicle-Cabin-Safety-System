#include "arbiter.h"

namespace cabin {

RiskLevel arbitrate(RiskLevel rule_level, RiskLevel ai_level, bool ai_valid) {
  if (!ai_valid) return rule_level;                  // no AI -> rules decide alone
  int cap = static_cast<int>(rule_level) + 1;        // AI may add at most one level
  if (cap > RISK_HAZARD) cap = RISK_HAZARD;
  int ai = static_cast<int>(ai_level);
  if (ai > cap) ai = cap;
  int fin = static_cast<int>(rule_level);
  if (ai > fin) fin = ai;                            // never below the rule level
  return clampRisk(fin);
}

}  // namespace cabin
