// Code Konami (haut haut bas bas gauche droite gauche droite B A) pendant le logo Konami -> écran de triche :
// vies infinies, choix du niveau de départ, bonus au maximum.
#ifndef CHEAT_H
#define CHEAT_H
#include <genesis.h>
#include "player.h"

extern bool cheatInfLives;   // vies infinies
extern u8   cheatStage;      // niveau de départ choisi (0 = non choisi : START_STAGE)
extern u8   cheatPower;      // 0 = bonus normaux, 1 = maximum avec tir double, 2 = maximum avec ventilateur (tir en éventail)
extern bool cheatPending;    // code saisi : l'écran s'ouvre à la fin du logo

#define GAME_START_STAGE (cheatStage ? cheatStage : START_STAGE)

void CHEAT_poll(u16 joy, u16 prev);     // à appeler chaque image pendant le logo Konami
void CHEAT_screen(void);                // écran de choix ; START valide
void CHEAT_apply(PlayerState* p);       // applique les bonus au maximum (départ, réapparition, continue)
#endif
