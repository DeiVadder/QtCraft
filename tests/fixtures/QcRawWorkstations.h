// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcMessages.h"

#include <QHash>

#include <optional>

// What a raw protocol client (QcRawClient) recorded about the open workstation screens: the
// stonecutter (decision E-785), the enchanting table (decision E-864), the anvil (decision E-866),
// the smithing table (decision E-1115) and the beacon (decision E-1142), with the beacons' beams.
struct QcRawWorkstations
{
    // Opens, states and closes of the workstations; false for another message.
    bool receivedWorkstation(const QcMessage &message)
    {
        if (const auto *cutter = std::get_if<QcMsg::OpenStonecutter>(&message)) {
            stonecutter = cutter->pos;
        } else if (const auto *cutterState = std::get_if<QcMsg::StonecutterState>(&message)) {
            stonecutterState = *cutterState;
        } else if (std::holds_alternative<QcMsg::CloseStonecutter>(message)) {
            stonecutter.reset();
            stonecutterState = {};
            stonecutterClosed = true;
        } else if (const auto *table = std::get_if<QcMsg::OpenEnchanting>(&message)) {
            enchanting = table->pos;
        } else if (const auto *tableState = std::get_if<QcMsg::EnchantingState>(&message)) {
            enchantingState = *tableState;
        } else if (std::holds_alternative<QcMsg::CloseEnchanting>(message)) {
            enchanting.reset();
            enchantingState = {};
        } else if (const auto *opened = std::get_if<QcMsg::OpenAnvil>(&message)) {
            anvil = opened->pos;
        } else if (const auto *state = std::get_if<QcMsg::AnvilState>(&message)) {
            anvilState = *state;
        } else if (std::holds_alternative<QcMsg::CloseAnvil>(message)) {
            anvil.reset();
            anvilState = {};
        } else if (const auto *smith = std::get_if<QcMsg::OpenSmithing>(&message)) {
            smithing = smith->pos;
        } else if (const auto *smithState = std::get_if<QcMsg::SmithingState>(&message)) {
            smithingState = *smithState;
        } else if (std::holds_alternative<QcMsg::CloseSmithing>(message)) {
            smithing.reset();
            smithingState = {};
        } else if (const auto *light = std::get_if<QcMsg::OpenBeacon>(&message)) {
            beacon = light->pos;
        } else if (const auto *lightState = std::get_if<QcMsg::BeaconState>(&message)) {
            beaconState = *lightState;
        } else if (std::holds_alternative<QcMsg::CloseBeacon>(message)) {
            beacon.reset();
            beaconState = {};
        } else if (const auto *grind = std::get_if<QcMsg::OpenGrindstone>(&message)) {
            grindstone = grind->pos;
        } else if (const auto *grindState = std::get_if<QcMsg::GrindstoneState>(&message)) {
            grindstoneState = *grindState;
        } else if (std::holds_alternative<QcMsg::CloseGrindstone>(message)) {
            grindstone.reset();
            grindstoneState = {};
        } else if (const auto *beam = std::get_if<QcMsg::BeaconBeam>(&message)) {
            beams.insert(beam->pos, beam->sections);
        } else {
            return false;
        }
        return true;
    }

    // The open stonecutter, its slots as last sent and whether the server closed one.
    std::optional<QcBlockPos> stonecutter;
    QcMsg::StonecutterState stonecutterState;
    bool stonecutterClosed = false;
    // The open enchanting table and its state as last sent.
    std::optional<QcBlockPos> enchanting;
    QcMsg::EnchantingState enchantingState;
    // The open anvil and its state as last sent.
    std::optional<QcBlockPos> anvil;
    QcMsg::AnvilState anvilState;
    // The open smithing table and its state as last sent.
    std::optional<QcBlockPos> smithing;
    QcMsg::SmithingState smithingState;
    // The open beacon and its state as last sent.
    std::optional<QcBlockPos> beacon;
    QcMsg::BeaconState beaconState;
    // The open grindstone and its state as last sent.
    std::optional<QcBlockPos> grindstone;
    QcMsg::GrindstoneState grindstoneState;
    // The beam last sent for each beacon (no sections: dark).
    QHash<QcBlockPos, QList<QcBeamSection>> beams;
};
