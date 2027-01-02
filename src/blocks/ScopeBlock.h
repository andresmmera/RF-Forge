#pragma once
/// \file ScopeBlock.h
/// Spectrum probe. Connect its input to any output port to see the spectrum
/// at that point. It is transparent: the signal passes through unchanged, so
/// it can also be inserted in-line, and an output may feed several scopes.
///
/// The block itself does no analysis. The GUI reads the signal on the wire
/// entering the scope and plots its spectrum.

#include "core/Block.h"
#include "dsp/ChannelMeasurement.h"
#include "dsp/OfdmGenerator.h"

namespace rf {

/// \brief Transparent spectrum probe with optional channel power / ACLR measurement.
class ScopeBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Scope");

    explicit ScopeBlock(int id);

    Kind kind() const override { return Kind::Scope; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;
    TwoPort modelTwoPort(double freqHz) const override { (void)freqHz; return TwoPort::thru(); }
    bool isParameterVisible(const QString& key) const override;

    /// Channel-power / ACLR set-up; `enabled` is false when "Channel / ACLR" is Off.
    ChannelPlan channelPlan() const;

    /// Whether the EVM of the channel is measured.
    bool measuresEvm() const { return text("evm") == "On" && hasOfdmPreset(); }

    /// Whether the trace is drawn in the plot (parameter "Show trace").
    bool isShown() const { return text("visible") == "Yes"; }
    /// Name of the spectrum display ("Spectrum 1" ...) in which the trace appears.
    QString displayName() const { return text("display"); }

private:
    bool hasOfdmPreset() const { return OfdmPresets::names().contains(text("channelPreset")); }
};

}  // namespace rf
