// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/sound/QcMusicArrangement.h"
#include "clientcore/sound/QcMusicComposer.h"
#include "clientcore/sound/QcMusicReverb.h"
#include "clientcore/sound/QcSoundBank.h"
#include "clientcore/sound/QcSoundSynthesizer.h"
#include "sound/QcMusicTestUtil.h"

#include <QRegularExpression>
#include <QSet>
#include <QTest>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

namespace {

constexpr int rate = QcSoundSynthesizer::defaultSampleRate;
// The step between two 16-bit sample values (QcSampleBuffer): the precision of a stored level.
constexpr float quantum = QcSampleBuffer::step;

QcSoundLayer layer(QcSoundWave wave, double duration, double frequency = 440.0)
{
    QcSoundLayer result;
    result.wave = wave;
    result.duration = duration;
    result.frequency = frequency;
    result.attack = 0.0;
    result.curve = 0.0;
    return result;
}

QcSoundDefinition sound(const QString &name, QList<QcSoundLayer> layers)
{
    QcSoundDefinition definition;
    definition.name = name;
    definition.layers = std::move(layers);
    return definition;
}

float peakOf(const std::vector<float> &samples, std::size_t from = 0, std::size_t to = static_cast<std::size_t>(-1))
{
    float peak = 0.0f;
    for (std::size_t i = from; i < std::min(to, samples.size()); ++i) {
        peak = std::max(peak, std::abs(samples[i]));
    }
    return peak;
}

double rms(const std::vector<float> &samples, std::size_t from, std::size_t to)
{
    double sum = 0.0;
    for (std::size_t i = from; i < to; ++i) {
        sum += static_cast<double>(samples[i]) * samples[i];
    }
    return std::sqrt(sum / static_cast<double>(to - from));
}

// Upward zero crossings between two sample indices: about one per period of a tone.
int upwardCrossings(const std::vector<float> &samples, std::size_t from, std::size_t to)
{
    int crossings = 0;
    for (std::size_t i = from + 1; i < to; ++i) {
        crossings += samples[i - 1] < 0.0f && samples[i] >= 0.0f ? 1 : 0;
    }
    return crossings;
}

// Mean size of the steps between neighbouring samples relative to the signal level: large for
// bright (high-frequency) signals, small for dull ones.
double roughness(const std::vector<float> &samples)
{
    double steps = 0.0;
    for (std::size_t i = 1; i < samples.size(); ++i) {
        steps += std::abs(samples[i] - samples[i - 1]);
    }
    return steps / static_cast<double>(samples.size() - 1) / rms(samples, 0, samples.size());
}

} // namespace

// Procedural sound synthesis, the sound bank and the music composer.
class TestSoundSynthesis : public QObject
{
    Q_OBJECT

private slots:
    void renderingIsDeterministicPerNameAndVariant()
    {
        QcSoundLayer tone = layer(QcSoundWave::Sine, 0.2, 660.0);
        tone.curve = 2.0;
        const QcSoundDefinition definition = sound(u"t:knock"_s, {layer(QcSoundWave::Noise, 0.2), tone});
        const QcSampleBuffer first = QcSoundSynthesizer::render(definition, 0);
        const QcSampleBuffer again = QcSoundSynthesizer::render(definition, 0);
        QVERIFY(first.samples == again.samples);
        QVERIFY(QcSoundSynthesizer::render(definition, 1).samples != first.samples);
        QVERIFY(QcSoundSynthesizer::render(sound(u"t:other"_s, definition.layers), 0).samples != first.samples);
        QCOMPARE(QcSoundSynthesizer::seedOf(u"t:knock"_s, 2), QcSoundSynthesizer::seedOf(u"t:knock"_s, 2));
        QVERIFY(QcSoundSynthesizer::seedOf(u"t:knock"_s, 2) != QcSoundSynthesizer::seedOf(u"t:knock"_s, 3));
    }

    // The stored 16-bit sound is the float rendering within half a step of 16 bits (decision
    // E-1190); out-of-range and non-finite levels are clamped and silenced.
    void storedSoundKeepsTheRendering()
    {
        const QList<QcSoundLayer> layers{layer(QcSoundWave::Noise, 0.2), layer(QcSoundWave::Sine, 0.3, 440.0)};
        const std::vector<float> levels = QcSoundSynthesizer::layerLevels(layers, 7, false, rate);
        const QcSampleBuffer stored = QcSoundSynthesizer::renderLayers(layers, 7, false, rate);
        QCOMPARE(stored.samples.size(), levels.size());
        float largest = 0.0f;
        for (std::size_t i = 0; i < levels.size(); ++i) {
            largest = std::max(largest, std::abs(stored.level(i) - levels[i]));
        }
        QVERIFY2(largest <= 0.5f * quantum + 1e-7f, qPrintable(QString::number(largest)));

        const std::vector<float> wild{2.0f, -3.0f, std::numeric_limits<float>::quiet_NaN(), -1.0f, 0.5f};
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"1 of 5 levels that were not finite"_s));
        const QcSampleBuffer clamped = QcSampleBuffer::quantised(wild, 1000, true);
        QCOMPARE(clamped.samples, (std::vector<qint16>{32767, -32767, 0, -32767, 16384}));
        QVERIFY(clamped.loop);
        QCOMPARE(clamped.sampleRate, 1000);
    }

    void lengthAndLevelAreBounded()
    {
        QcSoundLayer late = layer(QcSoundWave::Square, 0.1, 300.0);
        late.start = 0.2;
        late.gain = 1.0;
        QcSoundLayer noise = layer(QcSoundWave::Noise, 0.25);
        noise.gain = 1.0;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(sound(u"t:a"_s, {noise, late, layer(QcSoundWave::Saw, 0.3, 100.0)}), 0);

        // The latest layer ends at 0.3 s.
        QCOMPARE(buffer.samples.size(), std::size_t(std::lround(0.3 * rate)));
        QCOMPARE(buffer.sampleRate, rate);
        QVERIFY(!buffer.loop);

        // Three full-gain layers would exceed 1; the rendering is normalised to the peak level.
        QVERIFY(std::abs(peakOf(buffer.levels()) - QcSoundSynthesizer::peak) < quantum);
    }

    void silentLayersGiveSilence()
    {
        QcSoundLayer quiet = layer(QcSoundWave::Noise, 0.1);
        quiet.gain = 0.0;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(sound(u"t:quiet"_s, {quiet}), 0);
        QCOMPARE(buffer.samples.size(), std::size_t(std::lround(0.1 * rate)));
        QCOMPARE(peakOf(buffer.levels()), 0.0f);
        QVERIFY(QcSoundSynthesizer::renderLayers({}, 1, false).samples.empty());
    }

    void layersStartLateAndFadeOut()
    {
        QcSoundLayer delayed = layer(QcSoundWave::Sine, 0.3, 500.0);
        delayed.start = 0.2;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(sound(u"t:late"_s, {delayed}), 0);
        const auto start = static_cast<std::size_t>(0.2 * rate);
        QCOMPARE(peakOf(buffer.levels(), 0, start), 0.0f);
        QVERIFY(peakOf(buffer.levels(), start, start + 200) > 0.1f);
        // A held tone still ends at zero rather than with a click.
        QVERIFY(std::abs(buffer.levels().back()) < 0.01f);
        QVERIFY(peakOf(buffer.levels(), buffer.samples.size() - 50, buffer.samples.size()) < 0.2f);
    }

    void tonesHaveTheirFrequency()
    {
        const QcSampleBuffer tone = QcSoundSynthesizer::render(sound(u"t:a"_s, {layer(QcSoundWave::Sine, 0.5, 1000.0)}), 0);
        // 1000 Hz for 0.5 s: 500 periods.
        const int crossings = upwardCrossings(tone.levels(), 0, tone.samples.size());
        QVERIFY2(std::abs(crossings - 500) <= 2, qPrintable(QString::number(crossings)));
        const QcSampleBuffer triangle = QcSoundSynthesizer::render(sound(u"t:a"_s, {layer(QcSoundWave::Triangle, 0.5, 220.0)}), 0);
        QVERIFY(std::abs(upwardCrossings(triangle.levels(), 0, triangle.samples.size()) - 110) <= 2);

        // A sweep from 200 to 800 Hz over one second is low at the start and high at the end.
        QcSoundLayer sweep = layer(QcSoundWave::Sine, 1.0, 200.0);
        sweep.endFrequency = 800.0;
        const QcSampleBuffer swept = QcSoundSynthesizer::render(sound(u"t:a"_s, {sweep}), 0);
        const auto tenth = static_cast<std::size_t>(rate / 10);
        const int early = upwardCrossings(swept.levels(), 0, tenth);
        const int late = upwardCrossings(swept.levels(), swept.samples.size() - tenth, swept.samples.size());

        // About 21 and 75 periods (200 * 4^0.05 Hz and 800 * 4^-0.05 Hz for a tenth of a second).
        QVERIFY2(early >= 19 && early <= 23, qPrintable(QString::number(early)));
        QVERIFY2(late >= 72 && late <= 78, qPrintable(QString::number(late)));
    }

    void envelopeDecays()
    {
        QcSoundLayer hit = layer(QcSoundWave::Noise, 0.5);
        hit.attack = 0.01;
        hit.curve = 2.0;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(sound(u"t:hit"_s, {hit}), 0);
        const std::size_t n = buffer.samples.size();
        // (1 - t)^2: the level after 10 % of the decay is far above the level after 90 %.
        QVERIFY(rms(buffer.levels(), n / 10, n / 5) > 10.0 * rms(buffer.levels(), n * 8 / 10, n * 9 / 10));
        // The attack ramps up from silence.
        QVERIFY(std::abs(buffer.levels()[0]) < 1e-6f);
    }

    void filtersShapeTheSpectrum()
    {
        const QcSampleBuffer white = QcSoundSynthesizer::render(sound(u"t:n"_s, {layer(QcSoundWave::Noise, 0.5)}), 0);
        QcSoundLayer dull = layer(QcSoundWave::Noise, 0.5);
        dull.lowpass = 300.0;
        const QcSampleBuffer low = QcSoundSynthesizer::render(sound(u"t:n"_s, {dull}), 0);
        QcSoundLayer thin = layer(QcSoundWave::Sine, 0.5, 100.0);
        thin.highpass = 2000.0;
        QVERIFY(roughness(low.levels()) < 0.25 * roughness(white.levels()));

        // A high-pass far above a tone's frequency leaves about 100/2000 of it. Normalisation hides
        // the level of a lone tone, so a faint noise layer serves as the reference: next to the
        // weakened tone it dominates the steps, next to the full tone it does not.
        QList<QcSoundLayer> filteredMix = {layer(QcSoundWave::Noise, 0.5), thin};
        filteredMix[0].gain = 0.01;
        QList<QcSoundLayer> plainMix = filteredMix;
        plainMix[1].highpass = 0.0;
        const QcSampleBuffer filtered = QcSoundSynthesizer::renderLayers(filteredMix, 5, false);
        const QcSampleBuffer plain = QcSoundSynthesizer::renderLayers(plainMix, 5, false);
        QVERIFY(roughness(filtered.levels()) > 4.0 * roughness(plain.levels()));
    }

    // The resonant band-pass (decision E-879): noise through it rings at the centre, about one
    // period per 1/centre seconds, narrower with more resonance; it is stable up to the top of the range.
    void bandPassRingsAtItsCentre()
    {
        QcSoundLayer ring = layer(QcSoundWave::Noise, 0.5);
        ring.bandpass = 1000.0;
        ring.resonance = 12.0;
        // The band's slow flanks let some high noise through, which adds crossings; a low-pass far
        // above the centre takes it away, so the count shows the centre.
        ring.lowpass = 1500.0;
        const QcSampleBuffer narrow = QcSoundSynthesizer::render(sound(u"t:ring"_s, {ring}), 0);
        const int crossings = upwardCrossings(narrow.levels(), 0, narrow.samples.size());
        QVERIFY2(std::abs(crossings - 500) < 60, qPrintable(QString::number(crossings)));
        ring.lowpass = 0.0;

        // The same band without the low-pass, once resonant and once wide open: only the resonance
        // differs, and the wide band lets the noise around the centre through, so it is rougher.
        const QcSampleBuffer resonant = QcSoundSynthesizer::render(sound(u"t:ring"_s, {ring}), 0);
        QcSoundLayer wide = ring;
        wide.resonance = QcSoundDefinition::minResonance;
        const QcSampleBuffer open = QcSoundSynthesizer::render(sound(u"t:ring"_s, {wide}), 0);
        QVERIFY2(roughness(open.levels()) > 1.5 * roughness(resonant.levels()),
                 qPrintable(u"%1 vs %2"_s.arg(roughness(open.levels())).arg(roughness(resonant.levels()))));

        QcSoundLayer top = ring;
        top.bandpass = QcSoundDefinition::maxFrequency;
        top.resonance = QcSoundDefinition::maxResonance;
        // Finite and loud in float, before storing; stored within the peak.
        const std::vector<float> topLevels = QcSoundSynthesizer::layerLevels({top}, QcSoundSynthesizer::seedOf(u"t:top"_s, 0), false, rate);
        QVERIFY(std::ranges::all_of(topLevels, [](float sample) { return std::isfinite(sample) && std::abs(sample) <= QcSoundSynthesizer::peak + 1e-6f; }));
        QVERIFY(peakOf(topLevels) > 0.5f);
        const QcSampleBuffer high = QcSoundSynthesizer::render(sound(u"t:top"_s, {top}), 0);
        QVERIFY(std::ranges::all_of(high.levels(), [](float sample) { return std::abs(sample) <= QcSoundSynthesizer::peak + quantum; }));
    }

    // Drive (decision E-879) lifts the quieter parts towards the peak without raising the peak.
    void driveRaisesTheLevelNotThePeak()
    {
        QcSoundLayer decaying = layer(QcSoundWave::Noise, 0.5);
        decaying.curve = 3.0;
        QcSoundDefinition plain = sound(u"t:blast"_s, {decaying});
        QcSoundDefinition driven = plain;
        driven.drive = 3.0;
        const QcSampleBuffer quiet = QcSoundSynthesizer::render(plain, 0);
        const QcSampleBuffer loud = QcSoundSynthesizer::render(driven, 0);
        QCOMPARE(loud.samples.size(), quiet.samples.size());
        QVERIFY(std::abs(peakOf(loud.levels()) - QcSoundSynthesizer::peak) < 1e-3f);
        QVERIFY(rms(loud.levels(), 0, loud.samples.size()) > 1.5 * rms(quiet.levels(), 0, quiet.samples.size()));
    }

    void loopsAreSeamless()
    {
        QcSoundLayer wind = layer(QcSoundWave::Noise, 1.0);
        wind.lowpass = 800.0;
        QcSoundDefinition loop = sound(u"t:wind"_s, {wind});
        loop.loop = true;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(loop, 0);
        QVERIFY(buffer.loop);

        // One second, minus the blended quarter.
        QCOMPARE(buffer.samples.size(), std::size_t(rate - rate / 4));
        const std::vector<float> levels = buffer.levels();
        float largestStep = 0.0f;
        for (std::size_t i = 1; i < levels.size(); ++i) {
            largestStep = std::max(largestStep, std::abs(levels[i] - levels[i - 1]));
        }
        const float seam = std::abs(levels.front() - levels.back());
        QVERIFY2(seam <= largestStep, qPrintable(u"%1 > %2"_s.arg(seam).arg(largestStep)));

        // Long loops blend at most 0.3 s.
        QcSoundDefinition longLoop = loop;
        longLoop.layers[0].duration = 4.0;
        QCOMPARE(QcSoundSynthesizer::render(longLoop, 0).samples.size(), std::size_t(4L * rate - std::lround(0.3 * rate)));
    }

    void crackleIsSparse()
    {
        QcSoundLayer crackle = layer(QcSoundWave::Crackle, 1.0);
        crackle.density = 50.0;
        const QcSampleBuffer buffer = QcSoundSynthesizer::render(sound(u"t:fire"_s, {crackle}), 0);
        // About 50 impulses of a few milliseconds each: most of the second is (nearly) silent.
        const auto loud = std::ranges::count_if(buffer.levels(), [](float sample) { return std::abs(sample) > 0.05f; });
        QVERIFY2(loud > 100 && loud < rate / 3, qPrintable(QString::number(loud)));
    }

    void bankRendersEveryVariantWithinItsBudget()
    {
        QcContentRegistry content;
        QcSoundDefinition small = sound(u"t:small"_s, {layer(QcSoundWave::Noise, 0.1)});
        small.variants = 3;
        content.assets().registerSound(small);

        // Each long sound needs 10 s x 8 variants = 3,528,000 samples: nine fit into the budget.
        for (int i = 0; i < 11; ++i) {
            QcSoundDefinition big = sound(u"t:big%1"_s.arg(i), {layer(QcSoundWave::Noise, QcSoundDefinition::maxLayerSeconds)});
            big.variants = QcSoundDefinition::maxVariants;
            content.assets().registerSound(big);
        }

        const QcSoundBank bank = QcSoundBank::build(content, rate);
        const QcSoundBank::Entry *entry = bank.find(u"t:small"_s);
        QVERIFY(entry);
        QCOMPARE(entry->variants.size(), 3);
        QVERIFY(entry->variants[0]->samples != entry->variants[1]->samples);
        QVERIFY(entry->definition == small);
        QVERIFY(!bank.find(u"t:missing"_s));
        QCOMPARE(bank.skipped(), (QStringList{u"t:big9"_s, u"t:big10"_s}));
        QCOMPARE(bank.size(), 10);
        QCOMPARE(bank.totalSamples(), qsizetype(3 * 4410 + 9 * 8 * 441000));
        QVERIFY(bank.totalSamples() <= QcSoundBank::maxSamples);
    }

    void musicIsComposedDeterministicallyOnItsScale()
    {
        const QcMusicArrangement &day = *QcMusicArrangement::find(u"day"_s);
        const QcMusicStyle style = day.styleFor({});
        const QcMusicComposer::Piece piece = QcMusicComposer::compose(42, style, day);
        const QcMusicComposer::Piece again = QcMusicComposer::compose(42, style, day);
        QVERIFY(piece.notes == again.notes);
        QCOMPARE(piece.root, again.root);
        QCOMPARE(piece.seconds, again.seconds);
        QVERIFY(QcMusicComposer::compose(43, style, day).notes != piece.notes);

        QVERIFY(piece.beatsPerMinute >= style.slowestTempo && piece.beatsPerMinute <= style.fastestTempo);
        // Whole cycles of four chords, as many as fit the drawn length, and the reverb's tail.
        const double music = piece.seconds - QcMusicComposer::tailSeconds(piece);
        const double cycle = 4.0 * day.barsPerChord * QcMusicComposer::beatsPerBar * 60.0 / piece.beatsPerMinute;
        QVERIFY2(music > day.shortestSeconds - cycle && music <= day.longestSeconds + 1e-9, qPrintable(QString::number(music)));
        QCOMPARE(QcMusicComposer::tailSeconds(piece), day.reverbSeconds);

        const std::array<int, 7> steps = QcMusicComposer::scale(piece.minor);
        QList<QcMusicComposer::Note> lead;
        int bass = 0;
        for (const QcMusicComposer::Note &note : piece.notes) {
            const int step = ((note.pitch - piece.root) % 12 + 12) % 12;
            QVERIFY2(std::ranges::find(steps, step) != steps.end(), qPrintable(QString::number(note.pitch)));
            QVERIFY(note.start >= 0.0 && note.duration > 0.0 && note.start + note.duration <= music + 1e-9);
            QVERIFY(note.velocity > 0.0f && note.velocity <= 1.0f);
            if (note.voice == QcMusicComposer::Voice::Lead) {
                lead.append(note);
            }
            bass += note.voice == QcMusicComposer::Voice::Bass ? 1 : 0;
        }
        // One bass note per chord after the swelling start.
        QVERIFY(bass >= static_cast<int>(music / cycle) * 4 - 4);

        std::ranges::sort(lead, {}, &QcMusicComposer::Note::start);
        for (qsizetype i = 1; i < lead.size(); ++i) {
            QVERIFY(lead[i].start >= lead[i - 1].start + lead[i - 1].duration - 1e-9);
        }

        // The melody ends on the root, ringing until the end of the music.
        QCOMPARE((lead.constLast().pitch - piece.root) % 12, 0);
        QCOMPARE(lead.constLast().start + lead.constLast().duration, music);

        // Seeds choose the key where the style leaves it open, so both scales appear.
        QSet<bool> modes;
        for (quint64 seed = 1; seed <= 20; ++seed) {
            modes.insert(QcMusicComposer::compose(seed).minor);
        }
        QCOMPARE(modes.size(), 2);
    }

    void musicRendersWithoutClipping()
    {
        const QcMusicArrangement &cave = *QcMusicArrangement::find(u"cave"_s);
        const QcMusicComposer::Piece piece = QcMusicComposer::compose(7, cave.styleFor({}), cave);
        const int musicRate = 22050;
        const QcSampleBuffer buffer = QcMusicComposer::render(piece, musicRate);
        QCOMPARE(buffer.sampleRate, musicRate);

        // The buffer holds the music and the reverb's tail, no more.
        QCOMPARE(static_cast<double>(buffer.samples.size()), std::round(piece.seconds * musicRate));
        const std::vector<float> levels = buffer.levels();
        QVERIFY(std::abs(peakOf(levels) - QcSoundSynthesizer::peak) < quantum);

        // Music, not silence: every second has sound, the slow swell at the start included, up to
        // the reverb's tail.
        for (int second = 0; second + 1 < static_cast<int>(piece.seconds - QcMusicComposer::tailSeconds(piece)); ++second) {
            const auto from = static_cast<std::size_t>(second) * static_cast<std::size_t>(musicRate);
            QVERIFY2(rms(levels, from, from + static_cast<std::size_t>(musicRate)) > 0.002,
                     qPrintable(QString::number(second)));
        }
    }

    // The reverb keeps the dry sound and adds a tail that dies away in about its reverb time.
    void reverbDecaysInItsTime()
    {
        const int musicRate = 22050;
        std::vector<float> samples(static_cast<std::size_t>(4 * musicRate), 0.0f);
        samples[0] = 1.0f;
        samples = QcMusicReverb(1.0, 0.5, musicRate).processed(std::move(samples));
        QCOMPARE(samples[0], 1.0f);
        const auto oneSecond = static_cast<std::size_t>(musicRate);
        const double early = rms(samples, oneSecond / 20, oneSecond / 10);
        const double late = rms(samples, oneSecond, oneSecond + oneSecond / 20);
        QVERIFY(early > 0.0);
        // One second later: about 60 dB down (45 to 75 for the damping in the combs' loops).
        const double drop = 20.0 * std::log10(early / late);
        QVERIFY2(drop > 45.0 && drop < 75.0, qPrintable(QString::number(drop)));
    }

    // The piece's reverb is applied: after the music its tail still sounds, far louder than the
    // release of the same piece without reverb.
    void composedMusicRingsInItsReverb()
    {
        const QcMusicArrangement arrangement = QcMusicTestUtil::shortArrangement();
        const QcMusicComposer::Piece wet = QcMusicComposer::compose(5, arrangement.styleFor({}), arrangement);
        QcMusicComposer::Piece dry = wet;
        dry.reverbMix = 0.0;
        const int musicRate = 22050;
        const QcSampleBuffer wetBuffer = QcMusicComposer::render(wet, musicRate);
        const QcSampleBuffer dryBuffer = QcMusicComposer::render(dry, musicRate);
        QCOMPARE(wetBuffer.samples.size(), dryBuffer.samples.size());

        // The middle of the tail, after every note and its release have ended, against the music's
        // last seconds: the reverb rings on there, about 30 dB down by the middle of its time.
        const auto end = wetBuffer.samples.size();
        const auto tail = static_cast<std::size_t>(QcMusicComposer::tailSeconds(wet) * musicRate);
        const auto from = end - tail / 2;
        const auto to = from + tail / 4;
        const double wetTail = rms(wetBuffer.levels(), from, to);
        const double dryTail = rms(dryBuffer.levels(), from, to);
        const double music = rms(wetBuffer.levels(), end - tail - static_cast<std::size_t>(2 * musicRate), end - tail);
        QVERIFY2(wetTail > music * 1e-3, qPrintable(u"%1 %2"_s.arg(wetTail).arg(music)));
        QVERIFY2(wetTail > 3.0 * dryTail, qPrintable(u"%1 %2"_s.arg(wetTail).arg(dryTail)));
    }

    // Each place's layout reaches the piece: one bass note per chord, so the bass notes per
    // minute follow the place's bars per chord and the drawn tempo.
    void composedPiecesFollowTheirPlace()
    {
        for (const QcMusicArrangement &arrangement : QcMusicArrangement::all()) {
            const QcMusicComposer::Piece piece = QcMusicComposer::compose(11, arrangement.styleFor({}), arrangement);
            const double music = piece.seconds - QcMusicComposer::tailSeconds(piece);
            const auto basses = std::ranges::count_if(piece.notes, [](const auto &note) { return note.voice == QcMusicComposer::Voice::Bass; });
            const double expected = piece.beatsPerMinute / (QcMusicComposer::beatsPerBar * arrangement.barsPerChord);
            // The bass waits for the swelling start, so a few chords there have none.
            const double measured = static_cast<double>(basses) / (music - arrangement.fadeInSeconds) * 60.0;
            QVERIFY2(std::abs(measured - expected) < 0.25 * expected, qPrintable(u"%1: %2 %3"_s.arg(arrangement.place).arg(measured).arg(expected)));
            QCOMPARE(piece.reverbSeconds, arrangement.reverbSeconds);
            QCOMPARE(piece.padLowpass, arrangement.padLowpass);
        }
    }

    // A set stop flag ends rendering early with an empty buffer.
    void renderingStopsWhenAsked()
    {
        const QcMusicArrangement arrangement = QcMusicTestUtil::shortArrangement();
        const QcMusicComposer::Piece piece = QcMusicComposer::compose(3, arrangement.styleFor({}), arrangement);
        const std::atomic<bool> stop{true};
        QVERIFY(QcMusicComposer::render(piece, 22050, &stop).samples.empty());
        const std::atomic<bool> go{false};
        QVERIFY(!QcMusicComposer::render(piece, 22050, &go).samples.empty());
    }
};

QTEST_GUILESS_MAIN(TestSoundSynthesis)
#include "test_sound_synthesis.moc"
