// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/inventory/QcItemStack.h"

#include <QList>

class QcBlockUpdateQueue;
class QcServerSounds;
class QcServerState;

/*! \brief Block changes of the server with their consequences: clients are told, neighbours
    queued for an update, machines and chests spill their contents, placed saplings start to grow
    and broken blocks drop their items. */
class QcServerBlocks
{
public:
    QcServerBlocks(QcServerState &state, QcServerSounds &sounds, QcBlockUpdateQueue &updates);

    /*! Sets \a block at \a pos, tells clients and queues its neighbours for an update. */
    void setAndBroadcast(QcBlockPos pos, QcBlockId block);
    /*! Sets \a block at \a pos like setAndBroadcast() without telling the clients (a piston's block
        arrives later, decision E-337). Returns \c false when the block could not be set. */
    [[nodiscard]] bool setQuietly(QcBlockPos pos, QcBlockId block);
    /*! Tells the clients that have the chunk that \a pos shows \a block. */
    void sendBlock(QcBlockPos pos, QcBlockId block) const;
    /*! Removes the block at \a pos as if broken: drops its items (when \a drops is set) and lets
        dependent blocks react (leaves decay, unsupported saplings break). The other half of a
        door breaks with it under the same drop decision. The \a tool that mined it changes the
        drops by its silk touch and fortune (decisions E-1250, E-1251). */
    void breakBlock(QcBlockPos pos, bool drops, const QcItemStack &tool = {});
    /*! Drops the contents that block entities spilled (QcBlockEntities::takeSpills) as items. */
    void dropSpills();
    /*! Drops the items of block state \a block as if it broke at \a pos (each drop by its
        chance, only from the states its \c {when} allows); ores add their experience (decision
        E-398). A container or machine with a custom name \a name (decision E-873) drops its item
        with that name. Mined with silk touch on \a tool, a block with a
        QcBlockDefinition::silkTouchDrop drops that instead, without experience; fortune on it
        raises the drops by their bonus (QcDropRolls). */
    void dropBlockItems(QcBlockId block, QcBlockPos pos, const QString &name = {}, const QcItemStack &tool = {});
    /*! Drops the items of \a block at \a pos like dropBlockItems() (with the custom \a name and
        the \a tool) but without experience: blocks an explosion breaks give none (decision
        E-602). */
    void dropItemsWithoutExperience(QcBlockId block, QcBlockPos pos, const QString &name = {}, const QcItemStack &tool = {});
    /*! Drops \a stacks as items at \a pos. */
    void dropStacks(const QList<QcItemStack> &stacks, QcBlockPos pos);

private:
    // Whether `tool` mines `block` whole: it carries silk touch and the block has a
    // QcBlockDefinition::silkTouchDrop (decision E-1250).
    [[nodiscard]] bool takesWhole(QcBlockId block, const QcItemStack &tool) const;
    // The honey and bees of the nest or hive `block` at `pos` when `tool` takes it whole (silk
    // touch, decision E-1283), taken out of the hive table; none for other blocks and tools.
    [[nodiscard]] std::optional<QcHiveData> takeHive(QcBlockPos pos, QcBlockId block, const QcItemStack &tool);
    // Whether `item` places a block that holds a container or machine, so its drop takes the
    // block's custom name (decision E-873).
    bool holdsName(QcItemId item) const;

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcBlockUpdateQueue &m_updates;
};
