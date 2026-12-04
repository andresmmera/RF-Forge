#pragma once
/// \file Style.h
/// \brief Shared GUI helpers.
/// \ingroup gui

#include <QFont>

namespace rf {

/// \brief A font sized in pixels.
///
/// Everything drawn on the schematic sheet, the plots and the PDF report uses
/// pixel fonts, so the layout is identical on screen and in the PDF (point
/// sizes would scale with the output device resolution).
inline QFont pixelFont(int pixels, bool bold = false) {
    QFont f;
    f.setPixelSize(pixels);
    f.setBold(bold);
    return f;
}

}  // namespace rf
