#pragma once
/// \file ChannelMeasurement.h
/// Channel power and adjacent-channel leakage ratio (ACLR) from a Spectrum.
///
/// A ChannelPlan describes the wanted channel and a set of equally spaced
/// adjacent channels on both sides. Power in each channel is the integral of
/// the spectrum over its bandwidth (edge bins are weighted by overlap).
/// ACLR of an adjacent channel = channel power - adjacent power, in dB
/// (larger is better).

#include <vector>

#include <QString>
#include <QStringList>

#include "dsp/Spectrum.h"

namespace rf {

/// \brief Where and how wide the wanted and adjacent channels are.
struct ChannelPlan {
    bool enabled = false;
    double offsetHz = 0.0;             ///< Wanted-channel centre relative to the signal centre (or absolute, see below).
    bool absolutePosition = false;     ///< True: offsetHz is the absolute RF frequency of the channel centre.
    double bandwidthHz = 0.0;          ///< Wanted-channel integration bandwidth.
    double spacingHz = 0.0;            ///< Centre-to-centre spacing of adjacent channels.
    double adjacentBandwidthHz = 0.0;  ///< Integration bandwidth of adjacent channels.
    int adjacentCount = 1;             ///< Adjacent channels on each side.
};

/// \brief Measured power (and ACLR) of one channel.
struct ChannelResult {
    QString label;  ///< "Channel", "Adj -1", "Adj +1", ...
    bool isMain = false;
    double centerHz = 0.0;
    double bandwidthHz = 0.0;
    bool inSpan = false;      ///< False if the band extends beyond the simulated bandwidth.
    double powerDbm = 0.0;    ///< NaN if not in span.
    double aclrDb = 0.0;      ///< Adjacent channels only; NaN otherwise.
};

/// \brief All measured channels of one spectrum.
struct ChannelMeasurement {
    /// channels[0] is the wanted channel, followed by adjacent channels
    /// ordered -1, +1, -2, +2, ... Empty if the plan is disabled.
    std::vector<ChannelResult> channels;
};

/// Measures the channels of a plan on a spectrum.
ChannelMeasurement measureChannels(const Spectrum& spectrum, const ChannelPlan& plan);

namespace ChannelPresets {
/// Wanted-channel plans matching the OFDM source presets ("LTE 20 MHz", ...).
QStringList names();
ChannelPlan byName(const QString& name);
}  // namespace ChannelPresets

}  // namespace rf
