#include <genesis.h>
#include "cheat.h"
#include "mus.h"
#include "stage.h"

bool cheatInfLives, cheatPending;
u8 cheatStage, cheatPower;

static u8 seq;
static const u16 konamiCode[10] = {
    BUTTON_UP, BUTTON_UP, BUTTON_DOWN, BUTTON_DOWN, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_LEFT, BUTTON_RIGHT, BUTTON_B, BUTTON_A };

void CHEAT_poll(u16 joy, u16 prev)
{
    const u16 p = joy & ~prev & (BUTTON_UP | BUTTON_DOWN | BUTTON_LEFT | BUTTON_RIGHT | BUTTON_A | BUTTON_B | BUTTON_C);
    if (!p) return;
    if (p == konamiCode[seq])
    {
        if (++seq == 10) { seq = 0; cheatPending = TRUE; SFX_play(SFX_POWER); }
    }
    else seq = (p == BUTTON_UP) ? 1 : 0;
}

void CHEAT_apply(PlayerState* p)
{
    if (!cheatPower || demoHud) return;                              // la démo d'attract reste celle de la PC Engine
    p->speedLvl = 0x12;                                              // vitesse maximale (stage.c : +2 par cloche bleue, plafond 0x12)
    p->flags = PW_OPT1 | PW_OPT2 | PW_BARRIER | ((cheatPower == 2) ? PW_FAN : PW_TWIN);
    p->barrier = 10;                                                 // cloche rouge : 10 coups
}

static void drawLine(u8 sel)
{
    static const char* const powerTxt[3] = { "OFF  ", "TWIN ", "3-WAY" };
    char t[8];
    VDP_drawText(sel == 0 ? ">" : " ", 3, 9);  VDP_drawText("INFINITE LIVES", 5, 9);  VDP_drawText(cheatInfLives ? "ON " : "OFF", 22, 9);
    VDP_drawText(sel == 1 ? ">" : " ", 3, 11); VDP_drawText("STAGE SELECT", 5, 11);
    sprintf(t, "%d", cheatStage); VDP_drawText(t, 22, 11);
    VDP_drawText(sel == 2 ? ">" : " ", 3, 13); VDP_drawText("POWER UPS MAX", 5, 13);  VDP_drawText(powerTxt[cheatPower], 22, 13);
}

void CHEAT_screen(void)
{
    u16 prev = JOY_readJoypad(JOY_1);
    u8 sel = 0;
    SPR_reset(); SPR_update();
    VDP_clearPlane(BG_A, TRUE); VDP_clearPlane(BG_B, TRUE); VDP_clearPlane(WINDOW, TRUE);
    VDP_setWindowVPos(FALSE, 0);
    VDP_setHorizontalScroll(BG_A, 0); VDP_setVerticalScroll(BG_A, 0); VDP_setHorizontalScroll(BG_B, 0); VDP_setVerticalScroll(BG_B, 0);
    PAL_setColors(0, palette_black, 64, CPU);
    VDP_setBackgroundColor(0);
    VDP_setTextPlane(BG_A); VDP_setTextPalette(PAL1);
    if (!cheatStage) cheatStage = 1;
    VDP_drawText("KONAMI CODE", 10, 5);
    VDP_drawText("PUSH START BUTTON", 7, 19);
    drawLine(sel);
    SYS_doVBlankProcess();
    PAL_setColor(17, 0x0888); PAL_setColor(31, 0x0EEE);
    for (;;)
    {
        const u16 joy = JOY_readJoypad(JOY_1), p = joy & ~prev;
        const bool up = (p & (BUTTON_RIGHT | BUTTON_A | BUTTON_B | BUTTON_C)) != 0, down = (p & BUTTON_LEFT) != 0;
        if (p & BUTTON_START) break;
        if ((p & BUTTON_UP) && sel > 0) { sel--; SFX_play(SFX_CURSOR); }
        if ((p & BUTTON_DOWN) && sel < 2) { sel++; SFX_play(SFX_CURSOR); }
        if (up || down)
        {
            if (sel == 0) cheatInfLives = !cheatInfLives;
            else if (sel == 1) cheatStage = up ? ((cheatStage < 6) ? cheatStage + 1 : 1) : ((cheatStage > 1) ? cheatStage - 1 : 6);
            else cheatPower = up ? ((cheatPower < 2) ? cheatPower + 1 : 0) : ((cheatPower > 0) ? cheatPower - 1 : 2);
            SFX_play(SFX_CURSOR);
        }
        drawLine(sel);
        prev = joy;
        SYS_doVBlankProcess();
    }
    SFX_play(SFX_SELECT);
    VDP_clearPlane(BG_A, TRUE);
    SYS_doVBlankProcess();
}
