#include "cube.h"
#include <psp2/touch.h>

VARP(touchaim, 0, 1, 1);
VARP(touchsensitivity, 10, 100, 400);

static const float DEGREES = 0.12f; // per touch panel unit (1920 units across the screen)

static bool touching = false;
bool vita_touching() { return touchaim && touching; }

bool vita_touchaim(const SceTouchData &t, int elapsed, float &yaw, float &pitch)
{
    static SceTouchReport last[SCE_TOUCH_MAX_REPORT];
    static int numlast = 0;
    int dx = 0, dy = 0, num = min(int(t.reportNum), int(SCE_TOUCH_MAX_REPORT));
    loopi(num) loopj(numlast) if(last[j].id == t.report[i].id)
    {
        dx += t.report[i].x - last[j].x;
        dy += t.report[i].y - last[j].y;
    }
    loopi(num) last[i] = t.report[i];
    numlast = num;
    touching = num > 0;
    if(!touchaim || (!dx && !dy)) return false;
    float speed = sqrtf(float(dx * dx + dy * dy)) / max(elapsed, 1), gain = 0.6f + min(speed / 3.0f, 1.0f);
    float scale = DEGREES * gain * touchsensitivity / 100.0f;
    yaw = dx * scale;
    pitch = dy * scale;
    return true;
}
