#include "stitchsize.h"

#include <QCoreApplication>

namespace stitchcore
{

namespace
{
const qreal mmPerInch = 25.4;
}

bool StitchSize::isValid() const
{
    return stitchWidthMm > 0 && rowHeightMm > 0;
}

qreal StitchSize::stitchesPer10cm() const { return isValid() ? 100.0 / stitchWidthMm : 0.0; }
qreal StitchSize::rowsPer10cm() const { return isValid() ? 100.0 / rowHeightMm : 0.0; }
qreal StitchSize::stitchesPerInch() const { return isValid() ? mmPerInch / stitchWidthMm : 0.0; }
qreal StitchSize::rowsPerInch() const { return isValid() ? mmPerInch / rowHeightMm : 0.0; }

StitchSize StitchSize::fromPer10cm(qreal stitches, qreal rows)
{
    StitchSize s;
    s.stitchWidthMm = stitches > 0 ? 100.0 / stitches : 0.0;
    s.rowHeightMm   = rows > 0 ? 100.0 / rows : 0.0;
    return s;
}

StitchSize StitchSize::fromPerInch(qreal stitches, qreal rows)
{
    StitchSize s;
    s.stitchWidthMm = stitches > 0 ? mmPerInch / stitches : 0.0;
    s.rowHeightMm   = rows > 0 ? mmPerInch / rows : 0.0;
    return s;
}

QVector<SwatchType> allSwatchTypes()
{
    return {SwatchType::Internal, SwatchType::German, SwatchType::UK, SwatchType::US};
}

QString swatchTypeKey(SwatchType type)
{
    switch (type)
    {
        case SwatchType::German: return QStringLiteral("de");
        case SwatchType::UK:     return QStringLiteral("uk");
        case SwatchType::US:     return QStringLiteral("us");
        case SwatchType::Internal: break;
    }
    return QStringLiteral("internal");
}

bool swatchTypeFromKey(const QString &key, SwatchType &type)
{
    for (SwatchType t : allSwatchTypes())
    {
        if (swatchTypeKey(t) == key)
        {
            type = t;
            return true;
        }
    }
    return false;
}

QString swatchTypeDisplayName(SwatchType type)
{
    switch (type)
    {
        case SwatchType::German: return QCoreApplication::translate("SwatchType", "German (per 10 cm)");
        case SwatchType::UK:     return QCoreApplication::translate("SwatchType", "UK (per 10 cm)");
        case SwatchType::US:     return QCoreApplication::translate("SwatchType", "US (per 4 in)");
        case SwatchType::Internal: break;
    }
    return QCoreApplication::translate("SwatchType", "mm per stitch and row");
}

namespace
{
/** The length a German, UK or US swatch counts on, in mm. */
qreal swatchLengthMm(SwatchType type)
{
    return type == SwatchType::US ? 4 * mmPerInch : 100.0;
}
}

SwatchValues toSwatch(const StitchSize &size, SwatchType type)
{
    if (!size.isValid()) return SwatchValues();
    if (type == SwatchType::Internal) return SwatchValues{size.stitchWidthMm, size.rowHeightMm};
    const qreal length = swatchLengthMm(type);
    return SwatchValues{length / size.stitchWidthMm, length / size.rowHeightMm};
}

StitchSize fromSwatch(const SwatchValues &values, SwatchType type)
{
    StitchSize s;
    if (type == SwatchType::Internal)
    {
        s.stitchWidthMm = values.stitches;
        s.rowHeightMm = values.rows;
        return s;
    }
    const qreal length = swatchLengthMm(type);
    s.stitchWidthMm = values.stitches > 0 ? length / values.stitches : 0.0;
    s.rowHeightMm = values.rows > 0 ? length / values.rows : 0.0;
    return s;
}

}
