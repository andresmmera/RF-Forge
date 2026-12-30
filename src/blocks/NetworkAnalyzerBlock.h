#pragma once
/// \file NetworkAnalyzerBlock.h
/// Two-port network analyzer (VNA). Its output is port 1 and its
/// input is port 2. The device under test is the chain of blocks between them;
/// each port can be wired to the input or to the output of the chain.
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
    QString inputName(int) const override { return QStringLiteral("Port 2"); }
    QString outputName(int) const override { return QStringLiteral("Port 1"); }
    Signal process(const Signal* input, QStringList& log) const override;

    /// Name of the network display ("Network 1" ...) in which the sweep appears.
    QString displayName() const { return text("display"); }
};

}  // namespace rf
