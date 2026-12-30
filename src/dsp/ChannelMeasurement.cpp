#include "dsp/ChannelMeasurement.h"

#include <cmath>
#include <utility>

namespace rf {
namespace ChannelPresets {
namespace {

/// Occupied bandwidth = used subcarriers x spacing; adjacent channels are
/// the same width and one channel bandwidth away (E-UTRA / NR style ACLR).
const std::vector<std::pair<QString, ChannelPlan>>& table() {
    auto make = [](double occupiedMHz, double spacingMHz) {
        ChannelPlan p;
        p.enabled = true;
        p.bandwidthHz = occupiedMHz * 1e6;
        p.spacingHz = spacingMHz * 1e6;
        p.adjacentBandwidthHz = occupiedMHz * 1e6;
        return p;
    };
    static const std::vector<std::pair<QString, ChannelPlan>> presets = {
        {"LTE 5 MHz", make(4.5, 5.0)},
        {"LTE 10 MHz", make(9.0, 10.0)},
        {"LTE 20 MHz", make(18.0, 20.0)},
        {"NR 20 MHz (15 kHz SCS)", make(19.08, 20.0)},
        {"NR 50 MHz (30 kHz SCS)", make(47.88, 50.0)},
        {"NR 100 MHz (30 kHz SCS)", make(98.28, 100.0)},
        {"NR 400 MHz (120 kHz SCS, FR2)", make(380.16, 400.0)},
        {"Wi-Fi 20 MHz (802.11a/g/n)", make(16.25, 20.0)},
        {"Wi-Fi 80 MHz (802.11ac)", make(75.625, 80.0)},
        {"Wi-Fi 6 80 MHz (802.11ax)", make(76.5625, 80.0)},
        {"Wi-Fi 6 160 MHz (802.11ax)", make(153.125, 160.0)},
    };
    return presets;
}

}  // namespace

QStringList names() {
    QStringList list;
    for (const auto& p : table()) list << p.first;
    return list;
}

ChannelPlan byName(const QString& name) {
    for (const auto& p : table()) {
        if (p.first == name) return p.second;
    }
    return table().front().second;
}

}  // namespace ChannelPresets

ChannelMeasurement measureChannels(const Spectrum& s, const ChannelPlan& plan) {
    ChannelMeasurement result;
    if (!plan.enabled || s.freqHz.size() < 2) return result;

    const double signalCenter = s.centerHz;  // 0 for real signals: offsets are then absolute frequencies
    const double nan = std::nan("");

    auto measure = [&](const QString& label, double center, double bandwidth, bool isMain) {
        ChannelResult r;
        r.label = label;
        r.isMain = isMain;
        r.centerHz = center;
        r.bandwidthHz = bandwidth;
        const double lo = center - bandwidth / 2.0, hi = center + bandwidth / 2.0;
        r.inSpan = lo >= s.freqHz.front() - s.binWidthHz / 2.0 && hi <= s.freqHz.back() + s.binWidthHz / 2.0;
        r.powerDbm = r.inSpan ? bandPowerDbm(s, lo, hi) : nan;
        r.aclrDb = nan;
        return r;
    };

    const double mainCenter = plan.absolutePosition ? plan.offsetHz : signalCenter + plan.offsetHz;
    result.channels.push_back(measure("Channel", mainCenter, plan.bandwidthHz, true));
    const double mainPower = result.channels.front().powerDbm;

    for (int k = 1; k <= plan.adjacentCount; ++k) {
        for (int direction : {-1, +1}) {
            ChannelResult r = measure(QString("Adj %1%2").arg(direction < 0 ? "-" : "+").arg(k),
                                      mainCenter + direction * k * plan.spacingHz,
                                      plan.adjacentBandwidthHz, false);
            r.aclrDb = mainPower - r.powerDbm;  // NaN propagates if out of span
            result.channels.push_back(r);
        }
    }
    return result;
}

}  // namespace rf
