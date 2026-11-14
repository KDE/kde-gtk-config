// SPDX-FileCopyrightText: 2026 Alexander Berg <wehrwolfmann@gmail.com>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#include <QFont>
#include <QTest>

#include <pango/pango.h>

#include "fontdescription.h"

using namespace Qt::StringLiterals;

class FontDescriptionTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void testPangoFontName_data()
    {
        QTest::addColumn<QString>("family");
        QTest::addColumn<int>("weight");
        QTest::addColumn<int>("style");
        QTest::addColumn<int>("stretch");
        QTest::addColumn<qreal>("pointSize");
        QTest::addColumn<QString>("expected");

        // clang-format off
        QTest::newRow("plain") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans 10"_s;
        QTest::newRow("single word") << u"Hack"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Hack 10"_s;
        QTest::newRow("fractional size") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.5 << u"Noto Sans 10.5"_s;
        // BUG 512358: without the comma Pango reads "Roboto" with condensed width.
        QTest::newRow("family ends in width") << u"Roboto Condensed"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 12.0 << u"Roboto Condensed, 12"_s;
        QTest::newRow("family ends in weight") << u"Fira Sans Semibold"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Fira Sans Semibold, 10"_s;
        QTest::newRow("family ends in style") << u"Foo Italic"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Foo Italic, 10"_s;
        QTest::newRow("thin") << u"Noto Sans"_s << int(QFont::Thin) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Thin 10"_s;
        QTest::newRow("extra light") << u"Noto Sans"_s << int(QFont::ExtraLight) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Ultra-Light 10"_s;
        QTest::newRow("light") << u"Noto Sans"_s << int(QFont::Light) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Light 10"_s;
        QTest::newRow("medium") << u"Noto Sans"_s << int(QFont::Medium) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Medium 10"_s;
        QTest::newRow("demibold") << u"Noto Sans"_s << int(QFont::DemiBold) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Semi-Bold 10"_s;
        QTest::newRow("bold") << u"Noto Sans"_s << int(QFont::Bold) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Bold 10"_s;
        QTest::newRow("extra bold") << u"Noto Sans"_s << int(QFont::ExtraBold) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Ultra-Bold 10"_s;
        QTest::newRow("black") << u"Noto Sans"_s << int(QFont::Black) << int(QFont::StyleNormal) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Heavy 10"_s;
        QTest::newRow("italic") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleItalic) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Italic 10"_s;
        QTest::newRow("oblique") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleOblique) << int(QFont::AnyStretch) << 10.0 << u"Noto Sans Oblique 10"_s;
        QTest::newRow("condensed") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::Condensed) << 10.0 << u"Noto Sans Condensed 10"_s;
        QTest::newRow("unstretched") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << int(QFont::Unstretched) << 10.0 << u"Noto Sans 10"_s;
        QTest::newRow("between steps") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << 80 << 10.0 << u"Noto Sans Condensed 10"_s;
        QTest::newRow("beyond ultra expanded") << u"Noto Sans"_s << int(QFont::Normal) << int(QFont::StyleNormal) << 400 << 10.0 << u"Noto Sans Ultra-Expanded 10"_s;
        QTest::newRow("all together") << u"Roboto Condensed"_s << int(QFont::Bold) << int(QFont::StyleItalic) << int(QFont::SemiExpanded) << 9.0 << u"Roboto Condensed, Bold Italic Semi-Expanded 9"_s;
        // clang-format on
    }

    void testPangoFontName()
    {
        QFETCH(QString, family);
        QFETCH(int, weight);
        QFETCH(int, style);
        QFETCH(int, stretch);
        QFETCH(qreal, pointSize);
        QFETCH(QString, expected);

        QFont font(family);
        font.setWeight(static_cast<QFont::Weight>(weight));
        font.setStyle(static_cast<QFont::Style>(style));
        font.setStretch(stretch);
        font.setPointSizeF(pointSize);

        const QString name = pangoFontName(font);
        QCOMPARE(name, expected);

        // Pango must read the family back unchanged.
        g_autoptr(PangoFontDescription) parsed = pango_font_description_from_string(name.toUtf8().constData());
        QCOMPARE(QString::fromUtf8(pango_font_description_get_family(parsed)), family);
    }

    void testFromKdeglobals()
    {
        // As kdeglobals stores it.
        QFont font;
        QVERIFY(font.fromString(u"Roboto Condensed,12,-1,5,400,0,0,0,0,0,0,0,0,0,0,1"_s));
        QCOMPARE(pangoFontName(font), u"Roboto Condensed, 12"_s);
    }
};

QTEST_GUILESS_MAIN(FontDescriptionTest)

#include "fontdescriptiontest.moc"
