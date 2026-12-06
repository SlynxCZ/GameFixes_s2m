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

#include "block_peerlist.h"

#include <source2mod/sdk/schema/enums/SVC_Messages.h>

#include <cstdio>

// The outgoing server message this fix drops: the peer roster the client needs
// to build its P2P voice mesh.
static constexpr int kSvcPeerList = static_cast<int>(SVC_Messages::svc_PeerList);

const char* CBlockPeerListFix::GetDescription() const
{
    return "Stops the server sending svc_PeerList, so clients never build the P2P voice peer mesh a malicious\n"
           "player abuses to crash or flood others with direct CP2P_Voice packets (no server relay in the path).\n"
           "Disables in-game P2P voice (proximity / party voice); ordinary relayed team voice is unaffected. Off\n"
           "by default; enable it only if your server does not use sv_voice_proximity.";
}

bool CBlockPeerListFix::Load(char* error, size_t maxlen)
{
    if (!g_pSource2ModNetworkMessages)
    {
        g_pSource2ModAPI->Format(error, maxlen, "the core has no network messages interface: update Source2Mod");
        return false;
    }

    // The server-internal message hook: the engine's own per-client
    // CServerSideClient::SendNetMessage, where svc_PeerList goes out. Dropping
    // it here keeps it from reaching any client.
    m_hookId = g_pSource2ModNetworkMessages->HookServerInternalMessage({ this, &CBlockPeerListFix::OnServerMessage });
    if (!m_hookId)
    {
        g_pSource2ModAPI->Format(error, maxlen, "could not hook the server's outgoing messages");
        return false;
    }

    Log("dropping svc_PeerList through the core's server message hook; in-game P2P voice is off");
    return true;
}

void CBlockPeerListFix::Unload()
{
    if (m_hookId && g_pSource2ModNetworkMessages)
        g_pSource2ModNetworkMessages->UnhookServerInternalMessage(m_hookId);
    m_hookId = 0;
}

void CBlockPeerListFix::OnStartupServer(StartupServerContext& ctx)
{
    if (m_nDropped)
        Log("%llu svc_PeerList message(s) dropped on the last map", static_cast<unsigned long long>(m_nDropped));

    m_nDropped = 0;
    m_bLoggedFirstDrop = false;
}

Action CBlockPeerListFix::OnServerMessage(CPlayerSlot slot, int nMessageId, void* pMessage)
{
    if (nMessageId != kSvcPeerList)
        return Action::Ignore;

    m_nDropped++;
    if (!m_bLoggedFirstDrop)
    {
        m_bLoggedFirstDrop = true;
        Log("dropped svc_PeerList to slot %d (clients will not build the P2P voice mesh)", slot.Get());
    }

    // Supersede: the engine skips the original send, so this client never
    // receives the peer roster.
    return Action::Supersede;
}
