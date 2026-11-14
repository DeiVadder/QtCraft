// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Own icons instead of the round lump (decisions E-1455 to E-1457): the food and drop patterns draw
// a shape with a darker outline on a transparent background, and no item of the base content
// still uses the lump.

#include "clientcore/textures/QcTextureSpec.h"
#include "clientcore/textures/QcTextureSynthesizer.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"

#include <QImage>
#include <QPoint>
#include <QTest>

#include <array>
#include <optional>

using namespace Qt::StringLiterals;

namespace {

// The textures that showed the lump before package 102.5.
constexpr std::array formerLumps = {
    "baked_potato", "black_dye", "blue_dye", "brown_dye", "charcoal", "clay_ball", "cooked_beef", "cooked_chicken",
    "cooked_cod", "cooked_mutton", "cooked_porkchop", "cooked_salmon", "cyan_dye", "egg", "experience_orb",
    "fermented_spider_eye", "fireball", "fishing_bobber", "flint", "fungus_on_a_stick", "gray_dye", "green_dye",
    "light_blue_dye", "light_gray_dye", "lime_dye", "magenta_dye", "magma_cream", "orange_dye", "pink_dye", "potato",
    "purple_dye", "raw_beef", "raw_chicken", "raw_cod", "raw_mutton", "raw_porkchop", "raw_salmon", "red_dye",
    "rotten_flesh", "saddle", "shade_flame", "shade_pearl", "slimeball", "snowball", "spark_gel", "spider_eye",
    "white_dye", "yellow_dye",
};

int opaquePixels(const QImage &image)
{
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            count += qAlpha(image.pixel(x, y)) > 0 ? 1 : 0;
        }
    }
    return count;
}

} // namespace

class TestItemIconPatterns : public QObject
{
    Q_OBJECT

private slots:
    void patternsDrawAnOutlinedShape_data()
    {
        QTest::addColumn<QString>("name");
        for (const char *name : {"steak", "chop", "drumstick", "fish", "tuber", "egg", "orb", "eye", "powder", "shard", "strip"}) {
            QTest::newRow(name) << QString::fromLatin1(name);
        }
    }

    void patternsDrawAnOutlinedShape()
    {
        QFETCH(QString, name);
        const std::optional<QcTextureSpec::Pattern> pattern = qcTexturePatternFromName(name);
        QVERIFY(pattern.has_value());

        const QColor primary(200, 120, 90);
        const QImage image = QcTextureSynthesizer::synthesize(QcTextureSpec{*pattern, primary, primary, 0.0, 7});
        const int opaque = opaquePixels(image);
        QVERIFY2(opaque >= 40 && opaque <= 180, qPrintable(u"%1 opaque pixels"_s.arg(opaque)));
        for (const QPoint corner : {QPoint(0, 0), QPoint(15, 0), QPoint(0, 15), QPoint(15, 15)}) {
            QCOMPARE(qAlpha(image.pixel(corner)), 0);
        }

        // The first pixel of each row with any is on the outline: darker than the colour inside.
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (qAlpha(image.pixel(x, y)) > 0) {
                    QVERIFY2(qGray(image.pixel(x, y)) < qGray(primary.rgb()), qPrintable(u"first pixel of row %1"_s.arg(y)));
                    break;
                }
            }
        }
    }

    void noFormerLumpUsesTheLump()
    {
        const auto content = QcTestUtil::baseContent();
        QVERIFY(content.has_value());
        for (const char *name : formerLumps) {
            const QcTextureDefinition *texture = content->registry->assets().texture(u"qtcraft:"_s + QLatin1StringView(name));
            QVERIFY2(texture, name);
            QVERIFY2(texture->procedural.value(u"pattern"_s).toString() != u"lump"_s, name);
        }
    }

    void theBaseContentUsesNoLump()
    {
        const auto content = QcTestUtil::baseContent();
        QVERIFY(content.has_value());
        for (const QcTextureDefinition &texture : content->registry->assets().textures()) {
            QVERIFY2(texture.procedural.value(u"pattern"_s).toString() != u"lump"_s, qPrintable(texture.name));
        }
    }
};

QTEST_GUILESS_MAIN(TestItemIconPatterns)
#include "test_item_icon_patterns.moc"
