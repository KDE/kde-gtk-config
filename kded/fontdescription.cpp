// SPDX-FileCopyrightText: 2026 Alexander Berg <wehrwolfmann@gmail.com>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include "fontdescription.h"

#include <QFont>
#include <QString>

#include <pango/pango.h>

#include <cstdlib>

namespace
{
PangoStyle toPangoStyle(QFont::Style style)
{
    switch (style) {
    case QFont::StyleItalic:
        return PANGO_STYLE_ITALIC;
    case QFont::StyleOblique:
        return PANGO_STYLE_OBLIQUE;
    case QFont::StyleNormal:
        break;
    }
    return PANGO_STYLE_NORMAL;
}

PangoStretch toPangoStretch(int stretch)
{
    if (stretch == QFont::AnyStretch) {
        return PANGO_STRETCH_NORMAL;
    }

    // QFont takes any value from 1 to 4000, Pango only has these steps.
    struct Step {
        int qt;
        PangoStretch pango;
    };
    static constexpr Step steps[] = {
        {QFont::UltraCondensed, PANGO_STRETCH_ULTRA_CONDENSED},
        {QFont::ExtraCondensed, PANGO_STRETCH_EXTRA_CONDENSED},
        {QFont::Condensed, PANGO_STRETCH_CONDENSED},
        {QFont::SemiCondensed, PANGO_STRETCH_SEMI_CONDENSED},
        {QFont::Unstretched, PANGO_STRETCH_NORMAL},
        {QFont::SemiExpanded, PANGO_STRETCH_SEMI_EXPANDED},
        {QFont::Expanded, PANGO_STRETCH_EXPANDED},
        {QFont::ExtraExpanded, PANGO_STRETCH_EXTRA_EXPANDED},
        {QFont::UltraExpanded, PANGO_STRETCH_ULTRA_EXPANDED},
    };

    const Step *nearest = &steps[0];
    for (const Step &step : steps) {
        if (std::abs(step.qt - stretch) < std::abs(nearest->qt - stretch)) {
            nearest = &step;
        }
    }
    return nearest->pango;
}
}

QString pangoFontName(const QFont &font)
{
    g_autoptr(PangoFontDescription) description = pango_font_description_new();
    pango_font_description_set_family(description, font.family().toUtf8().constData());
    // QFont::Weight uses the same 100–900 scale as PangoWeight.
    pango_font_description_set_weight(description, static_cast<PangoWeight>(font.weight()));
    pango_font_description_set_style(description, toPangoStyle(font.style()));
    pango_font_description_set_stretch(description, toPangoStretch(font.stretch()));
    if (font.pointSizeF() > 0) {
        pango_font_description_set_size(description, qRound(font.pointSizeF() * PANGO_SCALE));
    }
    g_autofree char *name = pango_font_description_to_string(description);
    return QString::fromUtf8(name);
}
