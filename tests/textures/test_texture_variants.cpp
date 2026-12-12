// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Every block and item texture of the base content has an HD look and every block texture a
// material for the realistic mode (decisions E-1575 to E-1578), so a release cannot ship a new
// block that the HD packs only enlarge or that the realistic mode draws with the default
// material. An HD look is a pattern that is not a plain pixel surface (speckle, noise, bricks …),
// also through the definition's "hd" object; a material is a rule of QcMaterialRules for the
// pattern or a "material" object. Textures older than 1.1.0 without them are listed in
// tests/data/texture-variants.json ("legacy", a ratchet: an entry that is no longer a gap must
// go), new exceptions there with a reason.
//
// QC_TEXTURE_SHEETS=<directory> writes contact sheets (classic, HD 128x, realistic preview) of the
// textures with an "hd" or "material" object for sign-off (decision E-1578).

#include "clientcore/materials/QcMaterialRules.h"
#include "clientcore/materials/QcMaterialSynthesizer.h"
#include "clientcore/textures/QcPixelFont.h"
#include "clientcore/textures/QcProceduralTexture.h"
#include "clientcore/textures/QcTextureSynthesizer.h"
#include "common/content/blocks/QcTextureDefinition.h"
#include "common/content/registry/QcContentParser.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QSet>
#include <QTest>
#include <QVector3D>

#include <algorithm>
#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// Patterns that paint a plain surface of pixels: enlarged, they show nothing but bigger pixels.
constexpr std::array genericPatterns{"speckle", "noise", "lump", "patches", "ore", "bricks", "chiseled_bricks", "cracked_bricks", "mossy_bricks"};

// Pixels of a texture on a contact sheet, and the gaps around it.
constexpr int tilePixels = 128;
constexpr int gap = 8;
constexpr int labelHeight = 22;
constexpr int triplesPerRow = 2;
constexpr int rowsPerSheet = 6;

// The textures blocks draw on their faces and parts, and those of item icons.
struct Uses
{
    QSet<QString> blocks;
    QSet<QString> icons;
};

Uses usesOf(const QcContentRegistry &registry)
{
    Uses uses;
    for (const QcBlockDefinition &block : registry.blocks()) {
        for (const QString &texture : block.faceTextures) {
            uses.blocks.insert(texture);
        }
        for (const auto &[slot, texture] : block.textureSlots) {
            uses.blocks.insert(texture);
        }
        uses.icons.insert(block.itemTexture);
    }
    for (const QcItemDefinition &item : registry.items()) {
        uses.icons.insert(item.texture);
    }
    uses.blocks.remove(QString());
    uses.icons.remove(QString());
    return uses;
}

QJsonObject withoutHd(QJsonObject definition)
{
    definition.remove(u"hd"_s);
    return definition;
}

bool hasHdLook(const QJsonObject &definition)
{
    const QString pattern = QcProceduralTexture::atResolution(definition, 2 * QcTextureSynthesizer::tileSize).value(u"pattern"_s).toString();
    return std::ranges::none_of(genericPatterns, [&pattern](const char *generic) { return pattern == QLatin1StringView(generic); });
}

bool hasMaterial(const QJsonObject &definition)
{
    return definition.contains(u"material"_s) || QcMaterialRules::knowsPattern(QcMaterialRules::surfacePattern(definition));
}

// The procedural textures among `names` that `holds` says lack their variant, sorted.
template<typename Holds>
QStringList gapsAmong(const QcContentRegistry &registry, const QSet<QString> &names, Holds holds)
{
    QStringList gaps;
    for (const QcTextureDefinition &texture : registry.assets().textures()) {
        if (names.contains(texture.name) && texture.png.isEmpty() && !holds(texture.procedural)) {
            gaps.append(texture.name);
        }
    }
    std::ranges::sort(gaps);
    return gaps;
}

QJsonObject variantList(const QString &kind)
{
    QFile file(QStringLiteral(QTCRAFT_TEXTURE_VARIANTS));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QJsonDocument::fromJson(file.readAll()).object().value(kind).toObject();
}

// What is wrong with `gaps` against the list of `kind`: gaps neither old nor excepted, entries
// that are no longer gaps, exceptions without a reason. Empty when all is well.
QStringList findingsOf(const QStringList &gaps, const QString &kind)
{
    const QJsonObject list = variantList(kind);
    QSet<QString> allowed;
    const QJsonArray legacy = list.value(u"legacy"_s).toArray();
    for (const QJsonValueConstRef name : legacy) {
        allowed.insert(name.toString());
    }
    const QJsonObject exceptions = list.value(u"exceptions"_s).toObject();
    QStringList findings;
    for (auto it = exceptions.constBegin(); it != exceptions.constEnd(); ++it) {
        allowed.insert(it.key());
        if (it.value().toString().size() < 20) {
            findings.append(u"exception without a reason: "_s + it.key());
        }
    }
    for (const QString &name : gaps) {
        if (!allowed.contains(name)) {
            findings.append(u"no %1 variant: %2"_s.arg(kind, name));
        }
    }
    const QSet<QString> gapSet(gaps.cbegin(), gaps.cend());
    for (const QString &name : std::as_const(allowed)) {
        if (!gapSet.contains(name)) {
            findings.append(u"listed but has its %1 variant (remove it from the list): %2"_s.arg(kind, name));
        }
    }
    std::ranges::sort(findings);
    for (const QString &finding : std::as_const(findings)) {
        qWarning("%s", qPrintable(finding));
    }
    return findings;
}

// The picture of `definition` lit from the top left with its material maps: diffuse light with
// the normals and occlusion, a highlight by smoothness (coloured for a metal), and its own light.
QImage litPicture(const QImage &colour, const QcMaterialSynthesizer::Maps &maps)
{
    const QVector3D light = QVector3D(-0.45f, 0.45f, 0.77f).normalized();
    const QVector3D half = (light + QVector3D(0.0f, 0.0f, 1.0f)).normalized();
    QImage lit(colour.size(), QImage::Format_RGBA8888);
    for (int y = 0; y < colour.height(); ++y) {
        for (int x = 0; x < colour.width(); ++x) {
            const QColor albedo = colour.pixelColor(x, y);
            const QColor normal = maps.normal.pixelColor(x, y);
            const QColor specular = maps.specular.pixelColor(x, y);
            const float nx = normal.redF() * 2.0f - 1.0f;
            const float ny = normal.greenF() * 2.0f - 1.0f;
            const QVector3D n(nx, ny, std::sqrt(std::max(0.0f, 1.0f - nx * nx - ny * ny)));
            const float diffuse = std::max(0.0f, QVector3D::dotProduct(n, light));
            const float smoothness = specular.redF();
            const float rough = std::max((1.0f - smoothness) * (1.0f - smoothness), 0.03f);
            const bool metal = specular.green() >= 230;
            const float shine = std::pow(std::max(0.0f, QVector3D::dotProduct(n, half)), 2.0f / (rough * rough));
            const float highlight = shine * smoothness * (metal ? 1.0f : 0.35f);
            const float shade = (0.3f + 0.85f * diffuse) * normal.blueF() * (metal ? 0.65f : 1.0f) + 0.8f * specular.alphaF();
            const auto channel = [&](float value, float tint) { return std::clamp(value * shade + highlight * (metal ? value : tint), 0.0f, 1.0f); };
            lit.setPixelColor(x, y, QColor::fromRgbF(channel(albedo.redF(), 1.0f), channel(albedo.greenF(), 1.0f), channel(albedo.blueF(), 1.0f), albedo.alphaF()));
        }
    }
    return lit;
}

QColor colourOf(const QJsonObject &definition, const QString &key)
{
    return QColor::fromString(definition.value(key).toString(definition.value(u"primary"_s).toString()));
}

// Classic (16 x 16, enlarged without smoothing), HD at 128 x 128 and the realistic preview of the
// HD picture with the maps the material atlas paints (base definition, as QcMaterialAtlas does).
// With QC_TEXTURE_SHEET_BEFORE=<directory> the HD picture of an earlier run (<name>-hd.png there)
// comes second, for comparing an old look with the new one.
QList<QImage> looksOf(const QcTextureDefinition &texture)
{
    const QJsonObject &definition = texture.procedural;
    const QImage classic = QcProceduralTexture::render(definition, 16)->scaled(tilePixels, tilePixels);
    const QImage hd = QcProceduralTexture::render(definition, tilePixels)->convertToFormat(QImage::Format_RGBA8888);
    const QcMaterialParams params = QcMaterialRules::forTexture(texture.name, definition, false);
    const QcMaterialSynthesizer::Maps maps =
        QcMaterialSynthesizer::paint(hd, params, {colourOf(definition, u"primary"_s), colourOf(definition, u"secondary"_s)});
    QList<QImage> looks{classic, hd, litPicture(hd, maps)};
    const QString before = qEnvironmentVariable("QC_TEXTURE_SHEET_BEFORE");
    if (!before.isEmpty()) {
        looks.insert(1, QImage(u"%1/%2-hd.png"_s.arg(before, texture.name.section(u':', -1))));
    }
    return looks;
}

// `text` in the game's pixel font, white, `scale` pixels per font pixel, from `at` (top left).
void drawLabel(QImage &sheet, QPoint at, const QString &text, int scale)
{
    int x = at.x();
    const QList<uint> codes = text.toUcs4();
    for (const uint code : codes) {
        const char32_t character = static_cast<char32_t>(code);
        const QcPixelFont::Glyph glyph = QcPixelFont::glyph(character);
        const QImage page = QcPixelFont::page(glyph.page, 16);
        const QPoint cell((glyph.cell % QcPixelFont::cellsPerRow) * QcPixelFont::cellSize, (glyph.cell / QcPixelFont::cellsPerRow) * QcPixelFont::cellSize);
        for (int gy = 0; gy < QcPixelFont::glyphHeight; ++gy) {
            for (int gx = 0; gx < glyph.width; ++gx) {
                if (page.pixelColor(cell.x() + glyph.left + gx, cell.y() + gy).alpha() == 0) {
                    continue;
                }
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        sheet.setPixelColor(x + gx * scale + dx, at.y() + gy * scale + dy, Qt::white);
                    }
                }
            }
        }
        x += QcPixelFont::advance(character) * scale;
    }
}

// One sheet of `textures`: per texture its name over its looks (looksOf) side by side.
QImage sheetOf(const QList<QcTextureDefinition> &textures)
{
    const int columns = qEnvironmentVariableIsEmpty("QC_TEXTURE_SHEET_BEFORE") ? 3 : 4;
    const int tripleWidth = columns * tilePixels + (columns + 1) * gap;
    const int rowHeight = labelHeight + tilePixels + gap;
    const auto rows = static_cast<int>((textures.size() + triplesPerRow - 1) / triplesPerRow);
    QImage sheet(triplesPerRow * tripleWidth, rows * rowHeight + gap, QImage::Format_RGB32);
    sheet.fill(QColor(40, 42, 46));
    const auto originOf = [&](qsizetype index) {
        return QPoint(static_cast<int>(index % triplesPerRow) * tripleWidth, static_cast<int>(index / triplesPerRow) * rowHeight);
    };
    {
        QPainter painter(&sheet);
        for (qsizetype index = 0; index < textures.size(); ++index) {
            const QList<QImage> looks = looksOf(textures[index]);
            for (qsizetype look = 0; look < looks.size(); ++look) {
                const QPoint at = originOf(index) + QPoint(gap + static_cast<int>(look) * (tilePixels + gap), labelHeight);
                painter.fillRect(QRect(at, QSize(tilePixels, tilePixels)), QColor(90, 92, 96));
                painter.drawImage(at, looks[look]);
            }
        }
    }
    for (qsizetype index = 0; index < textures.size(); ++index) {
        drawLabel(sheet, originOf(index) + QPoint(gap, 4), textures[index].name.section(u':', -1), 2);
    }
    return sheet;
}

} // namespace

class TestTextureVariants : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        m_content = QcTestUtil::loadContent();
        QVERIFY(!variantList(u"hd"_s).isEmpty());
    }

    void everyTextureHasAnHdLook()
    {
        const Uses uses = usesOf(*m_content);
        const QStringList findings = findingsOf(gapsAmong(*m_content, uses.blocks + uses.icons, hasHdLook), u"hd"_s);
        QVERIFY2(findings.isEmpty(), qPrintable(u"%1 findings, listed above"_s.arg(findings.size())));
    }

    void everyBlockTextureHasAMaterial()
    {
        const QStringList findings = findingsOf(gapsAmong(*m_content, usesOf(*m_content).blocks, hasMaterial), u"realistic"_s);
        QVERIFY2(findings.isEmpty(), qPrintable(u"%1 findings, listed above"_s.arg(findings.size())));
    }

    void anHdLookLeavesTheClassicPictureAlone()
    {
        int checked = 0;
        for (const QcTextureDefinition &texture : m_content->assets().textures()) {
            const QJsonObject hd = texture.procedural.value(u"hd"_s).toObject();
            if (hd.isEmpty()) {
                continue;
            }
            const QJsonObject classic = withoutHd(texture.procedural);
            QVERIFY2(qcTexturePatternFromName(hd.value(u"pattern"_s).toString(u"-"_s)).has_value(), qPrintable(texture.name));
            QCOMPARE(*QcProceduralTexture::render(texture.procedural, 16), *QcProceduralTexture::render(classic, 16));
            QVERIFY2(*QcProceduralTexture::render(texture.procedural, 64) != *QcProceduralTexture::render(classic, 64), qPrintable(texture.name));
            ++checked;
        }
        QVERIFY(checked >= 50);
    }

    void theMaterialFollowsTheHdPattern()
    {
        const QJsonObject speckle{{u"pattern"_s, u"speckle"_s}, {u"primary"_s, u"#8a5cc6"_s}};
        QJsonObject crystal = speckle;
        crystal.insert(u"hd"_s, QJsonObject{{u"pattern"_s, u"crystal_facets"_s}});
        const QJsonObject facets{{u"pattern"_s, u"crystal_facets"_s}, {u"primary"_s, u"#8a5cc6"_s}};
        QCOMPARE(QcMaterialRules::forTexture(u"mod:a"_s, crystal, false), QcMaterialRules::forTexture(u"mod:a"_s, facets, false));
        QVERIFY(QcMaterialRules::forTexture(u"mod:a"_s, crystal, false) != QcMaterialRules::forTexture(u"mod:a"_s, speckle, false));

        // The ore stays the one the name says: the 16 x 16 pattern tells it.
        QJsonObject ore{{u"pattern"_s, u"ore"_s}, {u"primary"_s, u"#505056"_s}, {u"secondary"_s, u"#d8af93"_s}};
        ore.insert(u"hd"_s, QJsonObject{{u"pattern"_s, u"embedded_ore"_s}});
        QCOMPARE(QcMaterialRules::forTexture(u"mod:deep_iron_ore"_s, ore, false).inclusion->metal, QcMaterialParams::Metal::Iron);
        QVERIFY(!QcMaterialRules::knowsPattern(u"icon"_s));
        QVERIFY(QcMaterialRules::knowsPattern(u"wax"_s));
    }

    void theParserChecksTheHdObject()
    {
        QJsonObject json{{u"name"_s, u"x"_s}, {u"pattern"_s, u"speckle"_s}, {u"primary"_s, u"#808080"_s}};
        json.insert(u"hd"_s, QJsonObject{{u"pattern"_s, u"granular_stone"_s}, {u"seed"_s, 4}});
        const QcResult<QcTextureDefinition> good = QcContentParser::parseProceduralTexture(json, u"mod"_s);
        QVERIFY(good.has_value());
        QCOMPARE(good->procedural.value(u"hd"_s).toObject().value(u"pattern"_s).toString(), u"granular_stone"_s);
        for (const QJsonValue &bad : {QJsonValue(u"granular_stone"_s), QJsonValue(QJsonObject{{u"frames"_s, 4}}), QJsonValue(QJsonObject{{u"seed"_s, u"4"_s}})}) {
            json.insert(u"hd"_s, bad);
            QVERIFY(!QcContentParser::parseProceduralTexture(json, u"mod"_s).has_value());
        }
    }

    void writesContactSheets()
    {
        const QString directory = qEnvironmentVariable("QC_TEXTURE_SHEETS");
        if (directory.isEmpty()) {
            QSKIP("set QC_TEXTURE_SHEETS=<directory> for the contact sheets");
        }
        QVERIFY(QDir().mkpath(directory));
        QList<QcTextureDefinition> shown;
        for (const QcTextureDefinition &texture : m_content->assets().textures()) {
            const QStringList only = qEnvironmentVariable("QC_TEXTURE_SHEET_NAMES").split(u',', Qt::SkipEmptyParts);
            const bool chosen = only.isEmpty() ? texture.procedural.contains(u"hd"_s) : only.contains(texture.name.section(u':', -1));
            if (chosen) {
                shown.append(texture);
                QVERIFY(QcProceduralTexture::render(texture.procedural, tilePixels)->save(u"%1/%2-hd.png"_s.arg(directory, texture.name.section(u':', -1))));
            }
        }
        std::ranges::sort(shown, {}, &QcTextureDefinition::name);
        const qsizetype perSheet = static_cast<qsizetype>(triplesPerRow) * rowsPerSheet;
        for (qsizetype first = 0; first < shown.size(); first += perSheet) {
            const QString path = u"%1/sheet-%2.png"_s.arg(directory).arg(first / perSheet + 1);
            QVERIFY(sheetOf(shown.mid(first, perSheet)).save(path));
            qInfo("%s", qPrintable(path));
        }
    }

private:
    std::shared_ptr<QcContentRegistry> m_content;
};

QTEST_GUILESS_MAIN(TestTextureVariants)
#include "test_texture_variants.moc"
