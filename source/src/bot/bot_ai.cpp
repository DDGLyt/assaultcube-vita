//
// C++ Implementation: bot_ai
//
// Description: The AI part comes here(navigation, shooting etc)
//
//
// Author:  <rickhelmus@gmail.com>
//


// Code of CBot - Start

#include "cube.h"
#include "bot.h"
#ifdef BOTCLIENT
#define bots players
#endif

extern weaponinfo_s WeaponInfoTable[MAX_WEAPONS];

#define MINSCOPEDIST 15.0f

vec CBot::GetEnemyPos(playerent *d)
{
    static const float errors[5] = { 1.0f, 2.2f, 4.0f, 6.0f, 9.0f };
    vec chest(d->o);
    chest.z -= 1.3f;
    vec o = ::IsVisible(m_pMyEnt->o, chest) ? chest : d->o;
    if (m_pMyEnt->weaponsel->type == GUN_SNIPER && m_sSkillNr < 2 && d->head.x >= 0) o = d->head;

    if (m_pAimTarget != d || lastmillis - m_iAimSeenTime > 1500)
    {
        m_pAimTarget = d;
        m_iAimStartTime = lastmillis;
        m_iAimErrorTime = 0;
    }
    m_iAimSeenTime = lastmillis;
    if (m_iAimErrorTime <= lastmillis)
    {
        float settle = min((lastmillis - m_iAimStartTime) / 1200.0f, 1.0f);
        float err = errors[clamp(int(m_sSkillNr), 0, 4)] * (2.0f - settle);
        m_fAimErrorYaw = RandomFloat(-err, err);
        m_fAimErrorPitch = RandomFloat(-err, err) * 0.6f;
        m_iAimErrorTime = lastmillis + RandomLong(250, 500);
    }
    float dx = o.x - m_pMyEnt->o.x, dy = o.y - m_pMyEnt->o.y, side = tanf(m_fAimErrorYaw * RAD);
    o.x -= dy * side;
    o.y += dx * side;
    o.z += sqrtf(dx * dx + dy * dy) * tanf(m_fAimErrorPitch * RAD);
    return o;
}

// WIP
bool CBot::BotsAgainstHumans()
{
    return false;
}

bool CBot::DetectEnemy(playerent *p)
{
    float dist = GetDistance(p->o);
    bool noticed = dist < m_pBotSkill->flAlwaysDetectDistance || IsInFOV(p) || (p->lastaction && lastmillis - p->lastaction < 600 && dist < 45.0f) || (p == m_pHurtBy && lastmillis - m_iHurtTime < 3000);
    return noticed && IsVisible(p);
}

bool CBot::FindEnemy(void)
{
    // UNDONE: Enemies are now only scored on their distance
    if(BotsAgainstHumans())
    {
        m_pMyEnt->enemy = NULL;
        if(player1->state == CS_ALIVE)
        {
            m_pMyEnt->enemy = player1;
        }

        return m_pMyEnt->enemy != NULL;
    }

    if (m_pMyEnt->enemy) // Bot already has an enemy
    {
        // Check if the enemy is still in game
        bool found = IsInGame(m_pMyEnt->enemy);

        // Check if the enemy is still ingame, still alive, not joined my team and is visible
        if (found && !isteam(m_pMyEnt->team, m_pMyEnt->enemy->team))
        {
            if ((m_pMyEnt->enemy->state == CS_ALIVE) && (IsVisible(m_pMyEnt->enemy)))
                return true;
            else
                m_pPrevEnemy = m_pMyEnt->enemy;
        }
        else
            m_pMyEnt->enemy = NULL;
    }

    if (m_iEnemySearchDelay > lastmillis) return (m_pMyEnt->enemy!=NULL);

    m_pMyEnt->enemy = NULL;

    // Add enemy searchy delay
    float MinDelay = m_pBotSkill->flMinEnemySearchDelay;
    float MaxDelay = m_pBotSkill->flMaxEnemySearchDelay;
    m_iEnemySearchDelay = lastmillis + int(RandomFloat(MinDelay, MaxDelay) * 1000.0f);

    playerent *pNewEnemy = NULL, *d = NULL;
    float flDist, flNearestDist = 99999.9f;
    short EnemyVal, BestEnemyVal = -100;

        // First loop through all bots
        loopv(bots)
        {
            d = bots[i]; // Handy shortcut

            if (d == m_pMyEnt || !d || isteam(d->team, m_pMyEnt->team) || (d->state != CS_ALIVE))
                continue;

            // Check if the enemy is visible
            if(!DetectEnemy(d))
                continue;

            flDist = GetDistance(d->o);
            EnemyVal = 1;

            if (flDist < flNearestDist)
            {
                EnemyVal+=2;
                flNearestDist = flDist;
            }

            if (EnemyVal > BestEnemyVal)
            {
                pNewEnemy = d;
                BestEnemyVal = EnemyVal;
            }
        }

        // Then examine the local player
        if (player1 && player1 != m_pMyEnt && !isteam(player1->team, m_pMyEnt->team) &&
            (player1->state == CS_ALIVE))
        {
            // Check if the enemy is visible
            if(DetectEnemy(player1))
            {
                flDist = GetDistance(player1->o);
                EnemyVal = 1;

                if (flDist < flNearestDist)
                {
                    EnemyVal+=2;
                    flNearestDist = flDist;
                }

                if (EnemyVal > BestEnemyVal)
                {
                    pNewEnemy = player1;
                    BestEnemyVal = EnemyVal;
                }
            }
        }
    //}

    if (pNewEnemy)
    {
        if (!m_pMyEnt->enemy) // Add shoot delay if new enemy is found
        {
            float flMinShootDelay = m_pBotSkill->flMinAttackDelay;
            float flMaxShootDelay = m_pBotSkill->flMaxAttackDelay;

            m_iShootDelay = lastmillis + int(RandomFloat(flMinShootDelay,
                                       flMaxShootDelay) * 1000.0f);
            if (pNewEnemy == m_pPrevEnemy && lastmillis - m_iSawEnemyTime < 2500) m_iShootDelay = lastmillis + RandomLong(60, 140);
        }

        if ((m_pMyEnt->enemy != pNewEnemy) && m_pMyEnt->enemy)
            m_pPrevEnemy = m_pMyEnt->enemy;

        m_pMyEnt->enemy = pNewEnemy;
        return true;
    }

    return false;
}

bool CBot::CheckHunt(void)
{
    if (!BotManager.BotsShoot()) return false;

    if (m_pHuntTarget) // Bot already has an enemy to hunt
    {
        // Check if the enemy is still in game
        bool found = IsInGame(m_pHuntTarget);

        // Check if the enemy is still ingame, still alive, not joined my team and is visible
        if (found && !isteam(m_pMyEnt->team, m_pHuntTarget->team))
        {
            if ((m_pHuntTarget->state == CS_ALIVE) && IsReachable(m_vHuntLocation))
                return true;
        }
        else
            m_pHuntTarget = NULL;
    }

    if (m_iHuntDelay > lastmillis) return (m_pHuntTarget!=NULL);

    if (m_vHuntLocation!=g_vecZero)
        m_vPrevHuntLocation = m_vHuntLocation;

    m_pHuntTarget = NULL;
    m_vHuntLocation = g_vecZero;

    // Add enemy hunt search delay
    m_iHuntDelay = lastmillis + 1500;

    playerent *pNewEnemy = NULL, *d = NULL;
    float flDist, flNearestDist = 99999.9f, flNearestOldPosDistToEnemy = 99999.9f;
    float flNearestOldPosDistToBot = 99999.9f;
    short EnemyVal, BestEnemyVal = -100;
    vec BestOldPos;

        // First loop through all bots
        loopv(bots)
        {
            d = bots[i]; // Handy shortcut

            if (d == m_pMyEnt || !d || isteam(d->team, m_pMyEnt->team) || (d->state != CS_ALIVE))
                continue;

            flDist = GetDistance(d->o);

            if (flDist > 250.0f) continue;

            EnemyVal = 1;

            if (flDist < flNearestDist)
            {
                EnemyVal+=2;
                flNearestDist = flDist;
            }

            if (d == m_pPrevEnemy)
                EnemyVal+=2;

            if (EnemyVal < BestEnemyVal) continue;

            vec bestfromenemy = g_vecZero, bestfrombot = g_vecZero;
            flNearestOldPosDistToEnemy = flNearestOldPosDistToBot = 9999.9f;

            // Check previous locations of enemy
            for (int j=0;j<d->history.size();j++)
            {
                const vec &v = d->history.getpos(j);
                if (v==m_vPrevHuntLocation) continue;

                flDist = GetDistance(d->o, v);

                if ((flDist < flNearestOldPosDistToEnemy) && IsReachable(v))
                {
                    flNearestOldPosDistToEnemy = flDist;
                    bestfromenemy = v;
                }
            }

            // Check previous locations of bot hisself
            for (int j=0;j<m_pMyEnt->history.size();j++)
            {
                const vec &v = m_pMyEnt->history.getpos(j);
                if (v==m_vPrevHuntLocation) continue;

                flDist = GetDistance(v);

                if ((flDist < flNearestOldPosDistToBot) && ::IsVisible(d->o, v) &&
                    IsReachable(v))
                {
                    flNearestOldPosDistToBot = flDist;
                    bestfrombot = v;
                }
            }

            if (bestfromenemy!=g_vecZero)
            {
                pNewEnemy = d;
                BestEnemyVal = EnemyVal;
                BestOldPos = bestfromenemy;
            }
            else if (bestfrombot!=g_vecZero)
            {
                pNewEnemy = d;
                BestEnemyVal = EnemyVal;
                BestOldPos = bestfrombot;
            }

        // Then examine the local player
        if (player1 && player1 != m_pMyEnt && !isteam(player1->team, m_pMyEnt->team) &&
            (player1->state == CS_ALIVE) && ((flDist = GetDistance(player1->o)) <= 250.0f))
        {
            d = player1;
            EnemyVal = 1;

            if (flDist < flNearestDist)
            {
                EnemyVal+=2;
                flNearestDist = flDist;
            }

            if (d == m_pPrevEnemy)
                EnemyVal+=2;

            if (EnemyVal >= BestEnemyVal)
            {
                BestEnemyVal = EnemyVal;
                vec bestfromenemy = g_vecZero, bestfrombot = g_vecZero;
                flNearestOldPosDistToEnemy = flNearestOldPosDistToBot = 9999.9f;

                // Check previous locations of enemy
                for (int j=0;j<d->history.size();j++)
                {
                    const vec &v = d->history.getpos(j);
                    if (v==m_vPrevHuntLocation) continue;

                    flDist = GetDistance(d->o, v);

                    if ((flDist < flNearestOldPosDistToEnemy) && IsReachable(v))
                    {
                        flNearestOldPosDistToEnemy = flDist;
                        bestfromenemy = v;
                    }
                }

                // Check previous locations of bot hisself
                for (int j=0;j<m_pMyEnt->history.size();j++)
                {
                    const vec &v = m_pMyEnt->history.getpos(j);
                    if (v==m_vPrevHuntLocation) continue;

                    flDist = GetDistance(v);

                    if ((flDist < flNearestOldPosDistToBot) && ::IsVisible(d->o, v) &&
                        IsReachable(v))
                    {
                        flNearestOldPosDistToBot = flDist;
                        bestfrombot = v;
                    }
                }

                if (bestfromenemy!=g_vecZero)
                {
                    pNewEnemy = d;
                    BestEnemyVal = EnemyVal;
                    BestOldPos = bestfromenemy;
                }
                else if (bestfrombot!=g_vecZero)
                {
                    pNewEnemy = d;
                    BestEnemyVal = EnemyVal;
                    BestOldPos = bestfrombot;
                }
            }
        }
    }

    if (pNewEnemy)
    {
        if (!m_pHuntTarget) // Add shoot delay if new enemy is found
        {
            float flMinShootDelay = m_pBotSkill->flMinAttackDelay;
            float flMaxShootDelay = m_pBotSkill->flMaxAttackDelay;

            m_iShootDelay = lastmillis + int(RandomFloat(flMinShootDelay,
                                       flMaxShootDelay) * 1000.0f);
        }

        if (m_vHuntLocation!=g_vecZero)
            m_vPrevHuntLocation = m_vHuntLocation;

        m_pHuntTarget = pNewEnemy;
        m_vHuntLocation = BestOldPos;
        m_fPrevHuntDist = 0.0f;
        return true;
    }

    return false;
}

bool CBot::HuntEnemy(void)
{
    if (m_iCombatNavTime > lastmillis)
    {
        SetMoveDir(m_iMoveDir, false);
        return true;
    }

    m_iCombatNavTime = m_iMoveDir = 0;

    bool bDone = false, bNew = false;
    float flDist = GetDistance(m_vHuntLocation);

    if (flDist <= 3.0f)
        bDone = true;

    if ((m_fPrevHuntDist > 0.0) && (flDist > m_fPrevHuntDist))
        bDone = true;

    m_fPrevHuntDist = flDist;

    if ((m_iHuntPlayerUpdateTime < lastmillis) || bDone)
    {
        m_iHuntPlayerUpdateTime = lastmillis + 1250;

        short BestPosIndexFromEnemy = -1, BestPosIndexFromBot = -1,  j;
        float NearestDistToEnemy = 9999.9f, NearestDistToBot = 9999.9f;

        // Check previous locations of enemy
        for (j=0;j<m_pHuntTarget->history.size();j++)
        {
            const vec &OldPos = m_pHuntTarget->history.getpos(j);

            if (bDone && m_vHuntLocation==OldPos)
                continue;

            if (GetDistance(OldPos) > 250.0f)
                continue;

            flDist = GetDistance(m_pHuntTarget->o, OldPos);

            if ((flDist < NearestDistToEnemy) && (IsReachable(OldPos)))
            {
                NearestDistToEnemy = flDist;
                BestPosIndexFromEnemy = j;
                break;
            }
        }

        // Check previous locations of bot
        for (j=0;j<m_pMyEnt->history.size();j++)
        {
            const vec &OldPos = m_pMyEnt->history.getpos(j);

            if (bDone && m_vHuntLocation==OldPos)
                continue;

            if (GetDistance(OldPos) > 25.0f)
                continue;

            flDist = GetDistance(OldPos);

            if ((flDist < NearestDistToBot) && ::IsVisible(m_pHuntTarget->o, OldPos) &&
                (IsReachable(OldPos)))
            {
                NearestDistToBot = flDist;
                BestPosIndexFromBot = j;
                break;
            }
        }

        if (BestPosIndexFromEnemy > -1)
        {
            m_vPrevHuntLocation = m_vHuntLocation;
            m_vHuntLocation = m_pHuntTarget->history.getpos(BestPosIndexFromEnemy);
            bNew = true;
            m_fPrevHuntDist = 0.0f;
        }
        else if (BestPosIndexFromBot > -1)
        {
            m_vPrevHuntLocation = m_vHuntLocation;
            m_vHuntLocation = m_pMyEnt->history.getpos(BestPosIndexFromEnemy);
            bNew = true;
            m_fPrevHuntDist = 0.0f;
        }
    }

    if (!bNew) // Check if current location is still reachable
    {
        if (bDone || !IsReachable(m_vHuntLocation))
        {
            m_pHuntTarget = NULL;
            m_vPrevHuntLocation = m_vHuntLocation;
            m_vHuntLocation = g_vecZero;
            m_fPrevHuntDist = 0.0f;
            m_iHuntDelay = lastmillis + 3500;
            return false;
        }
    }
    else
        condebug("New hunt pos");

    // Aim to position
    //AimToVec(m_vHuntLocation);

    int iMoveDir = GetDirection(GetViewAngles(), m_pMyEnt->o, m_vHuntLocation);

    if (iMoveDir != DIR_NONE)
    {
        m_iMoveDir = iMoveDir;
        m_iCombatNavTime = lastmillis + 125;
    }

    bool aimtopos = true;

    if ((lastmillis - m_iSawEnemyTime) > 1500)
    {
        if (m_iLookAroundDelay < lastmillis)
        {
            if (m_iLookAroundTime > lastmillis)
            {
                if (m_iLookAroundUpdateTime < lastmillis)
                {
                    float flAddAngle;
                    if (m_bLookLeft) flAddAngle = RandomFloat(-110, -80);
                    else flAddAngle = RandomFloat(80, 110);
                    m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->targetyaw + flAddAngle);
                    m_iLookAroundUpdateTime = lastmillis + RandomLong(400, 800);
                }
                aimtopos = false;
            }
            else if (m_iLookAroundTime > 0)
            {
                m_iLookAroundTime = 0;
                m_iLookAroundDelay = lastmillis + RandomLong(750, 1000);
            }
            else
                m_iLookAroundTime = lastmillis + RandomLong(2200, 3200);
        }
    }

    if (aimtopos)
        AimToVec(m_vHuntLocation);

    debugbeam(m_pMyEnt->o, m_vHuntLocation);

    if (m_fYawToTurn <= 25.0f)
        m_iHuntLastTurnLessTime = lastmillis;

    // Bot had to turn much for a while?
    if ((m_iHuntLastTurnLessTime > 0) &&  (m_iHuntLastTurnLessTime < (lastmillis - 1000)))
    {
        m_iHuntPauseTime = lastmillis + 200;
    }

    if (m_iHuntPauseTime >= lastmillis)
    {
        m_pMyEnt->move = 0;
        m_fPrevHuntDist = 0.0f;
    }
    else
    {
        // Check if bot has to jump over a wall...
        if (CheckJump())
            m_pMyEnt->jumpnext = true;
        else // Check if bot has to jump to reach this location
        {
            float flHeightDiff = m_vHuntLocation.z - m_pMyEnt->o.z;
            bool bToHigh = false;
            if (Get2DDistance(m_vHuntLocation) <= 2.0f)
            {
                if (flHeightDiff >= 1.5f)
                {
                    if (flHeightDiff <= JUMP_HEIGHT)
                    {
#ifndef RELEASE_BUILD
                        char sz[64];
                        sprintf(sz, "OldPos z diff: %f", m_vHuntLocation.z-m_pMyEnt->o.z);
                        condebug(sz);
#endif
                        // Jump if close to pos and the pos is high
                        m_pMyEnt->jumpnext = true;
                    }
                    else
                        bToHigh = true;
                }
            }

            if (bToHigh)
            {
                m_pHuntTarget = NULL;
                m_vPrevHuntLocation = m_vHuntLocation;
                m_vHuntLocation = g_vecZero;
                m_fPrevHuntDist = 0.0f;
                m_iHuntDelay = lastmillis + 3500;
                return false;
            }
        }
    }

    return true;
}

void CBot::CheckWeaponSwitch()
{
    if(m_pMyEnt->nextweaponsel == NULL)  m_pMyEnt->weaponchanging = 0;
    if(!m_pMyEnt->weaponchanging) return;

    int timeprogress = lastmillis-m_pMyEnt->weaponchanging;
    if(timeprogress>weapon::weaponchangetime)
    {
       m_pMyEnt->prevweaponsel = m_pMyEnt->weaponsel;
       m_pMyEnt->weaponsel = m_pMyEnt->nextweaponsel;
       m_pMyEnt->weaponchanging = 0;
       m_iChangeWeaponDelay = 0;
       if(!m_pMyEnt->weaponsel->mag)
       {
          tryreload(m_pMyEnt);
       }
    }
}

bool CBot::InLineOfFire(playerent *d, float range, int gun)
{
    float dist = GetDistance(d->o);
    if (gun == GUN_GRENADE && d->o.dist(m_pMyEnt->enemy->o) < 12.0f) return true;
    if (dist > range) return false;
    return fabs(YawDiff(YawTo(d->o), m_pMyEnt->yaw)) < max(atan2f(2.0f, dist) / RAD, 3.0f);
}

void CBot::ShootEnemy()
{
    playerent *e = m_pMyEnt->enemy;
    if (!e || !IsVisible(e)) return;

    m_iSawEnemyTime = lastmillis;
    m_vLastSeen = e->o;

    vec enemypos = GetEnemyPos(e);
    AimToVec(enemypos);

    int gun = m_pMyEnt->weaponsel->type;
    float flDist = GetDistance(enemypos);
    if (gun == GUN_GRENADE) m_pMyEnt->targetpitch = WrapXAngle(m_pMyEnt->targetpitch + flDist * 0.4f);

    if (m_iShootDelay > lastmillis || !m_pMyEnt->mag[gun]) return;
    if (flDist < WeaponInfoTable[gun].flMinFireDistance || flDist > WeaponInfoTable[gun].flMaxFireDistance) return;

    float yawdiff = fabs(YawDiff(m_pMyEnt->targetyaw, m_pMyEnt->yaw)), pitchdiff = fabs(m_pMyEnt->targetpitch - m_pMyEnt->pitch);
    float allowed = max(atan2f(1.6f, flDist) / RAD, 2.0f);
    if (WeaponInfoTable[gun].eWeaponType == TYPE_MELEE) allowed = 40.0f;
    else if (WeaponInfoTable[gun].eWeaponType == TYPE_SNIPER) allowed = min(allowed, 4.0f);
    if (yawdiff > allowed || pitchdiff > allowed * 1.5f) return;
    if (gun == GUN_SNIPER && flDist > MINSCOPEDIST && (!m_pMyEnt->scoping || lastmillis - ((sniperrifle *)m_pMyEnt->weaponsel)->scoped_since < 350)) return;

    loopv(bots)
    {
        playerent *d = bots[i];
        if (d && d != m_pMyEnt && d->state == CS_ALIVE && isteam(d->team, m_pMyEnt->team) && InLineOfFire(d, flDist, gun)) return;
    }
    if (player1 != m_pMyEnt && player1->state == CS_ALIVE && isteam(player1->team, m_pMyEnt->team) && InLineOfFire(player1, flDist, gun)) return;

    m_pMyEnt->attacking = true;

    vec forward, right, up, dest;
    traceresult_s tr;
    AnglesToVectors(GetViewAngles(), forward, right, up);
    dest = m_pMyEnt->o;
    forward.mul(1000);
    dest.add(forward);
    TraceLine(m_pMyEnt->o, dest, m_pMyEnt, false, &tr);
    shoot(m_pMyEnt, tr.end);

    m_iShootDelay = lastmillis + GetShootDelay();
    if (WeaponInfoTable[gun].eWeaponType == TYPE_AUTO && (flDist > 30.0f || m_sSkillNr > 1))
    {
        if (++m_iBurst >= (flDist > 30.0f ? 5 : 8))
        {
            m_iBurst = 0;
            m_iShootDelay = lastmillis + RandomLong(220, 420);
        }
    }
    else m_iBurst = 0;
}

bool CBot::ChoosePreferredWeapon()
{
    return true;
}

int CBot::GetShootDelay()
{
    return m_pMyEnt->gunwait[m_pMyEnt->gunselect];
}

void CBot::CheckReload()
{
    weapon *w = m_pMyEnt->weaponsel;
    if (m_pMyEnt->weaponchanging || w->reloading) return;
    if (m_pMyEnt->enemy)
    {
        if (!m_pMyEnt->mag[w->type]) tryreload(m_pMyEnt);
        return;
    }
    if (lastmillis - m_iSawEnemyTime < 1000) return;
    int primary = m_pMyEnt->primary;
    if (w->type != primary && w->type != GUN_AKIMBO && (m_pMyEnt->mag[primary] || m_pMyEnt->ammo[primary]))
    {
        SelectGun(primary);
        return;
    }
    if (m_pMyEnt->ammo[w->type] && m_pMyEnt->mag[w->type] < magsize(w->type) * 0.7f) tryreload(m_pMyEnt);
}

void CBot::CheckScope()
{
    if (m_pMyEnt->weaponsel->type != GUN_SNIPER) return;
    sniperrifle *sniper = (sniperrifle *)m_pMyEnt->weaponsel;
    if (m_pMyEnt->enemy && GetDistance(m_pMyEnt->enemy->o) > MINSCOPEDIST) sniper->setscope(true);
    else if (m_pMyEnt->scoping && (m_pMyEnt->enemy || lastmillis - m_iSawEnemyTime > 700)) sniper->setscope(false);
}


void CBot::MainAI()
{
    m_pMyEnt->attacking = false;
#ifndef BOTCLIENT
    if (m_pMyEnt->weapons[GUN_GRENADE]->busy())
    {
        vec forward, right, up;
        AnglesToVectors(GetViewAngles(), forward, right, up);
        forward.mul(100).add(m_pMyEnt->o);
        shoot(m_pMyEnt, forward);
    }
#endif

    // Default bots will run forward
    m_pMyEnt->move = 1;

    // Default bots won't strafe
    m_pMyEnt->strafe = 0;

    // Whatever the bot is doing, check for needed crouch
    if(CheckCrouch()) m_pMyEnt->trycrouch = true;
    else m_pMyEnt->trycrouch = false;

    if (!BotManager.BotsShoot() && m_pMyEnt->enemy)
        m_pMyEnt->enemy = NULL; // Clear enemy when bots may not shoot

    if (m_bGoToDebugGoal) // For debugging the waypoint navigation
    {
        if (!HeadToGoal())
        {
            ResetWaypointVars();
            m_vGoal = g_vecZero;
        }
        else
            AddDebugText("Heading to debug goal...");
    }
    if (BotManager.BotsShoot() && FindEnemy()) // Combat
    {
        CheckReload();
        CheckScope();
        AddDebugText("has enemy");
        // Use best weapon
        ChoosePreferredWeapon();
        // Shoot at enemy
        ShootEnemy();

        if (m_eCurrentBotState != STATE_ENEMY && !m_bSeekPath)
        {
            m_vGoal = g_vecZero;
            ResetWaypointVars();
        }

        m_eCurrentBotState = STATE_ENEMY;
        if (!SeekGoal(true)) DoCombatNav();
        m_bKeepAim = false;
    }
    else if (Unstick()) CheckReload();
    else if (SeekGoal())
    {
        CheckReload();
        CheckScope();
    }
    else if (WaypointClass.m_iWaypointCount < 1 && CheckHunt() && HuntEnemy())
    {
        CheckReload();
        CheckScope();
        AddDebugText("Hunting to %s", m_pHuntTarget->name);
        m_eCurrentBotState = STATE_HUNT;
    }
    // Heading to an interesting entity(ammo, armour etc)
    else if (CheckItems())
    {
        CheckReload();
        AddDebugText("has ent");
        m_eCurrentBotState = STATE_ENT;
    }
    else if (m_classicsp && DoSPStuff()) // Home to goal, find/follow friends etc.
    {

        AddDebugText("SP stuff");
        m_eCurrentBotState = STATE_SP;
    }
    else // Normal navigation
    {
        CheckReload();
        if (m_eCurrentBotState != STATE_NORMAL)
        {
            m_vGoal = g_vecZero;
            ResetWaypointVars();
        }

        m_eCurrentBotState = STATE_NORMAL;
        bool bDoNormalNav = true;

        AddDebugText("normal nav");

        // Make sure the bot looks straight forward and not up or down
        m_pMyEnt->targetpitch = 0;

        // if it is time to look for a waypoint AND if there are waypoints in this
        // level...
        if (WaypointClass.m_iWaypointCount >= 1)
        {
            // check if we need to find a waypoint...
            if (CurrentWPIsValid() == false)
            {
                if (m_iLookForWaypointTime <= lastmillis)
                {
                    // find the nearest reachable waypoint
                    waypoint_s *pWP = GetNearestWaypoint(10.0f);

                    if (pWP && (pWP != m_pCurrentWaypoint))
                    {
                        SetCurrentWaypoint(pWP);
                        condebug("New nav wp");
                        bDoNormalNav = !HeadToWaypoint();
                        if (bDoNormalNav)
                            ResetWaypointVars();
                    }
                    else
                        ResetWaypointVars();

                    m_iLookForWaypointTime = lastmillis + 250;
                }
            }
            else
            {
                bDoNormalNav = !HeadToWaypoint();
                if (bDoNormalNav)
                    ResetWaypointVars();
                AddDebugText("Using wps for nav");
            }
        }

        // If nothing special, do regular (waypointless) navigation
        if(bDoNormalNav)
        {
            // Is the bot underwater?
            if (UnderWater(m_pMyEnt->o) && WaterNav())
            {
                // Bot is under water, navigation happens in WaterNav
            }
            // Time to check the environment?
            else if (m_iCheckEnvDelay < lastmillis)
            {
                if (m_vWaterGoal!=g_vecZero) m_vWaterGoal = g_vecZero;

                // Check for stuck and strafe
                if (UnderWater(m_pMyEnt->o) || !CheckStuck())
                {
                    // Only do this when the bot is underwater or when the bot isn't stuck

                    // Check field of view (FOV)
                    CheckFOV();
                }
            }

            // Check if the bot has to strafe
            CheckStrafe();

            m_pMyEnt->move = 1;
        }
    }
}

static vec flagpos(flaginfo &f)
{
    if (f.state == CTFF_STOLEN && f.actor) return f.actor->o;
    if (f.state == CTFF_INBASE && f.flagent) return vec(f.flagent->x, f.flagent->y, S(f.flagent->x, f.flagent->y)->floor + player1->eyeheight);
    return vec(f.pos.x, f.pos.y, f.pos.z + player1->eyeheight);
}

bool CBot::GetSeekPos(vec &o, bool &objective)
{
    objective = true;
    if ((m_ctf || m_htf) && clentstats.hasflags)
    {
        int team = team_base(m_pMyEnt->team);
        flaginfo &own = flaginfos[team], &other = flaginfos[team_opposite(team)];
        if (m_ctf)
        {
            if (other.state == CTFF_STOLEN && other.actor == m_pMyEnt)
            {
                o = own.flagent ? vec(own.flagent->x, own.flagent->y, S(own.flagent->x, own.flagent->y)->floor + m_pMyEnt->eyeheight) : flagpos(own);
                if (own.state == CTFF_INBASE || GetDistance(o) > 15.0f) return true;
            }
            if (own.state == CTFF_DROPPED) { o = flagpos(own); return true; }
            if (other.state == CTFF_DROPPED || (other.state == CTFF_INBASE && m_bAttacker)) { o = flagpos(other); return true; }
            if (own.state == CTFF_STOLEN && own.actor) { o = own.actor->o; return true; }
        }
        else
        {
            if (other.state == CTFF_DROPPED) { o = flagpos(other); return true; }
            if (own.state == CTFF_DROPPED || (own.state == CTFF_INBASE && m_bAttacker)) { o = flagpos(own); return true; }
            if (other.state == CTFF_STOLEN && other.actor) { o = other.actor->o; return true; }
        }
    }
    objective = false;
    playerent *best = NULL;
    float bestdist = 0;
    loopi(bots.length() + 1)
    {
        playerent *d = i < bots.length() ? bots[i] : player1;
        if (!d || d == m_pMyEnt || d->state != CS_ALIVE || isteam(d->team, m_pMyEnt->team)) continue;
        float dist = GetDistance(d->o);
        if (!best || dist < bestdist) { best = d; bestdist = dist; }
    }
    if (best) o = best->o;
    return best != NULL;
}

waypoint_s *CBot::GetAnyWaypoint(vec o, float range)
{
    waypoint_s *wp = GetNearestWaypoint(o, range);
#ifdef WP_FLOOD
    if (!wp) wp = GetNearestFloodWP(o, range);
#endif
    return wp;
}

bool CBot::Unstick()
{
    if (m_iUnstickTime > lastmillis)
    {
        m_pMyEnt->targetpitch = 0;
        MoveToward(m_vUnstick);
        return true;
    }
    int t = lastmillis - m_iUnstickCheck;
    if (t < 700) return false;
    bool stuck = t < 1000 && m_vUnstickPos.dist(m_pMyEnt->o) < 1.5f;
    m_vUnstickPos = m_pMyEnt->o;
    m_iUnstickCheck = lastmillis;
    if (!stuck) return false;
    int first = rnd(8);
    loopi(8)
    {
        float yaw = (first + i) * 45.0f;
        if (!DirIsFree(yaw, 4.0f)) continue;
        m_vUnstick = vec(sinf(yaw * RAD), -cosf(yaw * RAD), 0).mul(20.0f).add(m_pMyEnt->o);
        break;
    }
    m_iUnstickTime = lastmillis + RandomLong(300, 550);
    m_pMyEnt->jumpnext = true;
    return true;
}

bool CBot::SeekStuck()
{
    int t = lastmillis - m_iSeekStuckTime;
    if (t < 1500) return false;
    bool stuck = t < 2500 && m_vSeekPos.dist(m_pMyEnt->o) < 5.0f;
    m_vSeekPos = m_pMyEnt->o;
    m_iSeekStuckTime = lastmillis;
    if (!stuck) return false;
    if (m_pCurrentWaypoint)
    {
        vec c = m_pCurrentWaypoint->pNode->v_origin;
        loopi(MAX_MAP_GRIDS) loopj(MAX_MAP_GRIDS)
            for (TLinkedList<waypoint_s *>::node_s *p = m_WaypointList[i][j].GetFirst(); p; p = p->next)
                if (c.dist(p->Entry->pNode->v_origin) < 4.0f) p->Entry->iAvoidTime = lastmillis + 60000;
    }
    return true;
}

bool CBot::SeekGoal(bool fighting)
{
    if (WaypointClass.m_iWaypointCount < 1 || m_iSeekPause > lastmillis) return false;
    vec o;
    bool objective;
    if (!GetSeekPos(o, objective)) return false;
    if (fighting && !objective) return false;
    if (!objective && (m_pMyEnt->health < 35 || m_pMyEnt->mag[m_pMyEnt->primary] + m_pMyEnt->ammo[m_pMyEnt->primary] < 5) && m_iNoItemsTime < lastmillis)
    {
        if (m_bSeekPath) ResetWaypointVars();
        if (CheckItems())
        {
            m_eCurrentBotState = STATE_ENT;
            return true;
        }
        m_iNoItemsTime = lastmillis + 5000;
    }
    bool justlost = !fighting && m_iSawEnemyTime && lastmillis - m_iSawEnemyTime < 900;
    m_bKeepAim = fighting || justlost;
    if (justlost) AimToVec(m_vLastSeen);
    if (!fighting) m_eCurrentBotState = STATE_SP;
    if (GetDistance(o) < 12.0f && IsReachable(o) && CanWalk(m_pMyEnt->o, o))
    {
        ResetWaypointVars();
        if (!m_bKeepAim) AimToVec(o);
        MoveToward(o);
        CheckJump();
        return true;
    }
    if (SeekStuck())
    {
        ResetWaypointVars();
        m_iSeekPause = lastmillis + RandomLong(300, 700);
        return false;
    }
    if (!m_bSeekPath || !m_pCurrentGoalWaypoint || m_iSeekTime < lastmillis)
    {
        waypoint_s *from = CurrentWPIsValid() ? m_pCurrentWaypoint : GetAnyWaypoint(m_pMyEnt->o, 10.0f), *to = GetAnyWaypoint(o, 10.0f);
        if (!to) to = GetAnyWaypoint(o, 30.0f);
        if (!from || !to || from == to)
        {
            m_iSeekPause = lastmillis + 400;
            return false;
        }
        ResetWaypointVars();
        SetCurrentWaypoint(from);
        SetCurrentGoalWaypoint(to);
        m_vGoal = o;
        m_iSeekTime = lastmillis + RandomLong(3000, 4500);
        m_bSeekPath = true;
        if (!AStar()) { ResetMoveSpeed(); m_bSeekPath = false; return true; }
        while (!m_AStarNodeList.Empty())
        {
            waypoint_s *next = m_AStarNodeList.GetFirst()->Entry;
            vec n = next->pNode->v_origin;
            if (next != m_pCurrentWaypoint && (Get2DDistance(n) > m_pCurrentWaypoint->pNode->v_origin.dist(n) || !IsReachable(n) || !CanWalk(m_pMyEnt->o, n))) break;
            SetCurrentWaypoint(m_AStarNodeList.Pop());
        }
    }
    if (HeadToGoal()) return true;
    bool reached = ReachedGoalWP();
    ResetWaypointVars();
    m_iSeekPause = lastmillis + (reached ? 100 : 500);
    return false;
}

bool CBot::DirIsFree(float yaw, float dist)
{
    vec dir(sinf(yaw * RAD), -cosf(yaw * RAD), 0), from(m_pMyEnt->o), to(dir);
    from.z -= 1.5f;
    to.mul(dist).add(from);
    if (!::IsVisible(from, to)) return false;
    vec down(to);
    down.z -= 9.0f;
    return !::IsVisible(to, down);
}

void CBot::DoCombatNav()
{
    static const float ranges[MAX_WEAPONS][2] = { { 0, 2 }, { 5, 16 }, { 12, 45 }, { 3, 9 }, { 6, 20 }, { 22, 90 }, { 9, 38 }, { 10, 28 }, { 4, 15 } };
    playerent *e = m_pMyEnt->enemy;
    int gun = m_pMyEnt->weaponsel->type;
    float dist = Get2DDistance(e->o);

    if (WeaponInfoTable[gun].eWeaponType == TYPE_MELEE)
    {
        MoveToward(e->o);
        CheckJump();
        return;
    }

    bool blocked = m_iCombatNavTime > lastmillis && lastmillis - m_iCombatMoveTime > 200 && m_vCombatPos.dist(m_pMyEnt->o) < 0.8f && (m_iCombatMove || m_iCombatStrafe);
    if (lastmillis - m_iCombatMoveTime > 200)
    {
        m_vCombatPos = m_pMyEnt->o;
        m_iCombatMoveTime = lastmillis;
    }
    if (m_iCombatNavTime <= lastmillis || blocked)
    {
        m_iCombatMove = dist > ranges[gun][1] ? 1 : (dist < ranges[gun][0] ? -1 : (RandomLong(1, 100) <= 25 ? 1 : 0));
        if (blocked || !m_iCombatStrafe) m_iCombatStrafe = m_iCombatStrafe ? -m_iCombatStrafe : (RandomLong(0, 1) ? 1 : -1);
        else if (RandomLong(1, 100) <= 55) m_iCombatStrafe = -m_iCombatStrafe;
        if (gun == GUN_SNIPER && dist > MINSCOPEDIST) m_iCombatMove = m_iCombatStrafe = 0;
        else if (m_sSkillNr > 3 && RandomLong(0, 1)) m_iCombatStrafe = 0;

        float yaw = m_pMyEnt->yaw;
        if (m_iCombatStrafe && !DirIsFree(yaw - 90 * m_iCombatStrafe, 4.0f)) m_iCombatStrafe = DirIsFree(yaw + 90 * m_iCombatStrafe, 4.0f) ? -m_iCombatStrafe : 0;
        if (m_iCombatMove && !DirIsFree(m_iCombatMove > 0 ? yaw : yaw + 180, 4.0f)) m_iCombatMove = 0;
        m_iCombatNavTime = lastmillis + RandomLong(350, 850);
        if (m_sSkillNr < 2 && dist < 15.0f && RandomLong(1, 100) <= 12) m_pMyEnt->jumpnext = true;
    }
    m_pMyEnt->move = m_iCombatMove;
    m_pMyEnt->strafe = m_iCombatStrafe;
    if (m_iCombatMove > 0) CheckJump();
}

bool CBot::CheckStuck()
{
    if (m_iStuckCheckDelay + (CheckCrouch() ? 2000 : 0) >= lastmillis)
        return false;

    if ((m_vGoal!=g_vecZero) && (GetDistance(m_vGoal) < 2.0f))
        return false;

    bool IsStuck = false;

    vec CurPos = m_pMyEnt->o, PrevPos = m_vPrevOrigin;
    CurPos.z = PrevPos.z = 0;
    // Did the bot hardly move the last frame?
    if (GetDistance(CurPos, PrevPos) <= 0.1f)
    {
        if (m_bStuck)
        {
            if (m_iStuckTime < lastmillis)
                IsStuck = true;
        }
        else
        {
            m_bStuck = true;
            m_iStuckTime = lastmillis + 1000;
        }
    }
    else
    {
        m_bStuck = false;
        m_iStuckTime = 0;
    }

    if (IsStuck)
    {
#ifndef RELEASE_BUILD
        char msg[64];
        sprintf(msg, "stuck (%f)", GetDistance(m_vPrevOrigin));
        condebug(msg);
#endif

        m_bStuck = false;
        m_iStuckTime = 0;

        // Crap bot is stuck, lets just try some random things

        // Check if the bot can turn around
        vec src = GetViewAngles();
        src.x = 0;
        vec forward, right, up, dir, dest;
        traceresult_s tr;

        AnglesToVectors(src, forward, right, up);

        // Check the left side...
        dir = right;
        dest = m_pMyEnt->o;
        dir.mul(3);
        dest.sub(dir);

        TraceLine(m_pMyEnt->o, dest, m_pMyEnt, false, &tr);
        //debugbeam(m_pMyEnt->o, end);

        if (!tr.collided)
        {
            // Bot can turn left, do so
            m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw - 90);
            m_iStuckCheckDelay = m_iCheckEnvDelay = lastmillis + 500;
            return true;
        }

        // Check the right side...
        dir = right;
        dest = m_pMyEnt->o;
        dir.mul(3);
        dest.add(dir);

        TraceLine(m_pMyEnt->o, dest, m_pMyEnt, true, &tr);
        //debugbeam(m_pMyEnt->o, end);

        if (!tr.collided)
        {
            // Bot can turn right, do so
            m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw + 90);
            m_iStuckCheckDelay = m_iCheckEnvDelay = lastmillis + 500;
            return true;
        }

        // Check if bot can turn 180 degrees
        dir = forward;
        dest = m_pMyEnt->o;
        dir.mul(3);
        dest.add(dir);

        TraceLine(m_pMyEnt->o, dest, m_pMyEnt, true, &tr);
        //debugbeam(m_pMyEnt->o, end);

        if (!tr.collided)
        {
            // Bot can turn around, do so
            m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw + 180);
            m_iStuckCheckDelay = m_iCheckEnvDelay = lastmillis + 500;
            return true;
        }

        // Bleh bot couldn't turn, lets just randomly jump :|

        condebug("Randomly avoiding stuck...");
        if (RandomLong(0, 2) == 0)
            m_pMyEnt->jumpnext = true;
        else
            m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw + RandomLong(60, 160));
        return true;
    }

    return false;
}

// Check if a near wall is blocking and we can jump over it
bool CBot::CheckJump()
{
    bool bHasGoal = m_vGoal!=g_vecZero;
    float flGoalDist = (bHasGoal) ? GetDistance(m_vGoal) : 0.0f;

//    if ((bHasGoal) && (flGoalDist < 2.0f))
  //       return false; UNDONE?

    vec start = m_pMyEnt->o;
    float flTraceDist = 3.0f;

    if (bHasGoal && (flGoalDist < flTraceDist))
        flTraceDist = flGoalDist;

    // Something blocks at eye hight?
    if (!IsVisible(start, FORWARD, flTraceDist, false))
    {
        // Check if the bot can jump over it
        start.z += (JUMP_HEIGHT - 1.0f);
        if (IsVisible(start) && !IsVisible(start, FORWARD, flTraceDist, false))
        {
            // Jump
            debugnav("High wall");
            m_pMyEnt->jumpnext = true;
            return true;
        }
    }
    else
    {
        // Check if something is blocking at feet height, so the bot can jump over it
        start.z -= 1.7f;

        // Trace was blocked?
        if (!IsVisible(start, FORWARD, flTraceDist, false))
        {
            //debugbeam(start, end);

            // Jump
            debugnav("Low wall");
            m_pMyEnt->jumpnext = true;
            return true;
        }
    }
    return false; // Bot didn't had to jump(or couldn't)
}

bool CBot::CheckCrouch()
{
    bool bHasGoal = m_vGoal!=g_vecZero;
    float flGoalDist = (bHasGoal) ? GetDistance(m_vGoal) : 0.0f;

    vec start = m_pMyEnt->o;
    vec crouch = vec(0, 0, 2.0f);
    float flTraceDist = 3.0f;

    if (bHasGoal && (flGoalDist < flTraceDist))
       flTraceDist = flGoalDist;

    if (!IsVisible(vec(start).add(crouch), FORWARD, flTraceDist, false) && IsVisible(vec(start).sub(crouch), FORWARD, flTraceDist, false)) return true;
    return false;
}

bool CBot::CheckStrafe()
{
    if (m_iStrafeTime >= lastmillis)
    {
        SetMoveDir(m_iMoveDir, true);
        return true;
    }

    if (m_iStrafeCheckDelay >= lastmillis)
        return false;

    // Check for near walls
    traceresult_s tr;
    vec from = m_pMyEnt->o, to, forward, right, up, dir;
    float flLeftDist = -1.0f, flRightDist = -1.0f;
    bool bStrafe = false;
    int iStrafeDir = DIR_NONE;

    AnglesToVectors(GetViewAngles(), forward, right, up);

    // Check for a near left wall
    to = from;
    dir = right;
    dir.mul(3.0f);
    to.sub(dir);
    TraceLine(from, to, m_pMyEnt, false, &tr);
    if (tr.collided)
        flLeftDist = GetDistance(from, tr.end);
    //debugbeam(m_pMyEnt->o, to);

    // Check for a near right wall
    to = from;
    dir = right;
    dir.mul(3.0f);
    to.add(dir);
    TraceLine(from, to, m_pMyEnt, false, &tr);
    if (tr.collided)
        flRightDist = GetDistance(from, tr.end);
    //debugbeam(m_pMyEnt->o, to);

    if ((flLeftDist == -1.0f) && (flRightDist == -1.0f))
    {
        dir = right;
        dir.mul(m_pMyEnt->radius);

        // Check left
        from = m_pMyEnt->o;
        from.sub(dir);
        if (IsVisible(from, FORWARD, 3.0f, false, &flLeftDist))
            flLeftDist = -1.0f;

        // Check right
        from = m_pMyEnt->o;
        from.add(dir);
        if (IsVisible(from, FORWARD, 3.0f, false, &flRightDist))
            flRightDist = -1.0f;
    }

    if ((flLeftDist != -1.0f) && (flRightDist != -1.0f))
    {
        if (flLeftDist < flRightDist)
        {
            // Strafe right
            bStrafe = true;
            iStrafeDir = RIGHT;
        }
        else if (flRightDist < flLeftDist)
        {
            // Strafe left
            bStrafe = true;
            iStrafeDir = LEFT;
        }
        else
        {
            // Randomly choose a strafe direction
            bStrafe = true;
            if (RandomLong(0, 1))
                iStrafeDir = LEFT;
            else
                iStrafeDir = RIGHT;
        }
    }
    else if (flLeftDist != -1.0f)
    {
        // Strafe right
        bStrafe = true;
        iStrafeDir = RIGHT;
    }
    else if (flRightDist != -1.0f)
    {
        // Strafe left
        bStrafe = true;
        iStrafeDir = LEFT;
    }

    if (bStrafe)
    {
        SetMoveDir(iStrafeDir, true);
        m_iMoveDir = iStrafeDir;
        m_iStrafeTime = lastmillis + RandomLong(75, 150);
    }

    return bStrafe;
}

void CBot::CheckFOV()
{
    m_iCheckEnvDelay = lastmillis + RandomLong(125, 250);
    vec MyAngles = GetViewAngles();
    vec src, forward, right, up, dest, best(0, 0, 0);
    vec origin = m_pMyEnt->o;
    float flDist, flFurthestDist = 0;
    bool WallLeft = false;
    traceresult_s tr;

    //origin.z -= 1.5; // Slightly under eye level

    // Scan 90 degrees FOV
    for(int angle=-45;angle<=45;angle+=5)
    {
        src = MyAngles;
        src.y = WrapYZAngle(src.y + angle);

        AnglesToVectors(src, forward, right, up);

        dest = origin;
        forward.mul(40);
        dest.add(forward);

        TraceLine(origin, dest, m_pMyEnt, false, &tr);

        //debugbeam(origin, end);
        flDist = GetDistance(tr.end);

        if (flFurthestDist < flDist)
        {
            flFurthestDist = flDist;
            best = tr.end;
        }
    }

    if (best.x && best.y && best.z)
    {
        AimToVec(best);
        // Update MyAngles, since their (going to be) change(d)
        MyAngles.x = m_pMyEnt->targetpitch;
        MyAngles.y = m_pMyEnt->targetyaw;
    }

    float flNearestHitDist = GetDistance(best);

    if (!UnderWater(m_pMyEnt->o) && m_pMyEnt->onfloor)
    {
        // Check if a near wall is blocking and we can jump over it
        if (flNearestHitDist < 4)
        {
            // Check if the bot can jump over it
            src = MyAngles;
            src.x = 0;

            AnglesToVectors(src, forward, right, up);

            vec start = origin;
            start.z += 2.0f;
            dest = start;
            forward.mul(6);
            dest.add(forward);

            TraceLine(start, dest, m_pMyEnt, false, &tr);
            //debugbeam(start, end);

            if (!tr.collided)
            {
                // Jump
                debugnav("High wall");
                m_pMyEnt->jumpnext = true;
                m_iStrafeCheckDelay = lastmillis + RandomLong(250, 500);
                return;
            }
        }
        else
        {
            // Check if something is blocking below us, so the bot can jump over it
            src = MyAngles;
            src.x = 0;

            AnglesToVectors(src, forward, right, up);

            vec start = origin;
            start.z -= 1.7f;
            dest = start;
            forward.mul(4);
            dest.add(forward);

            TraceLine(start, dest, m_pMyEnt, false, &tr);

            // Trace was blocked?
            if (tr.collided)
            {
                //debugbeam(start, end);

                // Jump
                debugnav("Low wall");
                m_pMyEnt->jumpnext = true;
                m_iStrafeCheckDelay = lastmillis + RandomLong(250, 500);
                return;
            }
        }

        // Check if the bot is going to fall...
        src = MyAngles;
        src.x = 0.0f;
        AnglesToVectors(src, forward, right, up);

        dest = origin;
        forward.mul(3.0f);
        dest.add(forward);

        TraceLine(origin, dest, m_pMyEnt, false, &tr);

        int cx = int(tr.end.x), cy = int(tr.end.y);
        short CubesInWater=0;
        for(int x=cx-1;x<=(cx+1);x++)
        {
            for(int y=cy-1;y<=(cy+1);y++)
            {
                if (OUTBORD(x, y)) continue;
                //sqr *s = S(fast_f2nat(x), fast_f2nat(y));
                //if (!SOLID(s))
                {
                    vec from(x, y, m_pMyEnt->o.z);
                    dest = from;
                    dest.z -= 6.0f;
                    TraceLine(from, dest, m_pMyEnt, false, &tr);
                    bool turn = false;
                    if (UnderWater(tr.end)) CubesInWater++;
                    if (CubesInWater > 2) turn = true; // Always avoid water
                    if (!tr.collided && RandomLong(0, 1))
                        turn = true; // Randomly avoid a fall

                    if (turn)
                    {
                        m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw + 180);
                        m_iCheckEnvDelay = m_iStrafeCheckDelay = lastmillis + RandomLong(750, 1500);
                        debugnav("Water or a fall in front");
                        return;
                    }
                }
            }
        }
    }

    // Is the bot about to head a corner?
    if (flNearestHitDist <= 4.0f)
    {
        src = MyAngles;
        src.y = WrapYZAngle(src.y - 45.0f);
        AnglesToVectors(src, forward, right, up);

        dest = origin;
        forward.mul(4.0f);
        dest.add(forward);

        TraceLine(origin, dest, m_pMyEnt, false, &tr);

        WallLeft = (tr.collided);

        src = MyAngles;
        src.y += WrapYZAngle(src.y + 45.0f);
        AnglesToVectors(src, forward, right, up);

        dest = origin;
        forward.mul(4.0f);
        dest.add(forward);

        TraceLine(origin, dest, m_pMyEnt, false, &tr);

        if (WallLeft && tr.collided)
        {
            // We're about to hit a corner, turn away
            debugnav("Corner");
            m_pMyEnt->targetyaw = WrapYZAngle(m_pMyEnt->yaw + RandomFloat(160.0f, 200.0f));
            m_iCheckEnvDelay = m_iStrafeCheckDelay = lastmillis + RandomLong(750, 1500);
            return;
        }
    }
}

// Called when bot is underwater
bool CBot::WaterNav()
{
    const int iSearchRange = 4;

    if (m_vWaterGoal==g_vecZero)
    {
        AddDebugText("WaterNav");
        // Find the nearest and reachable cube which isn't underwater

        int cx = int(m_pMyEnt->o.x);
        int cy = int(m_pMyEnt->o.y);
        float flNearestDist = 9999.0f, flDist;

        if (OUTBORD(cx, cy)) return false;

        // Check all cubes in range...
        for (int x=(cx-iSearchRange);x<=(cx+iSearchRange);x++)
        {
            for (int y=(cy-iSearchRange);y<=(cy+iSearchRange);y++)
            {
                sqr *s = S(x, y);

                if (SOLID(s)) continue;
                if ((x==cx) && (y==cy)) continue;

                vec v(x, y, GetCubeFloor(x, y));

                if (UnderWater(v)) continue; // Skip, cube is underwater

                if (waterlevel < (v.z - 2.0f)) continue; // Cube is too high

                // Check if the bot 'can fit' on the cube(no near obstacles)
                bool small_ = false;

                for (int a=(x-2);a<=(x+2);a++)
                {
                    if (small_) break;
                    for (int b=(y-2);b<=(y+2);b++)
                    {
                        if ((x==a) && (y==b)) continue;
                        vec v2(a, b, GetCubeFloor(a, b));
                        if (v.z < (v2.z-1-JUMP_HEIGHT))
                        {
                            small_=true;
                            break;
                        }

                        if ((a >= (x-1)) && (a <= (x+1)) && (b >= (y-1)) && (b <= (y+1)))
                        {
                            if ((v2.z) < (v.z-2.0f))
                            {
                                small_ = true;
                                break;
                            }
                        }

                        traceresult_s tr;
                        TraceLine(v, v2, NULL, false, &tr);
                        if (tr.collided)
                        {
                            small_=true;
                            break;
                        }
                    }
                    if (small_) break;
                }
                if (small_)
                {
                    debugbeam(m_pMyEnt->o, v);
                    continue;
                }

                // Okay, cube is valid.
                flDist = GetDistance(v);
                if (flDist < flNearestDist)
                {
                    flNearestDist = flDist;
                    m_vWaterGoal = v;
                }
            }
        }
    }

    if (m_vWaterGoal!=g_vecZero)
    {
        AddDebugText("WaterNav");
        //debugbeam(m_pMyEnt->o, m_vWaterGoal);
        vec aim = m_vWaterGoal;
        aim.z += 1.5f; // Aim a bit further up
        AimToVec(aim);
        if ((RandomLong(1, 100) <= 15) && (Get2DDistance(m_vWaterGoal) <= 7.0f))
            m_pMyEnt->jumpnext = true;
        return true;
    }

    return false;
}

bool CBot::CheckItems()
{
    if (!m_pCurrentGoalWaypoint && !CheckJump() && CheckStuck())
    {
        // Don't check for ents a while when stuck
        m_iCheckEntsDelay = lastmillis + RandomLong(1000, 2000);
        return false;
    }

    if (m_vGoal==g_vecZero)
        m_pTargetEnt = NULL;

    if (!m_pTargetEnt)
    {
        if (m_iCheckEntsDelay > lastmillis)
            return false;
        else
        {
            m_pTargetEnt = SearchForEnts(!m_classicsp);
            m_iCheckEntsDelay = lastmillis + RandomLong(2500, 5000);
        }
    }

    if (m_pTargetEnt)
    {
        if (HeadToTargetEnt())
            return true;
    }

    if (m_eCurrentBotState == STATE_ENT)
    {
        ResetWaypointVars();
        m_vGoal = g_vecZero;
        m_pTargetEnt = NULL;
    }

    return false;
}

bool CBot::InUnreachableList(entity *e)
{
    TLinkedList<unreachable_ent_s *>::node_s *p = m_UnreachableEnts.GetFirst();
    while(p)
    {
        if (p->Entry->ent == e) return true;
        p = p->next;
    }
    return false;
}

bool CBot::IsReachable(vec to, float flMaxHeight)
{
    vec from = m_pMyEnt->o;
    traceresult_s tr;
    float curr_height, last_height;

    float distance = GetDistance(from, to);

    // is the destination close enough?
    //if (distance < REACHABLE_RANGE)
    {
        if (IsVisible(to))
        {
            // Look if bot can 'fit trough'
            vec src = from, forward, right, up;
            AnglesToVectors(GetViewAngles(), forward, right, up);

            // Trace from 1 cube to the left
            vec temp = right;
            temp.mul(1.0f);
            src.sub(temp);
            if (!::IsVisible(src, to)) return false;

            // Trace from 1 cube to the right
            src.add(temp);
            if (!::IsVisible(src, to)) return false;

            if (UnderWater(from) && UnderWater(to))
            {
                // No need to worry about heights in water
                return true;
            }
/*
            if (to.z > (from.z + JUMP_HEIGHT))
            {
                vec v_new_src = to;
                vec v_new_dest = to;

                v_new_dest.z = v_new_dest.z - (JUMP_HEIGHT + 1.0f);

                // check if we didn't hit anything, if so then it's in mid-air
                if (::IsVisible(v_new_src, v_new_dest, NULL))
                {
                    condebug("to is in midair");
                    debugbeam(from, to);
                    return false;  // can't reach this one
                }
            }
*/

            // check if distance to ground increases more than jump height
            // at points between from and to...

            vec v_temp = to;
            v_temp.sub(from);
            vec v_direction = Normalize(v_temp);  // 1 unit long
            vec v_check = from;
            vec v_down = from;

            v_down.z = v_down.z - 100.0f;  // straight down

            TraceLine(v_check, v_down, NULL, false, &tr);

              // height from ground
            last_height = GetDistance(v_check, tr.end);

            distance = GetDistance(to, v_check);  // distance from goal

            while (distance > 2.0f)
            {
                // move 2 units closer to the goal
                v_temp = v_direction;
                v_temp.mul(2.0f);
                v_check.add(v_temp);

                v_down = v_check;
                v_down.z = v_down.z - 100.0f;

                TraceLine(v_check, v_down, NULL, false, &tr);

                curr_height = GetDistance(v_check, tr.end);

                // is the difference in the last height and the current height
                // higher that the jump height?
                if ((last_height - curr_height) >= flMaxHeight)
                {
                    // can't get there from here...
                    //condebug("traces failed to to");
                    debugbeam(from, to);
                    return false;
                }

                last_height = curr_height;

                distance = GetDistance(to, v_check);  // distance from goal
            }

            return true;
        }
    }

    return false;
}

void CBot::HearSound(int n, vec *o)
{
    // Has the bot already an enemy?
    if (m_pMyEnt->enemy) return;


    //fixmebot
    // Is the sound not interesting?
    if(n == S_DIE1 || n == S_DIE2) return;

    int soundvol = m_pBotSkill->iMaxHearVolume -
                       (int)(GetDistance(*o)*3*m_pBotSkill->iMaxHearVolume/255);

    if (soundvol == 0) return;

    // Look who made the sound(check for the nearest enemy)
    float flDist, flNearestDist = 3.0f; // Range of 3 units
    playerent *pNearest = NULL;

        // Check all bots first
        loopv(bots)
        {
            playerent *d = bots[i];

            if (d == m_pMyEnt || !d || (d->state != CS_ALIVE) ||
                isteam(m_pMyEnt->team, d->team))
                continue;

            flDist = GetDistance(*o, d->o);
            if ((flDist < flNearestDist) && IsVisible(d))
            {
                pNearest = d;
                flNearestDist = flDist;
            }
        }

        // Check local player
        if (player1 && player1 != m_pMyEnt && (player1->state == CS_ALIVE) &&
            !isteam(m_pMyEnt->team, player1->team))
        {
            flDist = GetDistance(*o, player1->o);
            if ((flDist < flNearestDist) && IsVisible(player1))
            {
                pNearest = player1;
                flNearestDist = flDist;
            }
        }

    if (pNearest)
    {
        if (m_pMyEnt->enemy != pNearest)
            m_iShootDelay = lastmillis + GetShootDelay(); // Add shoot delay when new enemy found

        m_pMyEnt->enemy = pNearest;
    }
}

bool CBot::IsInFOV(const vec &o)
{
    return fabs(YawDiff(YawTo(o), m_pMyEnt->yaw)) <= m_pBotSkill->iFov / 2.0f;
}
// Code of CBot - End
