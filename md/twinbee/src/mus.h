// Interface audio du jeu.
#ifndef MUS_H
#define MUS_H
#include <genesis.h>

enum { MUS_TITLE = 0, MUS_STAGE1, MUS_STAGE2, MUS_STAGE3, MUS_STAGE4, MUS_STAGE5, MUS_STAGE6,
       MUS_BOSS_A, MUS_BOSS_B, MUS_BOSS_6, MUS_CLEAR, MUS_GAMEOVER, MUS_KONAMI, MUS_STORY, MUS_ENDING, MUS_COUNT };

void MUS_init(void);
void MUS_play(u16 track);       // piste bouclée (musique de jeu)
void MUS_playOnce(u16 track);   // piste jouée une seule fois (thème du titre sur PCE)
void MUS_playNow(u16 track);    // jingle : lance la piste immédiatement, sans arrêt/rechargement
void MUS_stop(void);
void MUS_stageUpdate(s16 frame);

void MUS_storyCue(void);
void MUS_storyCueStop(void);
void MUS_endingCue(void);
u16 MUS_customsCue(void);

void MUS_saynCue(void);
void MUS_saynCueStop(void);

// Identifiants des bruitages utilisés par le jeu.
enum { SFX_SHOT = 0, SFX_BOOM, SFX_BELLHIT, SFX_BELLGET, SFX_POWER, SFX_DEATH1, SFX_FALL, SFX_RESP1, SFX_RESP2, SFX_BOMB, SFX_BIG, SFX_BHIT, SFX_BHIT2, SFX_BDEAD, SFX_BXPL, SFX_CURSOR, SFX_SELECT };
void SFX_play(u16 id);
// ID du driver sonore PCE (0x01..0x45) : utilise par le test de son de l'ecran OPTION.
void SFX_playPce(u16 id);
void SFX_releaseOptionBuffer(void);

#endif
