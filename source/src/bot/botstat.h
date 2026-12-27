#ifdef BOTSTAT
int botstatdamage = 0, botstathits = 0;

static void botstat()
{
    static int alive = 0, seen = 0, engaged = 0, idle = 0, freems = 0, snaps = 0, sights = 0, sightms = 0, sightstart = 0, lastseen = 0, lastshots = 0, winstart = 0, lastprint = 0, aimn = 0;
    static float dist = 0, turned = 0, lastyaw = 0, aimsum = 0;
    static vec lastpos(0, 0, 0), winpos(0, 0, 0);
    int shots = 0;
    loopi(NUMGUNS) shots += player1->pstatshots[i];
    if(player1->state == CS_ALIVE)
    {
        playerent *e = NULL;
        loopv(players)
        {
            playerent *d = players[i];
            if(!d || d->state != CS_ALIVE || isteam(d->team, player1->team)) continue;
            vec chest(d->o);
            chest.z -= 1.5f;
            if(!IsVisible(player1->o, d->o) && !IsVisible(player1->o, chest)) continue;
            if(!e || player1->o.dist(d->o) < player1->o.dist(e->o)) e = d;
        }
        float dy = fabs(WrapYZAngle(player1->yaw - lastyaw + 180) - 180), step = player1->o.dist(lastpos);
        alive += curtime;
        if(step < 5) dist += step;
        if(dy > 25) snaps++;
        if(e)
        {
            seen += curtime;
            if(lastmillis - lastseen > 1500) sightstart = lastmillis;
            lastseen = lastmillis;
            if(sightstart && shots != lastshots) { sights++; sightms += lastmillis - sightstart; sightstart = 0; }
            float want = WrapYZAngle(-atan2f(e->o.x - player1->o.x, e->o.y - player1->o.y) / RAD + 180);
            aimsum += fabs(WrapYZAngle(player1->yaw - want + 180) - 180);
            aimn++;
        }
        else { freems += curtime; turned += dy; }
        if(((CACBot *)((botent *)player1)->pBot) && ((botent *)player1)->enemy) engaged += curtime;
        if(lastmillis - winstart > 500)
        {
            if(lastmillis - winstart < 700 && player1->o.dist(winpos) < 1.5f && !e)
            {
                idle += lastmillis - winstart;
                CBot *b = ((botent *)player1)->pBot;
                printf("IDLE %d %d %.1f state=%d wp=%d goal=%d path=%d list=%d move=%d strafe=%d pause=%d yaw=%.0f crouch=%d vel=%.1f wpd=%.1f\n", int(player1->o.x), int(player1->o.y), player1->o.z, b->m_eCurrentBotState, b->m_pCurrentWaypoint != NULL, b->m_pCurrentGoalWaypoint != NULL, b->m_bSeekPath, b->m_AStarNodeList.NodeCount(), player1->move, player1->strafe, b->m_iSeekPause - lastmillis, player1->yaw, player1->crouching, player1->vel.magnitude(), b->m_pCurrentWaypoint ? player1->o.dist(b->m_pCurrentWaypoint->pNode->v_origin) : -1.0f);
            }
            winstart = lastmillis;
            winpos = player1->o;
        }
    }
    else lastseen = sightstart = 0;
    lastyaw = player1->yaw;
    lastpos = player1->o;
    lastshots = shots;
    if(totalmillis - lastprint > 2000)
    {
        lastprint = totalmillis;
        printf("STAT alive=%d seen=%d engaged=%d idle=%d free=%d snaps=%d dist=%.0f turned=%.0f shots=%d hits=%d damage=%d sights=%d sightms=%d aim=%.0f aimn=%d frags=%d deaths=%d flags=%d team=%d\n",
            alive, seen, engaged, idle, freems, snaps, dist, turned, shots, botstathits, botstatdamage, sights, sightms, aimsum, aimn, player1->frags, player1->deaths, player1->flagscore, player1->team);
        fflush(stdout);
    }
}
#endif
