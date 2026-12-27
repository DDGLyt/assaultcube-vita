#include "cube.h"
#include <psp2/apputil.h>
#include <psp2/common_dialog.h>
#include <psp2/ime_dialog.h>
#include <psp2/system_param.h>

static SceWChar16 imetitle[SCE_IME_DIALOG_MAX_TITLE_LENGTH], imeinitial[MAXSTRLEN + 1], imetext[MAXSTRLEN + 1];
static bool active = false;
static void (*donefunc)(const char *) = NULL;

bool vita_imeactive() { return active; }

static void widen(SceWChar16 *d, const char *s, int size)
{
    int n = 0;
    for(; *s && n < size - 1; s++)
    {
        if(*s == '\f') { if(s[1]) s++; continue; }
        if((uchar)*s >= 32) d[n++] = (uchar)*s;
    }
    d[n] = 0;
}

static void narrow(char *d, const SceWChar16 *s, int size)
{
    static const char latin[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    int n = 0;
    for(; *s && n < size - 1; s++)
    {
        int c = *s;
        if(c >= 0xC0 && c <= 0xFF) c = latin[c - 0xC0];
        else if(c == 0x2018 || c == 0x2019) c = '\'';
        else if(c == 0x201C || c == 0x201D) c = '"';
        if(c >= 32 && c < 127) d[n++] = c;
    }
    d[n] = '\0';
}

bool vita_imeopen(const char *title, const char *text, int maxlen, bool password, void (*done)(const char *))
{
    static bool configured = false;
    if(active) return false;
    if(!configured)
    {
        configured = true;
        int lang = SCE_SYSTEM_PARAM_LANG_ENGLISH_US, enter = SCE_SYSTEM_PARAM_ENTER_BUTTON_CROSS;
        sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &lang);
        sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_ENTER_BUTTON, &enter);
        SceCommonDialogConfigParam c;
        sceCommonDialogConfigParamInit(&c);
        c.language = (SceSystemParamLang)lang;
        c.enterButtonAssign = (SceSystemParamEnterButtonAssign)enter;
        int r = sceCommonDialogSetConfigParam(&c);
        if(r < 0) clientlogf("teclado: SetConfigParam 0x%08X", r);
    }
    widen(imetitle, title, SCE_IME_DIALOG_MAX_TITLE_LENGTH);
    widen(imeinitial, text, MAXSTRLEN);
    memset(imetext, 0, sizeof(imetext));

    SceImeDialogParam p;
    sceImeDialogParamInit(&p);
    p.supportedLanguages = 0x0001FFFF;
    p.languagesForced = SCE_FALSE;
    p.type = SCE_IME_TYPE_DEFAULT;
    p.option = SCE_IME_OPTION_NO_AUTO_CAPITALIZATION | SCE_IME_OPTION_NO_ASSISTANCE;
    p.dialogMode = SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL;
    p.textBoxMode = password ? SCE_IME_DIALOG_TEXTBOX_MODE_PASSWORD : SCE_IME_DIALOG_TEXTBOX_MODE_WITH_CLEAR;
    p.title = imetitle;
    p.maxTextLength = clamp(maxlen, 1, MAXSTRLEN - 1);
    p.initialText = imeinitial;
    p.inputTextBuffer = imetext;
    int r = sceImeDialogInit(&p);
    if(r < 0)
    {
        conoutf("\f3could not open the keyboard (0x%08X)", r);
        return false;
    }
    donefunc = done;
    active = true;
    vita_releaseinput();
    return true;
}

void vita_imeupdate()
{
    if(!active || sceImeDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED) return;
    SceImeDialogResult res;
    memset(&res, 0, sizeof(res));
    int r = sceImeDialogGetResult(&res);
    bool ok = r >= 0 && res.result == SCE_COMMON_DIALOG_RESULT_OK && res.button == SCE_IME_DIALOG_BUTTON_ENTER;
    sceImeDialogTerm();
    active = false;
    string text;
    narrow(text, imetext, MAXSTRLEN);
    donefunc(ok ? text : NULL);
}
