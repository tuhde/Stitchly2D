// Stitchly2D - pattern preparation for knitting. GPLv3, see LICENSE.
#ifndef STITCHCORE_STITCHSIZE_H
#define STITCHCORE_STITCHSIZE_H

#include <QString>
#include <QVector>
#include <QtGlobal>

namespace stitchcore
{

/**
 * @brief Size of one stitch: its width and the height of one row, both in millimetres.
 *
 * This is the stored form. Gauges (stitches and rows per 10 cm or per inch) are calculated from it on the fly.
 */
struct StitchSize
{
    qreal stitchWidthMm = 5.0;
    qreal rowHeightMm   = 3.5;

    bool  isValid() const;

    // Derived gauges
    qreal stitchesPer10cm() const;
    qreal rowsPer10cm() const;
    qreal stitchesPerInch() const;
    qreal rowsPerInch() const;

    // Construct from a gauge
    static StitchSize fromPer10cm(qreal stitchesPer10cm, qreal rowsPer10cm);
    static StitchSize fromPerInch(qreal stitchesPerInch, qreal rowsPerInch);
};

/**
 * @brief How the numbers of a swatch are given.
 *
 * Internal: millimetres per stitch and per row (the stored form). German and UK: stitches and rows on 10 cm.
 * US: stitches and rows on 4 inches (101.6 mm). Only the entry and display differ; the size is stored in mm.
 */
enum class SwatchType
{
    Internal,
    German,
    UK,
    US
};

/** All swatch types, in the order they are offered. */
QVector<SwatchType> allSwatchTypes();
/** The key in files: "internal", "de", "uk", "us". */
QString swatchTypeKey(SwatchType type);
/** The type of a key; false if the key is unknown. */
bool swatchTypeFromKey(const QString &key, SwatchType &type);
/** The name shown to the user, in the program's language. */
QString swatchTypeDisplayName(SwatchType type);

/** The two numbers of a swatch: stitches and rows (Internal: stitch width and row height in mm). */
struct SwatchValues
{
    qreal stitches = 0;
    qreal rows     = 0;
};

/** The numbers a swatch of this type shows for a stitch size. */
SwatchValues toSwatch(const StitchSize &size, SwatchType type);
/** The stitch size of a swatch of this type; invalid if a number is 0 or less. */
StitchSize fromSwatch(const SwatchValues &values, SwatchType type);

}

#endif
