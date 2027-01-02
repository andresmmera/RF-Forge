#pragma once
/// \file EvmAnalysis.h
/// \brief EVM at a scope: finds the source whose data the signal carries.
/// \ingroup core

#include "core/Circuit.h"
#include "dsp/Evm.h"

namespace rf {

/// \brief EVM measured by one scope.
struct ScopeEvm {
    bool valid = false;
    QString sourceName;  ///< The source that the receiver recognized.
    EvmResult result;
    QString message;     ///< Why there is no result, or what was measured; for the log.
};

/// \brief Measures the channel of a scope against every OFDM source upstream with the waveform chosen in the
/// scope ("Channel / ACLR"). The one that fits best counts: if an interferer hides the wanted signal, it is
/// the interferer that is received. Never throws.
ScopeEvm measureScopeEvm(const Circuit& circuit, int scopeId, const Signal& signal);

}  // namespace rf
