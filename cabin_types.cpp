#include "cabin_types.h"

namespace cabin {

const char* riskName(int level) {
  switch (level) {
    case RISK_SAFE: return "SAFE";
    case RISK_CAUTION: return "CAUTION";
    case RISK_WARNING: return "WARNING";
    case RISK_HAZARD: return "HAZARD";
    default: return "?";
  }
}

RiskLevel clampRisk(int level) {
  if (level < 0) return RISK_SAFE;
  if (level > 3) return RISK_HAZARD;
  return static_cast<RiskLevel>(level);
}

}  // namespace cabin
