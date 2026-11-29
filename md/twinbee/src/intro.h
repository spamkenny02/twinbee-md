#ifndef INTRO_H
#define INTRO_H
#include <genesis.h>
void INTRO_customs(void);  // logo 5 Customs au démarrage
void INTRO_run(void);       // intro (logo Konami, puis scène PCE rejouée) ; START l'abrège
bool INTRO_replay(void);    // scène de vol rejouée depuis la trace PCE (end.c) ; TRUE si abrégée
extern bool titleMusicStarted;   // le vol a déjà lancé le thème, même s'il a été abrégé
#endif
