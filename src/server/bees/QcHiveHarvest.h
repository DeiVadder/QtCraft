// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"

class QcServerBees;
class QcServerBlocks;
class QcServerInventory;
class QcServerSounds;
class QcServerState;
struct QcItemStack;
struct QcServerClient;

/*! \brief What players and dispensers do with nests and hives (decision E-1283): shears take
    three honeycombs from a full one, a glass bottle a honey bottle, both empty its honey. Without
    a lit campfire close below (QcBeeRules::smokeReach) the bees inside come out angry at the
    player and the bees around it turn on him too. A hive placed from an item taken with silk
    touch gets its honey and bees back. */
class QcHiveHarvest
{
public:
    QcHiveHarvest(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory, QcServerBees &bees);

    /*! Harvests the full hive at \a pos with what the player of \a client holds; returns false
        when the click is not a harvest (no hive, not full, neither shears nor a bottle). */
    bool use(QcServerClient &client, QcBlockPos pos);
    /*! Harvests the full hive at \a pos for a dispenser with \a tool (shears or a glass bottle):
        the bees come out calm, smoke or not (the role model's). Returns the honey bottle or the
        combs; an empty list when it harvested nothing. */
    [[nodiscard]] QList<QcItemStack> dispense(QcBlockPos pos, const QcItemStack &tool);
    /*! A block was placed at \a pos from \a stack: a hive gets the honey and bees its item
        carries (QcItemData::hive). */
    void placed(QcBlockPos pos, const QcItemStack &stack);
    /*! Returns whether a lit campfire smokes the hive at \a pos: the first block below it within
        QcBeeRules::smokeReach that has a collision box is one. */
    [[nodiscard]] bool smoked(QcBlockPos pos) const;

private:
    // What a full hive at `pos` gives to `tool`, empty when it is not full or `tool` takes
    // nothing; the hive's honey is gone after a harvest.
    QList<QcItemStack> take(QcBlockPos pos, const QcItemStack &tool);
    // The honey level of the hive at `pos`; -1 when there is none.
    int honeyAt(QcBlockPos pos) const;

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerBlocks &m_blocks;
    QcServerInventory &m_inventory;
    QcServerBees &m_bees;
};
