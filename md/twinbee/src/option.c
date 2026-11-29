// Écran OPTION : décor PCE (res/opt.png, valeurs et curseur effacés) + valeurs en sprites PAL0.
// Relevé sur PC Engine (banc libretro, valeurs confirmées par la RAM) :
//   - curseur « > » statique, lignes espacées de 16 px (y = 52/68/84/100 en coordonnées MD) ;
//   - RANK : NORMAL -> EASY -> PRO -> HARD avec GAUCHE (DROITE inverse), bouclage ;
//   - CREDIT / PLAYER : 1..5, DROITE +1, GAUCHE -1, bouclage 5 <-> 1 ;
//   - SOUND : test de sons en hexadécimal 00..3E, bouclage (DROITE 3E -> 00, GAUCHE 00 -> 3E) ;
//   - SOUND : GAUCHE/DROITE changent la valeur en silence, la touche I joue l'entrée
//     (routine PCE : LDY $73 / LDA $C843,Y / JSR $E3FC, table relevée dans la ROM) ;
//   - HAUT/BAS changent de ligne en bouclant, RUN (= START) sort vers l'écran titre.
#include <genesis.h>
#include "option.h"
#include "opt_pal.h"
#include "mus.h"
#include "resources.h"

u8 optRank = 0, optCredit = 3, optPlayer = 3, optSound = 0;

#define OPT_CURSOR_X    64
#define OPT_CURSOR_Y    52
#define OPT_ROW_STEP    16
#define OPT_RANK_X      144
#define OPT_RANK_Y      52
#define OPT_CREDIT_X    168
#define OPT_CREDIT_Y    68
#define OPT_PLAYER_X    168
#define OPT_PLAYER_Y    84
#define OPT_SOUND_T_X   160
#define OPT_SOUND_X     168
#define OPT_SOUND_Y     100

static const SpriteDefinition* const rankDef[4] = { &opt_rank_normal, &opt_rank_easy, &opt_rank_pro, &opt_rank_hard };
static const SpriteDefinition* const hexDef[16] = { &opt_digit_0, &opt_digit_1, &opt_digit_2, &opt_digit_3, &opt_digit_4,
                                                     &opt_digit_5, &opt_digit_6, &opt_digit_7, &opt_digit_8, &opt_digit_9,
                                                     &opt_hex_a, &opt_hex_b, &opt_hex_c, &opt_hex_d, &opt_hex_e, &opt_hex_f };
static Sprite *sCursor, *sRank, *sCredit, *sPlayer, *sSoundT, *sSound;

static s8 wrap(s8 v, s8 d, s8 lo, s8 hi)
{
    v += d;
    if (v > hi) v = lo;
    if (v < lo) v = hi;
    return v;
}

// SOUND : 00..3E (63 sons), bouclage dans les deux sens
static u8 wrapSound(u8 d)
{
    if (d) { if (optSound == 0x3E) optSound = 0; else optSound++; }
    else   { if (optSound == 0) optSound = 0x3E; else optSound--; }
    return optSound;
}

// Table du test de son de la PC Engine (banque $15, $C843) : valeur affichée -> ID du driver
// sonore PCE. Vérifiée en émulation (00 -> 0B, 05 -> 19, 08 -> 1C, 19 -> 35).
static const u8 optSoundId[0x3F] = {
    0x0B, 0x3E, 0x11, 0x17, 0x18, 0x19, 0x1A, 0x1B,
    0x1C, 0x1D, 0x1E, 0x2D, 0x1F, 0x23, 0x20, 0x21,
    0x2B, 0x31, 0x22, 0x24, 0x26, 0x2E, 0x40, 0x2F,
    0x32, 0x35, 0x36, 0x37, 0x3C, 0x38, 0x28, 0x45,
    0x2C, 0x3A, 0x3B, 0x33, 0x34, 0x39, 0x29, 0x4D,
    0x53, 0x5B, 0x62, 0x67, 0x6C, 0x71, 0x7B, 0x80,
    0x87, 0x8C, 0x91, 0x97, 0x9D, 0xA3, 0x01, 0x02,
    0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x0A
};

// Joue l'entrée courante (touche I sur PCE = B sur MD, A accepté aussi).
static void soundTestPlay(void)
{
    const u8 id = optSoundId[optSound];
    if (id == 0x3E)                     // arrêt du driver PCE : coupe musique et bruitages
    {
        MUS_stop();
        return;
    }
    if (id < 0x4D) { SFX_playPce(id); return; }
    switch (id)
    {
        case 0x4D: MUS_play(MUS_STAGE1);  break;
        case 0x53: MUS_play(MUS_TITLE);   break;
        case 0x5B: MUS_play(MUS_STAGE1);  break;
        case 0x62: MUS_play(MUS_STAGE2);  break;
        case 0x67: MUS_play(MUS_STAGE3);  break;
        case 0x6C: MUS_play(MUS_STAGE4);  break;
        case 0x71: MUS_play(MUS_STAGE5);  break;
        case 0x7B: MUS_play(MUS_STAGE6);  break;
        case 0x80: MUS_play(MUS_BOSS_A);  break;
        case 0x87: MUS_play(MUS_BOSS_B);  break;
        case 0x8C: MUS_play(MUS_BOSS_6);  break;
        case 0x91: MUS_play(MUS_CLEAR);   break;
        case 0xA3: MUS_play(MUS_GAMEOVER);break;
    }
}

static void refreshValues(void)
{
    SPR_setDefinition(sRank, rankDef[optRank]);
    SPR_setDefinition(sCredit, hexDef[optCredit]);
    SPR_setDefinition(sPlayer, hexDef[optPlayer]);
    SPR_setDefinition(sSoundT, hexDef[optSound >> 4]);
    SPR_setDefinition(sSound, hexDef[optSound & 0xF]);
}

// Décalages du cycle observé en OPTION sur PC Engine : petits bonds, puis chute des cloches.
static void animateCast(Sprite* const cast[5], u16 frame)
{
    static const u8 fastJump[] = { 0, 0, 8, 24, 8, 0, 0, 0, 8 };
    static const u8 fastBell[] = { 115, 119, 132, 139, 132, 124, 115, 124, 132 };
    static const u8 jump[] = { 24, 8, 0, 0, 0, 8 };
    static const u8 bell[] = { 139, 132, 124, 115, 124, 132 };
    static const u8 fallingBell[] = { 124, 133, 140, 149, 156 };
    static const u8 guestPose[][2] = {
        { 0, 124 }, { 6, 132 }, { 9, 140 }, { 12, 148 }, { 15, 156 },
        { 18, 164 }, { 21, 172 }, { 24, 180 }, { 32, 172 }, { 37, 164 },
        { 42, 156 }, { 47, 164 }, { 52, 172 }, { 57, 180 }, { 62, 172 },
        { 67, 164 }, { 72, 156 }, { 77, 164 }, { 82, 172 }, { 87, 180 },
        { 92, 172 }, { 97, 164 }, { 102, 156 }, { 107, 180 }, { 132, 185 },
    };
    const u16 beat = frame < 27 ? frame / 3 : ((frame - 27) / 5) % 6;
    const u16 fall = frame >= 107 && frame < 132 ? (frame - 107) / 5 : 0;
    const s16 lift = frame < 27 ? fastJump[beat] : frame < 107 ? jump[beat] : 0;
    const s16 bellY = frame < 27 ? fastBell[beat] : frame < 107 ? bell[beat] : fallingBell[fall];
    u16 pose = 0, i;

    while (pose + 1 < sizeof(guestPose) / sizeof(guestPose[0]) && guestPose[pose + 1][0] <= frame) pose++;
    if (cast[2])
    {
        SPR_setPosition(cast[2], 120, guestPose[pose][1]);
        SPR_setFrame(cast[2], frame >= 132 ? 1 : 0);
    }
    for (i = 0; i < 2; i++)
    {
        const s16 offset = 112 * i;
        if (cast[i])
        {
            SPR_setPosition(cast[i], 48 + offset, 164 - lift);
            SPR_setFrame(cast[i], frame >= 107 ? 1 : 0);
        }
        if (cast[3 + i])
        {
            SPR_setPosition(cast[3 + i], 64 + offset, bellY);
            SPR_setHFlip(cast[3 + i], frame < 107 ? beat & 1 : fall & 1);
            SPR_setVisibility(cast[3 + i], frame < 132 ? VISIBLE : HIDDEN);
        }
    }
}

void OPTION_run(void)
{
    u16 prev = 0, prev2 = 0;
    u8 sel = 0;
    u16 frame = 0, i;
    Sprite* cast[5];

    VDP_setWindowVPos(FALSE, 0);
    VDP_clearPlane(BG_A, TRUE); VDP_clearPlane(BG_B, TRUE); VDP_clearPlane(WINDOW, TRUE);
    PAL_setColors(0, palette_black, 64, CPU);
    VDP_setBackgroundColor(0);
    VDP_drawImageEx(BG_B, &opt_image, TILE_ATTR_FULL(PAL0, FALSE, FALSE, FALSE, TILE_USER_INDEX), 0, 0, FALSE, TRUE);
    VDP_setHorizontalScroll(BG_B, 0); VDP_setVerticalScroll(BG_B, 0);
    SYS_doVBlankProcess();
    PAL_setColors(0, opt_pal, 64, CPU);

    // valeurs : indices 1 = noir, 2 = cyan clair dans la palette 0 (voir opt_pal.h)
    sCursor = SPR_addSprite(&opt_cursor, OPT_CURSOR_X, OPT_CURSOR_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    sRank = SPR_addSprite(rankDef[optRank], OPT_RANK_X, OPT_RANK_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    sCredit = SPR_addSprite(hexDef[optCredit], OPT_CREDIT_X, OPT_CREDIT_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    sPlayer = SPR_addSprite(hexDef[optPlayer], OPT_PLAYER_X, OPT_PLAYER_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    sSoundT = SPR_addSprite(hexDef[optSound >> 4], OPT_SOUND_T_X, OPT_SOUND_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    sSound = SPR_addSprite(hexDef[optSound & 0xF], OPT_SOUND_X, OPT_SOUND_Y, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    refreshValues();
    cast[0] = SPR_addSprite(&opt_twinbee, 48, 164, TILE_ATTR(PAL1, FALSE, FALSE, FALSE));
    cast[1] = SPR_addSprite(&opt_winbee, 160, 164, TILE_ATTR(PAL2, FALSE, FALSE, FALSE));
    cast[2] = SPR_addSprite(&opt_guest, 120, 164, TILE_ATTR(PAL3, FALSE, FALSE, FALSE));
    cast[3] = SPR_addSprite(&opt_bell, 64, 124, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    cast[4] = SPR_addSprite(&opt_bell, 176, 124, TILE_ATTR(PAL0, FALSE, FALSE, FALSE));
    for (i = 0; i < 5; i++) if (cast[i]) SPR_setDepth(cast[i], i < 3 ? 1 : 0);

    prev = JOY_readJoypad(JOY_1); prev2 = JOY_readJoypad(JOY_2);     // ignore une touche deja tenue
    while (TRUE)
    {
        const u16 joy = JOY_readJoypad(JOY_1), joy2 = JOY_readJoypad(JOY_2);
        if (((joy & BUTTON_START) && !(prev & BUTTON_START)) || ((joy2 & BUTTON_START) && !(prev2 & BUTTON_START)))
            break;                                                              // RUN : retour au titre
        if ((joy & BUTTON_UP) && !(prev & BUTTON_UP))
        {
            sel = (sel == 0) ? 3 : sel - 1;
            SFX_play(SFX_CURSOR);
        }
        if ((joy & BUTTON_DOWN) && !(prev & BUTTON_DOWN))
        {
            sel = (sel == 3) ? 0 : sel + 1;
            SFX_play(SFX_CURSOR);
        }
        SPR_setPosition(sCursor, OPT_CURSOR_X, OPT_CURSOR_Y + OPT_ROW_STEP * sel);
        if ((joy & BUTTON_LEFT) && !(prev & BUTTON_LEFT))
        {
            if (sel == 0) optRank = (optRank == 3) ? 0 : optRank + 1;            // GAUCHE avance le rang
            if (sel == 1) optCredit = wrap(optCredit, -1, 1, 5);
            if (sel == 2) optPlayer = wrap(optPlayer, -1, 1, 5);
            if (sel == 3) wrapSound(0);
            refreshValues();
        }
        if ((joy & BUTTON_RIGHT) && !(prev & BUTTON_RIGHT))
        {
            if (sel == 0) optRank = (optRank == 0) ? 3 : optRank - 1;
            if (sel == 1) optCredit = wrap(optCredit, 1, 1, 5);
            if (sel == 2) optPlayer = wrap(optPlayer, 1, 1, 5);
            if (sel == 3) wrapSound(1);
            refreshValues();
        }
        // test de son : la touche I de la PCE (B sur MD, A accepté) joue l'entrée sélectionnée
        if (sel == 3 && (joy & (BUTTON_A | BUTTON_B)) && !(prev & (BUTTON_A | BUTTON_B)))
            soundTestPlay();
        prev = joy; prev2 = joy2;
        animateCast(cast, frame);
        if (++frame == 212) frame = 0;
        SPR_update();
        SYS_doVBlankProcess();
    }

    SPR_releaseSprite(sCursor);
    SPR_releaseSprite(sRank); SPR_releaseSprite(sCredit); SPR_releaseSprite(sPlayer);
    SPR_releaseSprite(sSoundT); SPR_releaseSprite(sSound);
    for (i = 0; i < 5; i++) if (cast[i]) SPR_releaseSprite(cast[i]);
    SPR_update();
    MUS_stop();                                     // coupe une piste lancée par le test de son
    SFX_releaseOptionBuffer();
    VDP_clearPlane(BG_A, TRUE); VDP_clearPlane(BG_B, TRUE);
    PAL_setColors(0, palette_black, 64, CPU);
    SYS_doVBlankProcess();
}
