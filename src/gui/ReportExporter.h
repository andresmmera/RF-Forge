#pragma once
/// \file ReportExporter.h
/// \brief PDF report of a project: schematics, block tables, budgets, scope
/// spectra with channel/ACLR measurements, and S-parameter plots.
/// \ingroup gui

#include <map>
#include <vector>

#include <QString>

#include "core/CascadeAnalysis.h"
#include "core/NetworkAnalysis.h"
#include "core/NoiseAnalysis.h"
#include "core/Project.h"
#include "dsp/Spectrum.h"

namespace rf {

class SchematicScene;

/// \brief Everything the report needs to know about one cell.
struct ReportCellData {
    Project::Cell* cell = nullptr;
    SchematicScene* scene = nullptr;                 ///< Used to draw the sheet.
    std::map<int, Spectrum> spectra;                 ///< Scope block id -> spectrum (empty: not simulated).
    const NetworkAnalysisResult* network = nullptr;  ///< Optional S-parameter sweeps.
    const NoiseAnalysisResult* noise = nullptr;      ///< Optional noise figure sweeps.
    std::vector<CascadeResult> cascades;
};

/// \brief Writes the report as a multi-page A4 landscape PDF.
///
/// Page order: cover and contents; then for each cell the schematic sheet
/// (with grid and title block), the block parameter table, the cascade budget,
/// one page per scope that has a spectrum (plot, channel power / ACLR table),
/// the S-parameter plots when an analyzer was run, and the noise figure plots.
///
/// \return false and fills `error` if the file cannot be written.
bool exportPdfReport(const QString& path, const QString& projectName,
                     const std::vector<ReportCellData>& cells, QString* error);

}  // namespace rf
