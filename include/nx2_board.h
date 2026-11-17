#ifndef NX2_BOARD_H
#define NX2_BOARD_H

#include "pumpy.h"

/* CWorldmaxboard (nx2src ProcModules/worldmaxboard.cpp): painel de recompensa do BGA/BOARD.DAT (+ BGA/BARI.DAT). */
enum { NXB_EVENT_UNLOCK = 0, NXB_EVENT_MODE_UNLOCK, NXB_EVENT_HIDDEN, NXB_EVENT_MILEAGE, NXB_EVENT_WARP, NXB_EVENT_BARI };
enum { NXB_BARI_WHITE = 0, NXB_BARI_RED, NXB_BARI_YELLOW, NXB_BARI_LIGHTGREEN, NXB_BARI_GREEN, NXB_BARI_SKYBLUE,
       NXB_BARI_BLUE, NXB_BARI_VIOLET, NXB_BARI_PINK, NXB_BARI_GREY, NXB_BARI_BLACK, NXB_BARI_DARKYELLOW };

/* bgaBoard/bgaBari: índices (bgaPics) dos BGAs já carregados; sons EFF_* ficam com quem chama */
void NxBoard_Create(int bgaBoard, int bgaBari);
/* arg: bmMode (modo | 0x40 | 0x80, como Nx2Stat.bmUnlock) em UNLOCK/HIDDEN, mileage em MILEAGE, BARI_* em BARI;
 * tex: textura do disco da música (-1 = nenhuma) */
void NxBoard_Initialize(int mode, int arg, int tex, bool continueEvent);
void NxBoard_EventProc(void);
bool NxBoard_IsActive(void);
/* disco da música (EYE_SMALL.DAT "%03X.dds", ou o da música-base); -1 se faltar */
int  NxBoard_LoadCover(int songId);

#endif
