// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/materials/QcMaterialAtlas.h"

#include "clientcore/materials/QcMaterialMips.h"
#include "clientcore/materials/QcMaterialRules.h"
#include "clientcore/materials/QcMaterialSynthesizer.h"
#include "clientcore/textures/QcAtlasLayout.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/registry/QcContentRegistry.h"

#include <QHash>
#include <QSet>

#include <atomic>
#include <optional>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The texture names a block with a light level uses: their bright texels glow.
QSet<QString> lightTextures(const QcContentRegistry &content)
{
    QSet<QString> names;
    for (const QcBlockDefinition &block : content.blocks()) {
        if (block.lightLevel <= 0) {
            continue;
        }
        for (const QString &texture : block.faceTextures) {
            names.insert(texture);
        }
        for (const auto &[slot, texture] : block.textureSlots) {
            names.insert(texture);
        }
    }
    return names;
}

QColor colourOf(const QJsonObject &definition, const char *key)
{
    return QColor::fromString(definition.value(QLatin1StringView(key)).toString());
}

// What the maps of one tile are painted from.
struct TileInput
{
    const QcContentRegistry &content;
    const QcTexturePackStack &packs;
    const QSet<QString> &glowing;
    int size = 16;
};

// A pack's image maps at the tile size (box-filtered, decision E-908); the flat map for a missing one.
QcMaterialSynthesizer::Maps fromPack(const QcTexturePack &pack, const QString &name, int size)
{
    QcMaterialSynthesizer::Maps maps = QcMaterialSynthesizer::flat(size);
    const QImage normal = pack.normalMaps.value(name);
    const QImage specular = pack.specularMaps.value(name);
    if (!normal.isNull()) {
        maps.normal = QcMaterialMips::normalAt(normal, size);
    }
    if (!specular.isNull()) {
        maps.specular = QcMaterialMips::specularAt(QcMaterialSynthesizer::packEmission(specular), size);
    }
    return maps;
}

// What the maps of a tile come from: a pack's own maps (`imagePack`), else the procedural
// definition `procedural` of the texture `name`; flat maps when neither is set.
struct Recipe
{
    QString name;
    const QcTexturePack *imagePack = nullptr;
    QJsonObject procedural;
};

// The recipe of a tile whose colour came from `source` (a pack id, "" for the content).
Recipe recipeOf(const QcTextureAtlas::TileSource &source, const TileInput &input)
{
    const QList<QcTextureDefinition> &definitions = input.content.assets().textures();
    if (source.definition < 0 || source.definition >= definitions.size()) {
        return {};
    }
    const QcTextureDefinition &definition = definitions[source.definition];
    if (!source.pack.isEmpty()) {
        const auto pack = std::ranges::find_if(input.packs, [&source](const QcTexturePackRef &candidate) { return candidate->id == source.pack; });
        if (pack != input.packs.end()) {
            if ((*pack)->images.contains(definition.name)) {
                return {definition.name, pack->get(), {}};
            }
            if ((*pack)->specs.contains(definition.name)) {
                return {definition.name, nullptr, (*pack)->specs.value(definition.name)};
            }
        }
    }
    if (!definition.png.isEmpty() || definition.procedural.isEmpty()) {
        return {};
    }
    return {definition.name, nullptr, definition.procedural};
}

QcMaterialParams paramsOf(const Recipe &recipe, const TileInput &input)
{
    return QcMaterialRules::forTexture(recipe.name, recipe.procedural, input.glowing.contains(recipe.name));
}

QcMaterialSynthesizer::Maps mapsOf(const Recipe &recipe, const QcMaterialParams &params, const QImage &colour, const TileInput &input)
{
    if (recipe.imagePack != nullptr) {
        return fromPack(*recipe.imagePack, recipe.name, input.size);
    }
    if (recipe.procedural.isEmpty()) {
        return QcMaterialSynthesizer::flat(input.size);
    }
    return QcMaterialSynthesizer::paint(colour, params, {colourOf(recipe.procedural, "primary"), colourOf(recipe.procedural, "secondary")});
}

// The tiles of the atlas at the maps' tile size, and the frames of its animations: every tile of
// an animated texture names the same source (QcTextureAtlas::TileSource).
class TileFrames
{
public:
    TileFrames(const QcTextureAtlas &colour, int size)
        : m_layout(colour.layout())
        , m_level(colour.levelForTile(size))
        , m_size(size)
    {
        const QList<QcTextureAtlas::TileSource> &sources = colour.tileSources();
        for (qsizetype index = 0; index < sources.size(); ++index) {
            if (sources[index].definition >= 0) {
                m_bySource[keyOf(sources[index])].append(index);
            }
        }
    }

    [[nodiscard]] QImage tile(qsizetype index) const
    {
        const QPoint origin = m_layout.tileOrigin(index, tileSize());
        return m_level.copy(origin.x(), origin.y(), tileSize(), tileSize());
    }

    // The brightness above which the brightest `share` of the texels of all frames of the
    // animation that `source` belongs to glow, worked out once per animation; unset for a still
    // texture.
    [[nodiscard]] std::optional<float> glowAbove(const QcTextureAtlas::TileSource &source, float share)
    {
        const QString key = keyOf(source);
        const QList<qsizetype> indices = m_bySource.value(key);
        if (indices.size() < 2) {
            return std::nullopt;
        }
        const auto known = m_glowAbove.constFind(key);
        if (known != m_glowAbove.constEnd()) {
            return *known;
        }
        QList<QImage> frames;
        for (const qsizetype index : indices) {
            frames.append(tile(index));
        }
        const float threshold = QcMaterialSynthesizer::glowThreshold(frames, share);
        m_glowAbove.insert(key, threshold);
        return threshold;
    }

    [[nodiscard]] int tileSize() const { return m_size; }

    [[nodiscard]] static QString keyOf(const QcTextureAtlas::TileSource &source) { return QString::number(source.definition) + u'/' + source.pack; }

private:
    const QcAtlasLayout &m_layout;
    const QImage &m_level;
    int m_size = 16;
    QHash<QString, QList<qsizetype>> m_bySource;
    // By source key; one share per texture (its rules), so the key alone names the threshold.
    QHash<QString, float> m_glowAbove; // NOLINT(qc-member-access): a cache of glowAbove() alone, looked up and filled there
};

// The material of the tile from `source`: the frames of an animation glow above the brightness of
// all their frames together (decision E-1425). Each frame's own threshold would sit among the
// bright texels in a frame with a few more of them than the share that glows, and that frame
// would go nearly dark (the nether portal's frames 9 and 11: a fifth of the light of the others).
QcMaterialParams tileParams(const Recipe &recipe, const QcTextureAtlas::TileSource &source, TileFrames &frames, const TileInput &input)
{
    QcMaterialParams params = paramsOf(recipe, input);
    if (params.emission > 0.0f && params.emissionTexels < 1.0f && recipe.imagePack == nullptr && !recipe.procedural.isEmpty()) {
        params.glowAbove = frames.glowAbove(source, params.emissionTexels);
    }
    return params;
}

} // namespace

QcMaterialAtlas QcMaterialAtlas::build(const QcTextureAtlas &colour, const QcContentRegistry &content, const QcTexturePackStack &packs)
{
    // Counts every set of maps built in this process (serial()); atomic: atlases are built in workers.
    static std::atomic<quint64> builds{0};
    QcMaterialAtlas atlas;
    atlas.m_serial = builds.fetch_add(1, std::memory_order_relaxed) + 1;
    atlas.m_tileSize = std::min(colour.tileSize(), maxTileSize);
    const QcAtlasLayout &layout = colour.layout();
    const QSet<QString> glowing = lightTextures(content);
    const TileInput input{content, packs, glowing, atlas.m_tileSize};

    const QSize extent = layout.extent(atlas.m_tileSize);
    QImage normal(extent, QImage::Format_RGBA8888);
    QImage specular(extent, QImage::Format_RGBA8888);
    const QcMaterialSynthesizer::Maps flat = QcMaterialSynthesizer::flat(1);
    normal.fill(flat.normal.pixelColor(0, 0));
    specular.fill(flat.specular.pixelColor(0, 0));

    const QList<QcTextureAtlas::TileSource> &sources = colour.tileSources();
    TileFrames frames(colour, atlas.m_tileSize);
    for (qsizetype index = 0; index < sources.size(); ++index) {
        const Recipe recipe = recipeOf(sources[index], input);
        const QcMaterialParams params = tileParams(recipe, sources[index], frames, input);
        const QcMaterialSynthesizer::Maps maps = mapsOf(recipe, params, frames.tile(index), input);
        layout.place(normal, index, maps.normal);
        layout.place(specular, index, maps.specular);
    }

    atlas.m_normal = {normal};
    atlas.m_specular = {specular};
    for (int next = 1; next < QcAtlasLayout::levelCount(atlas.m_tileSize); ++next) {
        QcMaterialSynthesizer::Maps level = QcMaterialMips::halve(atlas.m_normal.back(), atlas.m_specular.back());
        atlas.m_normal.append(std::move(level.normal));
        atlas.m_specular.append(std::move(level.specular));
    }
    return atlas;
}

namespace {

// The maps of `pack` in `maps` (with their file `suffix`) whose file names are textures in `names`.
QStringList clashesOf(const QcTexturePack &pack, const QHash<QString, QImage> &maps, QLatin1StringView suffix, const QSet<QString> &names)
{
    QStringList problems;
    for (auto it = maps.cbegin(); it != maps.cend(); ++it) {
        if (names.contains(it.key() + suffix)) {
            problems.append(u"Texture pack %1: %2%3.png is read as a material map of %2, not as the texture %2%3"_s.arg(pack.id, it.key(), suffix));
        }
    }
    return problems;
}

} // namespace

QStringList QcMaterialAtlas::clashes(const QSet<QString> &names, const QcTexturePackStack &packs)
{
    QStringList problems;
    for (const QcTexturePackRef &pack : packs) {
        problems.append(clashesOf(*pack, pack->normalMaps, "_n"_L1, names));
        problems.append(clashesOf(*pack, pack->specularMaps, "_s"_L1, names));
    }
    return problems;
}

qint64 QcMaterialAtlas::bytes() const
{
    qint64 total = 0;
    for (const QImage &level : m_normal) {
        total += level.sizeInBytes();
    }
    for (const QImage &level : m_specular) {
        total += level.sizeInBytes();
    }
    return total;
}

QImage QcMaterialAtlas::tile(const QList<QImage> &levels, const QRectF &uv) const
{
    if (levels.isEmpty()) {
        return {};
    }
    const QImage &level = levels.front();
    const int x = static_cast<int>(std::lround(uv.x() * level.width()));
    const int y = static_cast<int>(std::lround(uv.y() * level.height()));
    return level.copy(x, y, m_tileSize, m_tileSize);
}
