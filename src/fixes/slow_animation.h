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

// What decides how fast a client plays a player's animations, from the server's side:
//   - how many ticks the server simulates per second (the whole game, animations included, slows down
//     with it when the server falls behind its tick rate),
//   - the pawn's networked CBaseEntity::m_flTimeScale (the entity's own time scale, multiplied into its
//     animation time),
//   - the anim graph controller's networked m_flPlaybackRate.
// The earlier version reloaded the map on an empty server to reset curtime -- but a changelevel already
// restarts the server tick and curtime, and a test server faked to 72 h of process uptime animated
// normally, so that reset never touched the cause. This one watches the three and keeps the pawns' values
// at their normal 1, logging whatever it finds so the next slowdown says where it comes from.
#pragma once

#include "fix.h"

class CSlowAnimationFix final : public CFix
{
public:
    const char* GetName() const override { return "slow_animation"; }
    const char* GetDescription() const override
    {
        return "Animations playing slow: logs when the server simulates fewer ticks per second than\n"
               "its tick rate, and puts a player pawn's time scale / anim playback rate back to 1\n"
               "(logged) when something moved it.";
    }
    const char* GetConfigDefaults() const override
    {
        return R"json(
        "min_tick_ratio": 0.95,      // log when the server simulates less than this share of its tick rate
        "reset_time_scale": true,    // a pawn's m_flTimeScale back to 1
        "reset_playback_rate": true  // a pawn's anim graph m_flPlaybackRate back to 1
)json";
    }

    void ReadConfig(const FixConfig& config) override;
    bool Load(char* error, size_t maxlen) override;
    void OnGameFrame(bool simulating) override;

private:
    void CheckPawns();

    float m_flMinTickRatio = 0.95f;
    bool m_bResetTimeScale = true;
    bool m_bResetPlaybackRate = true;

    // Ticks simulated since m_dWindowStart (Plat_FloatTime, real seconds)
    double m_dWindowStart = 0.0;
    int m_iWindowTicks = 0;
    double m_dLastSlowLog = -1.0e9;
};
