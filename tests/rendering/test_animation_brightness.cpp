// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/materials/QcMaterialAtlas.h"
#include "clientcore/texturepacks/QcTexturePackLibrary.h"
#include "clientcore/texturepacks/QcTextureStackBuild.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestUtil.h"

#include <QTest>

#include <algorithm>
#include <cmath>
#include <memory>

using namespace Qt::StringLiterals;

namespace {

// Steps per frame at which the blend of two frames is measured.
constexpr int stepsPerFrame = 8;

// What a face of an animated texture shows at one moment, averaged over its texels: the colour
// as the classic mode draws it (luminance times alpha, over a black background) and the light of
// its own the realistic mode adds (colour times emission times alpha, block.frag).
struct Brightness
{
    double colour = 0.0;
    double emitted = 0.0;
};

// The lowest, mean and highest value of one measure over a cycle.
struct Spread
{
    double low = 0.0;
    double mean = 0.0;
    double high = 0.0;
};

// The frames of one animated texture: colour and specular map tiles at the maps' tile size.
struct Frames
{
    QList<QImage> colour;
    QList<QImage> specular;
};

double luminance(QRgb texel)
{
    return ((0.2126 * qRed(texel)) + (0.7152 * qGreen(texel)) + (0.0722 * qBlue(texel))) / 255.0;
}

QImage tileAt(const QImage &level, const QRectF &uv, int size)
{
    const int x = static_cast<int>(std::lround(uv.x() * level.width()));
    const int y = static_cast<int>(std::lround(uv.y() * level.height()));
    return level.copy(x, y, size, size).convertToFormat(QImage::Format_RGBA8888);
}

Frames framesOf(const QcTextureAtlas &atlas, const QcMaterialAtlas &maps, const QString &name)
{
    Frames frames;
    const int size = maps.tileSize();
    const QImage &colour = atlas.levelForTile(size);
    for (int frame = 0; frame < atlas.animation(name).frames; ++frame) {
        const QRectF uv = atlas.frameUv(name, frame);
        frames.colour.append(tileAt(colour, uv, size));
        frames.specular.append(tileAt(maps.specularLevels().front(), uv, size));
    }
    return frames;
}

// The face `share` of the way from frame `first` to frame `second`, as block.frag blends the colour
// and the material maps of two frames.
Brightness blended(const Frames &frames, int first, int second, double share)
{
    const QImage &a = frames.colour[first];
    const QImage &b = frames.colour[second];
    Brightness sum;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const double alpha = (((1.0 - share) * qAlpha(a.pixel(x, y))) + (share * qAlpha(b.pixel(x, y)))) / 255.0;
            const double light = ((1.0 - share) * luminance(a.pixel(x, y))) + (share * luminance(b.pixel(x, y)));
            const double emission = (((1.0 - share) * qAlpha(frames.specular[first].pixel(x, y))) + (share * qAlpha(frames.specular[second].pixel(x, y)))) / 255.0;
            sum.colour += light * alpha;
            sum.emitted += light * emission * alpha;
        }
    }
    const double texels = static_cast<double>(a.width()) * a.height();
    return {sum.colour / texels, sum.emitted / texels};
}

// The brightness at every step of a cycle of the texture's frames.
QList<Brightness> cycleOf(const Frames &frames, bool interpolate)
{
    QList<Brightness> steps;
    const auto count = static_cast<int>(frames.colour.size());
    for (int frame = 0; frame < count; ++frame) {
        for (int step = 0; step < stepsPerFrame; ++step) {
            const double share = interpolate ? static_cast<double>(step) / stepsPerFrame : 0.0;
            steps.append(blended(frames, frame, (frame + 1) % count, share));
        }
    }
    return steps;
}

Spread spreadOf(const QList<Brightness> &steps, double Brightness::*measure)
{
    Spread spread{1e9, 0.0, -1e9};
    for (const Brightness &step : steps) {
        spread.low = std::min(spread.low, step.*measure);
        spread.high = std::max(spread.high, step.*measure);
        spread.mean += step.*measure;
    }
    spread.mean /= static_cast<double>(steps.size());
    return spread;
}

// The animated textures of the game whose look is checked: portals, liquids and fire.
const QStringList &animatedTextures()
{
    static const QStringList names{u"qtcraft:nether_portal"_s, u"qtcraft:end_portal"_s, u"qtcraft:water"_s, u"qtcraft:lava"_s,
                                   u"qtcraft:fire"_s, u"qtcraft:soul_fire"_s};
    return names;
}

} // namespace

// The brightness of animated textures over their cycle (decision E-1425): no step of a cycle,
// blended as the block shader blends it, falls well below the cycle's mean, neither in the colour
// (classic mode) nor in the light of its own from the material maps (realistic mode), with the
// game's textures and with the bundled HD packs.
class TestAnimationBrightness : public QObject
{
    Q_OBJECT

    static void checkCycle(const QcTextureAtlas &atlas, const QcMaterialAtlas &maps, const QString &label)
    {
        for (const QString &name : animatedTextures()) {
            const QcTextureAnimation animation = atlas.animation(name);
            QVERIFY2(animation.animated(), qPrintable(name));
            const QList<Brightness> steps = cycleOf(framesOf(atlas, maps, name), animation.interpolate);
            const Spread colour = spreadOf(steps, &Brightness::colour);
            const Spread emitted = spreadOf(steps, &Brightness::emitted);
            qInfo().noquote() << label << name << u"colour %1 / %2 / %3, emitted %4 / %5 / %6"_s.arg(colour.low, 0, 'f', 4)
                                                     .arg(colour.mean, 0, 'f', 4)
                                                     .arg(colour.high, 0, 'f', 4)
                                                     .arg(emitted.low, 0, 'f', 4)
                                                     .arg(emitted.mean, 0, 'f', 4)
                                                     .arg(emitted.high, 0, 'f', 4);
            QVERIFY2(colour.low >= 0.85 * colour.mean, qPrintable(label + u" colour of "_s + name));
            QVERIFY2(emitted.low >= 0.75 * emitted.mean, qPrintable(label + u" light of "_s + name));
        }
    }

private slots:
    void gameTexturesKeepTheirBrightness()
    {
        const auto content = QcTestUtil::baseContent();
        QcTextureAtlas::Options options;
        options.materials = true;
        const QcTextureAtlas atlas = QcTextureAtlas::build(*content->registry, {}, options);
        const QcMaterialAtlas maps = QcMaterialAtlas::build(atlas, *content->registry, {});
        checkCycle(atlas, maps, u"base"_s);
    }

    void hdPacksKeepTheirBrightness()
    {
        const auto content = QcTestUtil::baseContent();
        const QList<QcTexturePackLibrary::Entry> entries = QcTexturePackLibrary::scan(QcTexturePackLibrary::roots({}));
        for (const QString &id : {u"builtin:qtcraft_hd_32"_s, u"builtin:qtcraft_hd_128"_s}) {
            QcTextureStackBuild::Request request;
            request.ids = {id};
            request.entries = entries;
            request.content = content->registry;
            request.options.materials = true;
            const QcTextureStackBuild::Result built = QcTextureStackBuild::run(request);
            QVERIFY2(built.atlas && built.materials, qPrintable(id));
            checkCycle(*built.atlas, *built.materials, id);
        }
    }
};

QTEST_GUILESS_MAIN(TestAnimationBrightness)
#include "test_animation_brightness.moc"
