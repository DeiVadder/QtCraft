// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/weather/QcAtmosphereParticles.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcPhysics.h"
#include "common/world/QcBlockAccess.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

namespace {

// Looks by kind (QcParticleKind order). Colours of the role model where it has them: crimson
// spores 0.9/0.4/0.5, white ash 0.73/0.69/0.76, dripping lava 1/0.29/0.08 and the obsidian's tear
// 0.51/0.03/0.89; the warped spores are lighter than the role model's dark blue so that they show
// in the purple fog, the soul is our own. Drops are drawn 1.75 times a flake's size (our own) so
// that they show as drops, not specks. The dragon's breath takes the middle of the role model's
// colours (red 0.72–0.87, no green, blue 0.82–0.98), drifts and slows by 0.96 a tick as there;
// a rocket's sparks slow by 0.91 a tick like the role model's. The End's (decision E-1392): the
// end rod's white spark lives 60 to 72 ticks as in the role model and floats; the portal's smoke
// is the role model's dark grey and rises; a rocket's sparks are our own warm yellow, short-lived
// and falling. A speck of a potion's cloud (decision E-1406) takes the potion's colour
// (Particle::colour; white without one), does not glow, starts at rest and rises by the role
// model's 0.004 blocks per tick squared, slowing by 0.96 a tick, 0.75 times a particle's size.
// A spawner's flame (decision E-1452) lives 12 to 44 ticks like the role model's
// (there skewed towards short lives, here even), glows orange, is drawn as large as a drop so
// that it shows against the cage, and stays where it starts. A petal of cherry leaves (decision
// E-1492) lives 300 ticks and ends on the ground like the role model's, which falls with 7.5e-4
// blocks per tick squared from rest: through the 3 to 5 blocks below a crown about 0.8 metres per
// second on average, here sinking evenly at that speed; its pink is our own, a petal's size. A spore blossom's speck (decision E-1499) takes the role model's
// green 0.32/0.5/0.22 and sinks slowly like a spore.
constexpr auto looks = std::to_array<QcParticleLook>({
    {0.22f, 0.21f, 0.21f, 0.0f, 10, 50, 0.45, 0.15, 0},
    {0.73f, 0.69f, 0.76f, 0.55f, 20, 100, 0.25, 0.6, 0},
    {0.9f, 0.4f, 0.5f, 0.6f, 20, 100, 0.12, 0.25, 0},
    {0.25f, 0.7f, 0.75f, 0.6f, 20, 100, 0.06, 0.25, 0},
    {0.55f, 0.85f, 0.95f, 1.0f, 20, 40, -0.6, 0.15, 0},
    {1.0f, 0.2857f, 0.0833f, 1.0f, 200, 200, 0.0, 0.0, 40, 3},
    {0.5117f, 0.0313f, 0.8906f, 1.0f, 200, 200, 0.0, 0.0, 100, 3},
    {0.8f, 0.0f, 0.9f, 0.8f, 20, 100, -0.2, 0.0, 0, 2, 0.96},
    {0.95f, 0.92f, 1.0f, 1.0f, 60, 72, 0.02, 0.08, 0, 1},
    {0.08f, 0.08f, 0.1f, 0.0f, 8, 40, -0.4, 0.1, 0},
    {1.0f, 0.85f, 0.45f, 1.0f, 8, 16, 0.6, 0.0, 0, 1, 0.91},
    {1.0f, 1.0f, 1.0f, 0.0f, 8, 40, 0.0, 0.0, 0, 3, 0.96, 1.6},
    {1.0f, 0.55f, 0.15f, 1.0f, 12, 44, 0.0, 0.03, 0, 3, 0.96},
    {0.89f, 0.45f, 0.64f, 0.0f, 300, 300, 0.8, 0.35, 0, 1, 1.0, 0.0, true},
    {0.32f, 0.5f, 0.22f, 0.0f, 60, 100, 0.2, 0.12, 0},
});
static_assert(looks.size() == qcParticleKindCount);

// A drop starts this far below or beside its block.
constexpr double dropGap = 0.05;
// Whether particles of `kind` belong to a cloud and count against its own share.
bool isCloud(QcParticleKind kind)
{
    return kind == QcParticleKind::DragonBreath || kind == QcParticleKind::EntityEffect;
}

// Share of a particle's life over which it fades in and out.
constexpr double fadeIn = 0.1;
constexpr double fadeOut = 0.25;

// Whether the block `id` (none: not loaded) leaves its cell free: loaded, no liquid, no collision.
bool isFreeBlock(const QcBlockAccess &world, std::optional<QcBlockId> id)
{
    if (!id || !world.content().isValidBlock(*id)) {
        return false;
    }
    return !world.content().block(*id).liquid && world.content().state(*id).collision.isEmpty();
}

bool isFree(const QcBlockAccess &world, QcBlockPos pos)
{
    return isFreeBlock(world, world.blockAt(pos));
}

bool isOpaque(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> id = world.blockAt(pos);
    return id && world.content().isValidBlock(*id) && world.content().state(*id).opaque;
}

bool isSolid(const QcBlockAccess &world, const QcVec3 &position)
{
    const QcBlockPos cell{static_cast<int>(std::floor(position.x)), static_cast<int>(std::floor(position.y)), static_cast<int>(std::floor(position.z))};
    const std::optional<QcBlockId> id = world.blockAt(cell);
    if (!id || !world.content().isValidBlock(*id)) {
        return true;
    }
    return world.content().block(*id).liquid || !world.content().state(*id).collision.isEmpty();
}

// A cell offset of up to `radius` along one axis, nearer ones likelier (the role model's draw).
int offsetIn(QRandomGenerator &random, int radius)
{
    return random.bounded(radius) - random.bounded(radius);
}

// The particle sections (QcBlockAccess::particleSectionsOf) of the chunks within `radius` of a
// centre, asked once per tick (decision E-1192): a sample in a section without a block giving off
// particles needs no lookup when the biome has no particles of its own.
class ParticleSections
{
public:
    ParticleSections(const QcBlockAccess &world, QcBlockPos centre, int radius)
        : m_first(centre.offset(-radius, 0, -radius).chunk())
    {
        const QcChunkPos last = centre.offset(radius, 0, radius).chunk();
        m_side = last.x - m_first.x + 1;
        m_masks.reserve(static_cast<std::size_t>(m_side) * static_cast<std::size_t>(last.z - m_first.z + 1));
        for (int z = m_first.z; z <= last.z; ++z) {
            for (int x = m_first.x; x <= last.x; ++x) {
                m_masks.push_back(world.particleSectionsOf({x, z}));
            }
        }
    }

    // Whether no chunk in reach may give off particles.
    [[nodiscard]] bool none() const
    {
        return std::ranges::all_of(masks(), [](quint32 mask) { return mask == 0; });
    }
    // Whether the section holding `pos` (within the radius, inside the world height) may.
    [[nodiscard]] bool mayGiveOff(QcBlockPos pos) const
    {
        const QcChunkPos chunk = pos.chunk();
        const int column = chunk.x - m_first.x;
        const int row = chunk.z - m_first.z;
        if (column < 0 || column >= m_side || row < 0) {
            return false;
        }
        const std::size_t index = static_cast<std::size_t>(row) * static_cast<std::size_t>(m_side) + static_cast<std::size_t>(column);
        return index < masks().size() && (masks()[index] >> (pos.y / QcWorld::sectionHeight) & 1u) != 0;
    }

private:
    [[nodiscard]] const std::vector<quint32> &masks() const { return m_masks; }

    QcChunkPos m_first;
    int m_side = 0;
    std::vector<quint32> m_masks;
};

} // namespace

QcAtmosphereParticles::QcAtmosphereParticles(int budget, quint32 seed)
    : m_budget(budget)
    , m_random(seed)
{
}

QcParticleLook QcAtmosphereParticles::look(QcParticleKind kind)
{
    return looks[static_cast<std::size_t>(kind)];
}

void QcAtmosphereParticles::update(const QcBlockAccess &world, const QcBiomeAtmosphere &atmosphere, const QcVec3 &eye, double seconds)
{
    move(world, eye, seconds);

    setPending(std::min(pending() + seconds, maxTicksPerUpdate * QcPhysics::tickDuration));
    while (pending() >= QcPhysics::tickDuration) {
        setPending(pending() - QcPhysics::tickDuration);
        spawnTick(world, atmosphere, eye);
    }
}

void QcAtmosphereParticles::spawnTick(const QcBlockAccess &world, const QcBiomeAtmosphere &atmosphere, const QcVec3 &eye)
{
    const QcBlockPos centre{static_cast<int>(std::floor(eye.x)), static_cast<int>(std::floor(eye.y)), static_cast<int>(std::floor(eye.z))};
    // The corners of the far cube lie beyond keepDistance; what spawned there would end at once.
    const auto keep = static_cast<int>(keepDistance * keepDistance);
    // Without particles of the biome only blocks give off any; the overworld mostly has none.
    const bool blocksOnly = atmosphere.particles.isEmpty();
    const ParticleSections sections(world, centre, farRadius);
    if (blocksOnly && sections.none()) {
        return;
    }
    for (const auto &[samples, radius] : {std::pair{nearSamples, nearRadius}, std::pair{farSamples, farRadius}}) {
        for (int i = 0; i < samples && particles().size() - breathCount() < m_budget; ++i) {
            const int dx = offsetIn(random(), radius);
            const int dy = offsetIn(random(), radius);
            const int dz = offsetIn(random(), radius);
            const QcBlockPos pos = centre.offset(dx, dy, dz);
            if (dx * dx + dy * dy + dz * dz <= keep && (!blocksOnly || (pos.isInsideWorldHeight() && sections.mayGiveOff(pos)))) {
                spawnIn(world, atmosphere, pos);
            }
        }
    }
}

void QcAtmosphereParticles::spawnIn(const QcBlockAccess &world, const QcBiomeAtmosphere &atmosphere, QcBlockPos pos)
{
    if (!pos.isInsideWorldHeight()) {
        return;
    }
    // One lookup serves the biome's particles and the block's.
    const std::optional<QcBlockId> id = world.blockAt(pos);
    if (!atmosphere.particles.isEmpty() && isFreeBlock(world, id)) {
        for (const QcParticleChance &particle : atmosphere.particles) {
            if (unit() < particle.chance) {
                add(particle.kind, {pos.x + unit(), pos.y + unit(), pos.z + unit()});
            }
        }
    }
    if (id && world.content().isValidBlock(*id)) {
        giveOffAll(world, *id, pos);
    }
}

void QcAtmosphereParticles::sampleBlock(const QcBlockAccess &world, QcBlockPos pos)
{
    const std::optional<QcBlockId> id = world.blockAt(pos);
    if (id && world.content().isValidBlock(*id)) {
        giveOffAll(world, *id, pos);
    }
}

void QcAtmosphereParticles::giveOffAll(const QcBlockAccess &world, QcBlockId id, QcBlockPos pos)
{
    for (const QcParticleEmitter &emitter : world.content().block(id).particles) {
        if (unit() < emitter.chance) {
            giveOff(world, emitter, pos);
        }
    }
}

void QcAtmosphereParticles::giveOff(const QcBlockAccess &world, const QcParticleEmitter &emitter, QcBlockPos pos)
{
    using From = QcParticleEmitter::From;
    // Somewhere on a face, not right at its edge.
    const double u = 0.1 + 0.8 * unit();
    const double v = 0.1 + 0.8 * unit();
    switch (emitter.from) {
    case From::Top:
        if (isFree(world, pos.offset(0, 1, 0))) {
            add(emitter.kind, {pos.x + u, pos.y + 1.0 + dropGap, pos.z + v});
        }
        return;
    case From::Bottom:
        if (isFree(world, pos.offset(0, -1, 0))) {
            add(emitter.kind, {pos.x + u, pos.y - dropGap, pos.z + v});
        }
        return;
    case From::Through:
        // Through a full block into a free cell, as liquids soak through a ceiling.
        if (isOpaque(world, pos.offset(0, -1, 0)) && isFree(world, pos.offset(0, -2, 0))) {
            add(emitter.kind, {pos.x + u, pos.y - 1.0 - dropGap, pos.z + v});
        }
        return;
    case From::Inside:
        // About the middle of its own cell: the tip of a rod, the face of a portal.
        add(emitter.kind, {pos.x + 0.3 + 0.4 * unit(), pos.y + 0.3 + 0.4 * unit(), pos.z + 0.3 + 0.4 * unit()});
        return;
    case From::Faces:
        break;
    }

    // A random face; none from the top, and none where the neighbour covers it.
    static constexpr std::array<std::array<int, 3>, 6> faces = {{{0, 1, 0}, {0, -1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}}};
    const std::array<int, 3> &face = faces[static_cast<std::size_t>(random().bounded(6))];
    const QcBlockPos neighbour = pos.offset(face[0], face[1], face[2]);
    if (face[1] > 0 || isOpaque(world, neighbour)) {
        return;
    }
    const auto across = [&](int axis, double inside) { return axis > 0 ? 1.0 + dropGap : (axis < 0 ? -dropGap : inside); };
    add(emitter.kind, {pos.x + across(face[0], u), pos.y + across(face[1], v), pos.z + across(face[2], face[0] != 0 ? v : u)});
}

void QcAtmosphereParticles::breathe(const QcVec3 &centre, double radius, double seconds, std::optional<quint32> colour)
{
    const double perTick = std::numbers::pi * radius * radius * breathPerSquareMetre;
    // A cloud whose particles would not fit into its share spawns thinner.
    const double share = std::min(1.0, breathBudget / (perTick * (colour ? speckMeanTicks : breathMeanTicks)));
    const double expected = perTick * share * seconds / QcPhysics::tickDuration;
    const int count = static_cast<int>(expected) + (unit() < expected - std::floor(expected) ? 1 : 0);
    for (int i = 0; i < count; ++i) {
        // Evenly over the disc.
        const double distance = radius * std::sqrt(unit());
        const double angle = 2.0 * std::numbers::pi * unit();
        if (colour) {
            // The role model's speck starts at rest on the cloud's height.
            addMoving(QcParticleKind::EntityEffect, centre + QcVec3{distance * std::cos(angle), 0.0, distance * std::sin(angle)}, {}, colour);
            continue;
        }
        const QcVec3 drift{breathDrift * (2.0 * unit() - 1.0), 0.0, breathDrift * (2.0 * unit() - 1.0)};
        addMoving(QcParticleKind::DragonBreath, centre + QcVec3{distance * std::cos(angle), 0.2 * unit(), distance * std::sin(angle)}, drift);
    }
}

void QcAtmosphereParticles::trail(QcParticleKind kind, const QcVec3 &from, const QcVec3 &to, double perTick, double seconds)
{
    const double expected = perTick * seconds / QcPhysics::tickDuration;
    const int count = static_cast<int>(expected) + (unit() < expected - std::floor(expected) ? 1 : 0);
    for (int i = 0; i < count; ++i) {
        // A little around the point, as the role model's trails scatter.
        const QcVec3 jitter{0.25 * (unit() - 0.5), 0.25 * (unit() - 0.5), 0.25 * (unit() - 0.5)};
        add(kind, from + (to - from) * unit() + jitter);
    }
}

void QcAtmosphereParticles::burst(QcParticleKind kind, const QcVec3 &centre, int count, double speed)
{
    for (int i = 0; i < count; ++i) {
        // Evenly over the directions of a sphere.
        const double up = 2.0 * unit() - 1.0;
        const double angle = 2.0 * std::numbers::pi * unit();
        const double across = std::sqrt(std::max(0.0, 1.0 - up * up));
        const QcVec3 direction{across * std::cos(angle), up, across * std::sin(angle)};
        addMoving(kind, centre, direction * (speed * (0.5 + 0.5 * unit())));
    }
}

void QcAtmosphereParticles::place(QcParticleKind kind, const QcVec3 &position)
{
    add(kind, position);
}

void QcAtmosphereParticles::add(QcParticleKind kind, const QcVec3 &position)
{
    addMoving(kind, position, {});
}

double QcAtmosphereParticles::lifeTicks(QcParticleKind kind)
{
    // The role model's breath lives 20 / (0.2 + 0.8u) ticks, a potion's speck 8 / (0.2 + 0.8u):
    // mostly short, some long.
    if (kind == QcParticleKind::DragonBreath) {
        return std::floor(20.0 / (0.2 + 0.8 * unit()));
    }
    if (kind == QcParticleKind::EntityEffect) {
        return std::floor(8.0 / (0.2 + 0.8 * unit()));
    }
    const QcParticleLook &shape = looks[static_cast<std::size_t>(kind)];
    return random().bounded(shape.shortestLife, shape.longestLife + 1);
}

void QcAtmosphereParticles::addMoving(QcParticleKind kind, const QcVec3 &position, const QcVec3 &velocity, std::optional<quint32> colour)
{
    // The clouds have their own share on top of the budget.
    const bool breath = isCloud(kind);
    const bool full = breath ? breathCount() >= breathBudget : particles().size() - breathCount() >= m_budget;
    if (full) {
        return;
    }
    const QcParticleLook &shape = looks[static_cast<std::size_t>(kind)];
    Particle particle;
    particle.position = position;
    particle.kind = kind;
    particle.life = lifeTicks(kind) * QcPhysics::tickDuration;
    particle.hang = shape.hangTicks * QcPhysics::tickDuration;
    particle.phase = static_cast<float>(2.0 * std::numbers::pi * unit());
    particle.velocity = velocity;
    particle.colour = colour;
    // Taken out and put back, so the list is not shared and grows in place.
    QList<Particle> grown = particles();
    setParticles({});
    grown.append(particle);
    setParticles(std::move(grown));
    setBreathCount(breathCount() + (breath ? 1 : 0));
}

std::optional<QcAtmosphereParticles::Particle> QcAtmosphereParticles::moved(Particle particle, const QcBlockAccess &world,
                                                                          double seconds)
{
    const QcParticleLook &shape = looks[static_cast<std::size_t>(particle.kind)];
    particle.age += seconds;
    if (shape.hangTicks <= 0) {
        const double sway = shape.sway * std::sin(particle.phase + 2.0 * particle.age);
        const double across = shape.sway * std::cos(particle.phase + 1.3 * particle.age);
        // The push it was spawned with grows by its lift and fades by its drag; it sinks (or
        // rises) all along.
        particle.velocity.y += shape.lift * seconds;
        particle.velocity = particle.velocity * std::pow(shape.drag, seconds / QcPhysics::tickDuration);
        particle.position = particle.position + (QcVec3{sway, -shape.sink, across} + particle.velocity) * seconds;
        if (shape.endsOnSolid && isSolid(world, particle.position)) {
            return std::nullopt;
        }
        return particle;
    }

    // A drop hangs, then falls with gravity until it meets something.
    particle.hang -= seconds;
    if (particle.hang < 0.0) {
        const double drag = std::pow(dropDrag, seconds / QcPhysics::tickDuration);
        particle.velocity.y = (particle.velocity.y - dropGravity * seconds) * drag;
        particle.position = particle.position + particle.velocity * seconds;
        if (isSolid(world, particle.position)) {
            return std::nullopt;
        }
    }
    return particle;
}

void QcAtmosphereParticles::move(const QcBlockAccess &world, const QcVec3 &eye, double seconds)
{
    const double keep = keepDistance * keepDistance;
    // Taken out and put back, so the list is not shared: moved and compacted in place.
    QList<Particle> moving = particles();
    setParticles({});
    for (Particle &particle : moving) {
        const std::optional<Particle> next = moved(particle, world, seconds);
        if (next) {
            particle = *next;
        } else {
            // A drop that met something has lived its life.
            particle.age = particle.life;
        }
    }
    moving.removeIf([&eye, keep](const Particle &particle) {
        const QcVec3 d = particle.position - eye;
        return particle.age >= particle.life || d.x * d.x + d.y * d.y + d.z * d.z > keep;
    });
    setBreathCount(static_cast<int>(std::ranges::count_if(moving, isCloud, &Particle::kind)));
    setParticles(std::move(moving));
}

QcPrecipitationDrop QcAtmosphereParticles::dropOf(const Particle &particle, const QcVec3 &origin)
{
    const double share = particle.life > 0.0 ? particle.age / particle.life : 1.0;
    const double fade = std::clamp(std::min(share / fadeIn, (1.0 - share) / fadeOut), 0.0, 1.0);
    // Drops stay whole while they hang and fall.
    const QcParticleLook &shape = looks[static_cast<std::size_t>(particle.kind)];
    const bool drop = shape.hangTicks > 0;
    QcVec3 relative = particle.position - origin;
    if (drop) {
        // The renderer draws a dot above its point; a drop hangs below it.
        relative.y -= QcPrecipitationField::flakeSize * (1.0 + shape.grow / 4.0);
    }
    QcPrecipitationDrop shown;
    shown.x = static_cast<float>(relative.x);
    shown.y = static_cast<float>(relative.y);
    shown.z = static_cast<float>(relative.z);
    shown.snow = 1;
    shown.alpha = static_cast<quint8>(std::lround(255.0 * (drop ? 1.0 : fade)));
    shown.palette = static_cast<quint8>(1 + static_cast<int>(particle.kind));
    shown.grow = static_cast<quint8>(shape.grow);
    if (particle.colour) {
        shown.red = static_cast<quint8>((*particle.colour >> 16U) & 0xffU);
        shown.green = static_cast<quint8>((*particle.colour >> 8U) & 0xffU);
        shown.blue = static_cast<quint8>(*particle.colour & 0xffU);
        shown.tinted = 1;
    }
    return shown;
}
