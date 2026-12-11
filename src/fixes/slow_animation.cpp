/**
 * vim: set ts=4 sw=4 tw=99 noet:
 * =============================================================================
 * GameFixes_s2m
 * Copyright (C) 2026 Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl.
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
 * As a special exception, Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl gives
 * you permission to link the code of this program (as well as its derivative
 * works) to "Counter-Strike 2," "Source 2," "Steam," and any Game MODs or
 * server software running on software by Valve Corporation. You must obey the
 * GNU General Public License in all respects for all other code used.
 *
 * Additionally, this exception applies to all derivative works unless
 * otherwise stated in LICENSE.txt.
 *
 * Authors:
 *   - Michal "Slynx (˙·٠● S l y n x ●٠·˙)" Přikryl
 *
 * Project: GameFixes_s2m
 */

#include "slow_animation.h"

#include <source2mod/sdk/schema/classes/CBaseAnimGraphController.h>
#include <source2mod/sdk/schema/classes/CBasePlayerController.h>
#include <source2mod/sdk/schema/classes/CBasePlayerPawn.h>
#include <source2mod/sdk/schema/classes/CCSPlayerController.h> // FromSlot hands back the concrete controller
#include <source2mod/sdk/schema/classes/CBodyComponentBaseAnimGraph.h>

#include <gameentitysystem.h>
#include <tier0/platform.h>

#include <shareddefs.h> // TICK_INTERVAL

#include <cmath>

namespace
{
    // CS2's fixed simulation rate, from the SDK (TICK_INTERVAL = 1/64 s)
    constexpr double TickRate = 1.0 / TICK_INTERVAL;
    // The tick rate is measured over this many real seconds
    constexpr double Window = 5.0;
}

void CSlowAnimationFix::ReadConfig(const FixConfig& config)
{
    m_flMinTickRatio = config.GetFloat("min_tick_ratio", 0.95f);
    m_bResetTimeScale = config.GetBool("reset_time_scale", true);
    m_bResetPlaybackRate = config.GetBool("reset_playback_rate", true);
}

bool CSlowAnimationFix::Load(char* error, size_t maxlen)
{
    m_dWindowStart = Plat_FloatTime();
    m_iWindowTicks = 0;

    // The pawns once a second (the scheduler's repeating timer, dropped with the fix)
    if (!AddRepeatingTimer(1.0f, [this]() { CheckPawns(); }))
    {
        g_pSource2ModAPI->Format(error, maxlen, "could not create the pawn check timer");
        return false;
    }

    Log("watching the tick rate (log below %.0f%% of %.0f/s) and the pawns' time scale / playback rate",
        m_flMinTickRatio * 100.0f, TickRate);
    return true;
}

// The server's real tick rate: simulated frames per real second. A server falling behind its tick rate
// runs the whole game slower than real time -- the clients see every animation slowed down with it.
void CSlowAnimationFix::OnGameFrame(bool simulating)
{
    if (simulating)
        m_iWindowTicks++;

    const double now = Plat_FloatTime();
    const double elapsed = now - m_dWindowStart;
    if (elapsed < Window)
        return;

    const double rate = m_iWindowTicks / elapsed;
    m_dWindowStart = now;
    const int ticks = m_iWindowTicks;
    m_iWindowTicks = 0;

    // Hibernating (nothing simulated) is not slow
    if (ticks == 0 || rate >= TickRate * m_flMinTickRatio)
        return;

    if (now - m_dLastSlowLog >= 60.0)
    {
        m_dLastSlowLog = now;
        Log("the server simulates %.1f ticks/s of %.0f (%d ticks in %.1f s): the game, animations included, "
            "runs %.0f%% slower than real time -- the server can't keep up (CPU, a long frame)",
            rate, TickRate, ticks, elapsed, (1.0 - rate / TickRate) * 100.0);
    }
}

void CSlowAnimationFix::CheckPawns()
{
    GF_VPROF("GameFixes::slow_animation::CheckPawns");

    CGameEntitySystem* pEntitySystem = GameEntitySystem();
    CGlobalVars* pGlobals = g_pEngineServer->GetServerGlobals();
    if (!pEntitySystem || !pGlobals)
        return;

    for (int i = 0; i < pGlobals->maxClients; i++)
    {
        auto* pController = CBasePlayerController::FromSlot(i);
        CBasePlayerPawn* pPawn = pController ? pController->m_hPawn().Get() : nullptr;
        if (!pPawn)
            continue;

        // The entity's time scale: 1 unless something slowed the entity down
        const float flTimeScale = pPawn->m_flTimeScale();
        if (std::fabs(flTimeScale - 1.0f) > 0.001f)
        {
            Log("pawn of slot %d: m_flTimeScale %.3f%s", i, flTimeScale, m_bResetTimeScale ? " -> 1" : "");
            if (m_bResetTimeScale)
                pPawn->m_flTimeScale = 1.0f;
        }

        // The anim graph's playback rate (a player's graph runs at 1). The controller is embedded in the body
        // component; the schema field's own network state change reaches the entity through it.
        auto* pBody = static_cast<CBodyComponentBaseAnimGraph*>(pPawn->m_CBodyComponent());
        if (!pBody)
            continue;

        CBaseAnimGraphController& controller = pBody->m_animationController();
        const float flRate = controller.m_flPlaybackRate();
        if (std::fabs(flRate - 1.0f) > 0.001f)
        {
            Log("pawn of slot %d: anim graph m_flPlaybackRate %.3f%s", i, flRate, m_bResetPlaybackRate ? " -> 1" : "");
            if (m_bResetPlaybackRate)
                controller.m_flPlaybackRate = 1.0f;
        }
    }
}
