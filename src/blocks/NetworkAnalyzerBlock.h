#pragma once
/// \file NetworkAnalyzerBlock.h
/// Two-port network analyzer (VNA). Its OUTPUT is port 1 (stimulus) and its
/// INPUT is port 2: wire output -> device under test -> input. The device is
/// the chain of blocks between the two ports.
///
/// The block holds the sweep settings only; the sweep itself is run by
/// runNetworkAnalysis() (core/NetworkAnalysis.h). It plays no part in the
/// time-domain simulation.

#include "core/Block.h"

namespace rf {

/// \brief Two-port network analyzer: sweep settings for runNetworkAnalysis().
class NetworkAnalyzerBlock : public Block {
public:
    static inline const QString kTypeName = QStringLiteral("Network Analyzer");

    explicit NetworkAnalyzerBlock(int id);

    Kind kind() const override { return Kind::Analyzer; }
    QString typeName() const override { return kTypeName; }
    QString summary() const override;
    Signal process(const Signal* input, QStringList& log) const override;

    /// Name of the network display ("Network 1" ...) in which the sweep appears.
    QString displayName() const { return text("display"); }
};

}  // namespace rf
