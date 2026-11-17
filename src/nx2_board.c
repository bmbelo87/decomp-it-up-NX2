/*
 * nx2_board.c — CWorldmaxboard (nx2src ProcModules/worldmaxboard.cpp): painel de recompensa do BGA/BOARD.DAT.
 *
 * Fluxo (EventProc): "bord start" -> (ao terminar) Proc<Evento> -> 300 quadros -> "bord end" -> inativo.
 * Recompensa de música (EVENT_HIDDEN/UNLOCK/MODE_UNLOCK): "level icon start" + "hide start" (ou unlock start /
 * level unlock start) + uma cena "level icon-*" por modo liberado. OrganizeScene põe nos slots 7..11 os ícones
 * apagados (slots de origem 17..21) e nos 12..16 os acesos (22..26); o slot 4 recebe o disco da música.
 * Barricada: cena da cor em BARI.DAT (a cena do original é 1 + tipo; aqui por nome, na ordem de BARI_*).
 *
 * Diferença do port: as cenas são achadas por nome (GetSceneIDByName); a numeração das cenas BARI é por nome.
 * Warp e mileage seguem o original, mas ninguém os dispara ainda (só HIDDEN e BARI são usados pelo resultado).
 */
#include "pumpy.h"
#include "bga.h"
#include "nx2_board.h"

enum { ST_BEGIN = 0, ST_RUN, ST_END };

static int  s_bga = -1, s_bari = -1;
static int  s_event, s_state, s_cnt, s_iMileage, s_iWarp, s_bariType, s_tex;
static bool s_active, s_end, s_mode[5];

static const char* const k_bariScene[12] = {
    "white", "red", "yellow", "yellow green", "green", "sky blue", "blue", "violet", "pink", "grey", "black", "red yellow",
};
static const char* const k_levelScene[5] = {
    "level icon-normal", "level icon-hard", "level icon-crazy", "level icon-freestyle", "level icon-nightmare",
};

void NxBoard_Create(int bgaBoard, int bgaBari)
{
    s_bga = bgaBoard;
    s_bari = bgaBari;
    s_active = false;
    s_end = false;
}

bool NxBoard_IsActive(void) { return s_active; }

static void play(const char* name) { BGA_ScenePlay(s_bga, name, true); }
static bool sceneEnd(const char* name) { return BGA_SceneDone(s_bga, name); }

static void resetAllScenes(void)
{
    int n = BGA_SceneCount(s_bga);
    for (int i = 0; i < n; i++) {
        const char* nm = BGA_SceneNameAt(s_bga, i);
        if (nm && nm[0]) BGA_SceneReset(s_bga, nm);
    }
}

void NxBoard_Initialize(int mode, int arg, int tex, bool continueEvent)
{
    s_event = mode;
    s_active = true;
    s_end = false;
    s_iWarp = -1;
    s_iMileage = 0;
    s_cnt = 0;
    s_bariType = 0;
    s_tex = tex;
    for (int i = 0; i < 5; i++) s_mode[i] = false;

    switch (s_event) {
    case NXB_EVENT_UNLOCK: case NXB_EVENT_MODE_UNLOCK: case NXB_EVENT_HIDDEN:
        for (int i = 0; i < 5; i++) if (arg & (1 << i)) s_mode[i] = true;   /* eNormal..eNightmare = 0x01..0x10 */
        break;
    case NXB_EVENT_MILEAGE:
        s_iMileage = arg;
        break;
    case NXB_EVENT_BARI:
        s_bariType = (arg < 0 || arg > 11) ? 0 : arg;
        if (s_bari >= 0) BGA_SceneReset(s_bari, k_bariScene[s_bariType]);
        break;
    }

    resetAllScenes();
    if (continueEvent) BGA_SceneFinish(s_bga, "bord start");   /* SetSceneTick("bord start", 10): a cena tem 10 quadros, já no fim */
    s_state = ST_BEGIN;
}

/* OrganizeScene */
static void organize(void)
{
    BGALayerSrc src;
    switch (s_event) {
    case NXB_EVENT_MODE_UNLOCK: case NXB_EVENT_UNLOCK: case NXB_EVENT_HIDDEN:
        for (int i = 0; i < 5; i++) {
            if (BGA_GetLayerSrc(s_bga, 17 + i, &src)) BGA_SetLayerSrc(s_bga, 7 + i, &src);
            if (BGA_GetLayerSrc(s_bga, 22 + i, &src)) BGA_SetLayerSrc(s_bga, 12 + i, &src);
        }
        if (s_tex >= 0 && BGA_GetLayerSrc(s_bga, 4, &src)) { src.texId = s_tex; BGA_SetLayerSrc(s_bga, 4, &src); }   /* Pic[0].TexID */
        break;
    default:
        break;
    }
}

static void procMusic(const char* startScene)
{
    organize();
    switch (s_state) {
    case ST_BEGIN:
        play("level icon start");
        play(startScene);
        if (sceneEnd(startScene)) s_state = ST_RUN;
        break;
    case ST_RUN:
        play("level icon start");
        play(startScene);
        for (int i = 0; i < 5; i++) if (s_mode[i]) play(k_levelScene[i]);
        break;
    case ST_END:
        play("level icon end");
        play("hide end");
        break;
    }
}

static void procBari(void)
{
    if (s_bari < 0) { s_end = true; return; }
    BGA_ScenePlay(s_bari, k_bariScene[s_bariType], true);
    if (BGA_SceneDone(s_bari, k_bariScene[s_bariType])) s_end = true;
}

void NxBoard_EventProc(void)
{
    if (!s_active) return;
    if (s_cnt > 300) {
        s_end = true;
        s_state = ST_END;
    }
    if (!s_end) play("bord start"); else play("bord end");

    if (s_end) {
        if (sceneEnd("bord end")) s_active = false;
    } else if (sceneEnd("bord start")) {
        switch (s_event) {
        case NXB_EVENT_UNLOCK:      procMusic("unlock start"); break;
        case NXB_EVENT_MODE_UNLOCK: procMusic("level unlock start"); break;
        case NXB_EVENT_HIDDEN:      procMusic("hide start"); break;
        case NXB_EVENT_BARI:        procBari(); break;
        default: break;   /* MILEAGE/WARP: não usados pelo resultado */
        }
    }
    s_cnt++;
}

/* disco da música: EYE_SMALL.DAT "%03X.dds"; GetParentTrack (música-base) se faltar */
static int coverFile(int id)
{
    char dat[MAX_PATH], name[32];
    snprintf(dat, sizeof(dat), "%s/BGA/EYE_SMALL.DAT", g_game.currentDirectory);
    snprintf(name, sizeof(name), "%03X.dds", (unsigned)id);
    uint32_t sz = 0;
    uint8_t* d = Resource_ExtractFromPack(dat, name, &sz);
    if (!d) return -1;
    int tex = Texture_LoadFromMemory(d, sz, "cover.dds");
    free(d);
    return tex;
}

int NxBoard_LoadCover(int songId)
{
    int tex = coverFile(songId);
    if (tex < 0) {
        int base = Song_BaseId(songId);
        if (base >= 0) tex = coverFile(base);
    }
    return tex;
}
