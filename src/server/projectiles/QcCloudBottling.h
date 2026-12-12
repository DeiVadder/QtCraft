// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class QcServerInventory;
class QcServerSounds;
class QcServerState;
struct QcAabb;
struct QcProjectile;
struct QcServerClient;

/*! \brief Glass bottles filled from lingering clouds (decision E-1402; the role model's dragon's
    breath in a bottle).

    A player who uses a glass bottle (QcItemDefinition::bottles) while his box, grown by
    QcLingerDefinition::bottleReach on every side, meets a cloud whose kind names a
    QcLingerDefinition::bottle gets that item for one of his bottles, and the cloud loses
    QcLingerDefinition::bottleShrink of its radius (QcProjectile::shrunk). It comes before water:
    a bottle near such a cloud fills from the cloud wherever it is aimed. */
class QcCloudBottling
{
public:
    /*! Works on the clouds of \a state, plays through \a sounds and fills through \a inventory. */
    QcCloudBottling(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory);

    /*! The player of \a client used his held item: a glass bottle near a cloud with a bottle item
        fills from it. Returns whether it did. */
    bool fill(QcServerClient &client);

private:
    // The first cloud with a bottle item whose space `reach` meets; nullptr for none.
    [[nodiscard]] QcProjectile *cloudIn(const QcAabb &reach);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerInventory &m_inventory;
};
