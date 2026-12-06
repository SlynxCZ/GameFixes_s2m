/**
 * vim: set ts=4 sw=4 tw=99 noet:
 * =============================================================================
 * GameFixes_s2m
 * Copyright (C) 2026 Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl.
 * =============================================================================
 *
 * This program is free software; you can redistribute it and/or modify it under
 * the terms of the GNU General Public License, version 3.0, as published by the
 * Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * As a special exception, Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl gives
 * you permission to link the code of this program (as well as its derivative
 * works) to "Counter-Strike 2," "Source 2," "Steam," and any Game MODs or
 * server software running on software by Valve Corporation. You must obey the
 * GNU General Public License in all respects for all other code used.
 *
 * Additionally, this exception applies to all derivative works unless
 * otherwise stated in LICENSE.txt.
 *
 * Authors:
 *   - Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl
 *
 * Project: GameFixes_s2m
 */

// CS2 clients talk to each other directly over Steam's peer-to-peer networking
// (ISteamNetworkingMessages / SDR), not only through the game server. The
// engine's CNetworkP2PService builds that peer mesh from the svc_PeerList the
// server sends each client (the roster of everyone's SteamID and SDR routing),
// and the client uses it to form a C_CS2VoicePeerGroup for in-game P2P voice
// (proximity / party voice, played as sounds/PartyVoice_<xuid>.vsnd).
//
// A malicious client on the server can abuse that: it sends crafted CP2P_Voice
// packets (net message 257) straight to another player over the P2P link, with
// no game-server relay in the path -- so nothing on the server can see or drop
// them. Depending on the client build this has been used to crash or flood the
// victim. The one server-side lever is to stop handing clients the roster they
// build the mesh from: without svc_PeerList the client never forms the peer
// group, so there is no P2P voice session to send CP2P_Voice into.
//
// This fix drops svc_PeerList on its way out to every client (the core's
// server-internal message hook, the engine's own CServerSideClient send path).
// What it disables: in-game P2P voice -- proximity voice (sv_voice_proximity)
// and party/lobby voice between players on the server. What it does NOT touch:
// ordinary team voice, which the server relays as clc_VoiceData / svc_VoiceData
// and plays as sounds/ServerVoice.vsnd -- a separate path that does not need
// the peer list. Turn this off if your server actually uses sv_voice_proximity.
#pragma once

#include "fix.h"

#include <cstddef>
#include <cstdint>

class CBlockPeerListFix final : public CFix
{
public:
    const char* GetName() const override { return "block_peerlist"; }
    const char* GetDescription() const override;

    // Off by default: it disables in-game P2P voice (proximity / party voice),
    // so a server turns it on only when it wants that trade for the protection.
    bool EnabledByDefault() const override { return false; }

    bool Load(char* error, size_t maxlen) override;
    void Unload() override;
    void OnStartupServer(StartupServerContext& ctx) override;

private:
    Action OnServerMessage(CPlayerSlot slot, int nMessageId, void* pMessage);

    Source2ModNetMessageHookId m_hookId = 0;
    uint64_t m_nDropped = 0;
    bool m_bLoggedFirstDrop = false;
};
