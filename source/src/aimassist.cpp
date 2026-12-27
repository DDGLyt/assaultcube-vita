// aimassist.cpp: pulls the view towards enemies, for touch and stick aiming

#include "cube.h"

VARP(aimassist, 0, 1, 2);

static bool aimvisible(const vec &target)
{
    vec hit = target;
    intersectgeometry(camera1->o, hit);
    return hit.dist(target) < 1;
}

static float angledelta(float a)
{
    while(a > 180) a -= 360;
    while(a < -180) a += 360;
    return a;
}

static playerent *aimtarget(float cone, float &dyaw, float &dpitch, float &size)
{
    playerent *best = NULL;
    float bestdist = 1e6f;
    loopv(players)
    {
        playerent *p = players[i];
        if(!p || p == player1 || p->state != CS_ALIVE || isteam(p->team, player1->team)) continue;
        vec chest = p->o, d;
        chest.z -= p->eyeheight * 0.25f;
        d = chest;
        d.sub(camera1->o);
        float dist = d.magnitude();
        if(dist < 2 || dist > 256) continue;
        float flat = sqrtf(d.x * d.x + d.y * d.y);
        float yaw = angledelta(atan2f(d.x, -d.y) / RAD - player1->yaw), pitch = atan2f(d.z, flat) / RAD - player1->pitch;
        float half = atan2f(p->radius, dist) / RAD, off = sqrtf(yaw * yaw + pitch * pitch);
        if(off > max(cone, half * 1.5f) || off >= bestdist || (!aimvisible(chest) && !aimvisible(p->o))) continue;
        best = p;
        bestdist = off;
        dyaw = yaw;
        dpitch = pitch;
        size = half;
    }
    return best;
}

float updateaimassist(int elapsed, bool aiming, float inputx, float inputy) // returns the scale for the player's own aiming
{
    if(!aimassist || editmode || ispaused || intermission || player1->state != CS_ALIVE || !player1->weaponsel) return 1;
    int gun = player1->weaponsel->type;
    if(gun == GUN_GRENADE) return 1;
    bool strong = aimassist > 1, scoped = gun == GUN_SNIPER && ((sniperrifle *)player1->weaponsel)->scoped;
    float zoom = scoped ? 0.4f : 1.0f, cone = (strong ? 11.0f : 7.0f) * zoom, yaw = 0, pitch = 0, size = 0;
    if(!aimtarget(cone, yaw, pitch, size)) return 1;
    float off = sqrtf(yaw * yaw + pitch * pitch), secs = elapsed / 1000.0f;
    bool moving = player1->move || player1->strafe, away = inputx * yaw - inputy * pitch < 0;
    if((aiming || player1->attacking || moving) && !away && off > size * 0.4f)
    {
        float pull = (strong ? 9.0f : 5.0f) * secs, limit = (strong ? 110.0f : 55.0f) * zoom * secs;
        if(!aiming && !player1->attacking) { pull *= 0.4f; limit *= 0.4f; }
        float step = min(off * min(pull, 1.0f), limit) / off;
        player1->yaw += yaw * step;
        player1->pitch += pitch * step;
        fixcamerarange(player1);
    }
    return off < size * 1.5f + 1 ? (strong ? 0.45f : 0.65f) : 1;
}
