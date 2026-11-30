#ifndef STEP_H
#define STEP_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#if !defined(_WIN32)
#include <strings.h>
#ifndef _stricmp
#define _stricmp  strcasecmp
#define _strnicmp strncasecmp
#endif
#endif

#define STX_MAGIC "STF4"
#define SEE_MAGIC "STEE"          /* NX: .SEE (CStep::LoadStep, piu 0x80717b0) */
#define SEE_SECTION_HEADER 0x328  /* NX: 0x324 de cabecalho + u32 tamanho do 1o bloco */
#define STX_HEADER_SIZE 288
#define STX_TITLE_OFFSET 0x3C
#define STX_OFFSET_TABLE 0xFC
#define STX_SECTION_COUNT 9
#define STX_SECTION_HEADER 0xD0
#define STX_ROW_SIZE 13

#define STX_DECOMP_HEADER 128
#define STX_GRID_OFFSET 132

#define STEP_PANELS_SINGLE 5
#define STEP_PANELS_DOUBLE 10
#define STEP_PANELS_HALF 6

typedef struct {
    uint8_t dl;
    uint8_t ul;
    uint8_t cn;
    uint8_t ur;
    uint8_t dr;
} StepHalf;

// Note type values:
#define NT_TAP     1  // normal tap (0x01)
#define NT_HOLD_H  10 // hold head (0x0A)
#define NT_HOLD_B  11 // hold body (0x0B)
#define NT_HOLD_T  12 // hold tail (0x0C)
// Notas especiais do Division (PUMPY.EXE 0x412b91, 0x40f16a):
#define NT_DIV_G   2  // G: pisar soma no contador de G ([jog+0x2C]) e escolhe ramo
#define NT_DIV_W   3  // W: idem, contador de W ([jog+0x28])
#define NT_DIV_A   4  // A: marcador antes do bloco de decisão (não desenha)
/* CStep (step.hpp do fonte): STXDATA m_STXData[NUM_BLOCK_Y = 50][10] —
 * até 50 páginas/segmentos, 10 ramos cada. */
/* era: #define STEP_MAX_BLOCK_Y   50 (STX) — o .SEE do NX tem 200 contagens (piu [0xa880dc4] = 0xC8) */
#define STEP_MAX_BLOCK_Y   200
#define STX_BLOCK_COUNTS   50    /* .STX (Exceed/Prex3): 50 contagens no header da seção */
#define SEE_BLOCK_COUNTS   200   /* .SEE (NX, 0x80717f3 / 0x80719d0): 200 contagens, header 4 + 200*4 = 0x324 */
#define STEP_MAX_BLOCK_X   10
#define STEP_DIV_MAX_PAGES STEP_MAX_BLOCK_Y
/* #define STEP_DIV_MAX_PAGES 8 */

typedef struct {
    StepHalf half1;
    StepHalf half2;
    uint8_t  idBank;   /* .NX: Id_Bank da 1a nota da linha (banco de julgamento = & 3, skin = >> 2). ATENCAO: ha linhas com bancos/skins
                        * misturados (EF032/NM.NX: 325 linhas; 45 arquivos EE e EF) - o comentario antigo ("nao misturam") estava errado */
    uint8_t  noteVis[10];    /* .NX de missao: (Attr & 0x30) >> 4 so quando parcial: 1 = bDrawEnd (Appear), 2 = bDrawBegin (Vanish); 0 = sem restricao
                              * (nx2src playengine.cpp:2725..2781: fade[(Attr & VisibilityMask) / bDrawEnd], enum {Hidden, Appear, Disappear, Visible})
                              * ITENS de missao (Attr & 7 == 1): o mesmo campo, mas 4 = sem nenhum bit de visibilidade (item escondido, ex.: coracao 0xC1 do
                              * EF169/Dead End: coletado ao pisar e nunca desenhado; o DrawLine nao desenha nota com Attr & 0x30 == 0) */
    uint8_t  noteHid[10];    /* .NX: 1 = nota ESCONDIDA (Attr com bNeedCheck + bNoMiss e sem bits de visibilidade 0x30: julgada, nunca desenhada,
                              * perdida nao da MISS). Vale para taps e longs (E31/CR.NX: longs C4/C6/C7 de 128 splits). Missoes: taps hidden ja viram 0x0e */
    uint8_t  noteNoMiss[10]; /* .NX: 1 = nota VISIVEL com bNoMiss + bNeedCheck (Bonus H_ 0xF3, Hidden Vanish/Appear 0xE3/0xD3): desenhada e julgada, mas se
                              * a linha so tem notas bNoMiss, perder NAO da MISS nem quebra combo (piu JudgeLine 0x8075fc0: nomiss = AND de bNoMiss) */
    uint8_t  noteGhost[10];  /* .NX: tipo da nota GHOST (NT_TAP/NT_HOLD_H/B/T; tap 0x73, long 0x74/0x76/0x77: visivel e SEM bNeedCheck). Desenhada como nota
                              * comum, nao e julgada: sem acerto, sem MISS, sem total (a celula julgada fica 0; StepEdit mostra um G sobre a seta). E01, E59, EF515 */
    uint8_t  noteBank[10];   /* .NX: Id_Bank de CADA coluna (mesma ordem das colunas do arquivo; so notas, Attr & 7 >= 3).
                              * nx2src playengine.cpp:2756: skin da nota = Id_Bank / nJudgeBank (4) -> m_Skin[0..2] */
} StepRow;

typedef struct {
    float bpm;
    uint32_t beatPerMeasure;
    uint32_t beatSplit;
    int32_t delay;
    int32_t delayDiv;  // delay / delayDiv = segundos: STX 100; SEE (NX) 1000 (o piu multiplica o do STX por 10, 0x80ff454)
    uint32_t rowCount;
    StepRow* rows;
    int panelCount;
    int totalNotes;
    int sectionIndex; // Seção de origem (0..8) no arquivo .SEE / .STX
    // Split section (BPM changes)
    bool hasSplit;
    // Per-segment timing (segments = main + each split block)
    uint32_t segmentCount; // main + number of splits
    struct StepSegment {
        float bpm;
        uint32_t beatPerMeasure;
        uint32_t beatSplit;
        int32_t delay;
        uint32_t rowStart; // first row of this segment
        uint32_t rowCount; // rows in this segment
        int32_t speed;     // velocidade do bloco x1000 (bloco+96; 0 = sem multiplicador)
        uint8_t stopFlag;  // bloco+100: 1 = Stop (setas param delay x 10 ms); 0 = delay vira vão
                           // no scroll; outros valores = lixo do editor (o original só testa 0 e 1)
        /* .NX (NX10), nx2src step.h Step::Div: _beatsPerLine (+8, pode ser 0 = linhas sem avanço
         * visual) e bmFlags & bSmooth (+0x1B). Só valem com isNX10. */
        float bpl;
        uint8_t smooth;
    } *segments;       /* alocado: STX/SEE STEP_MAX_BLOCK_Y; NX10 = nBlock do arquivo (step.cpp: sem teto). Liberado em Step_FreeSong */
    uint32_t segmentCap;
    uint32_t* secRow;  /* .NX: linha inicial de cada secao (bloco do nx2src); secCount = nBlock. Usado para zerar m_dv ao trocar de bloco (DrawStep) */
    uint32_t secCount;
    bool isNX10;       /* chart lido de um .NX: segmentos com bpl/smooth, Speed<0 = Stop (nx2src step.cpp:87) */ // era [8] (7 splits); o original aceita 50 blocos Y

    /* Division (seção 7): o header da seção tem 50 contagens de blocos; cada
     * contagem não-nula é uma PÁGINA e os blocos dela são RAMOS (PUMPY.EXE:
     * chart = página*10 + ramo, 0x4127a0/0x41413e). O chart tocável usa o ramo 0
     * de cada página; ao pisar W/G (0x40f16a) o ramo da página seguinte é
     * escolhido pelas condições e as linhas dela são trocadas (todos os ramos de
     * uma página têm o mesmo número de linhas nos 9 charts de Division). */
    int divPageCount;          // 0 = chart sem páginas (não é Division)
    struct {
        int branchCount;
        uint32_t rowStart;     // linha inicial da página no chart tocável
        uint32_t prevStart;    // .NX (isNX10): linha inicial da seção ANTERIOR; um G/W pisado em [prevStart, rowStart) escolhe o ramo desta página (JudgeSpecial: block + 1)
        uint32_t rowCount;
        StepRow* branchRows[STEP_MAX_BLOCK_X];
        int32_t cond[10][20];  // 10 pares [mín,máx] por ramo (bloco+16)
        int32_t speed[10];     // velocidade de cada ramo x1000 (bloco+96)
    } divPages[STEP_DIV_MAX_PAGES];
} StepChart;

typedef struct {
    char title[64];
    int chartCount;
    StepChart charts[9];
} StepSong;

bool Step_LoadSong(const char* path, StepSong* song);
/* NX2: STEP/<id>/<MODO>.NX (step_nx.c). dir = ".../STEP/<id>" */
bool Step_LoadNX(const char* dir, StepSong* song);
bool Step_NXExists(const char* dir);
void Step_FreeSong(StepSong* song);
int Step_SelectChart(const char* modeName, int fallbackSection);
int Step_SelectChartInSong(const StepSong* song, const char* modeName, int fallbackSection);

/* Random Step: embaralha painéis do chart no load time.
 *
 * panelMode:
 *   0 = Single (5 painéis): P1 → half1, P2 → half2, permutações independentes
 *   1 = Double/Nightmare (10 painéis): 1 player, embaralha half1+half2 juntos
 *   2 = Half Double (6 painéis): 1 player, embaralha as 6 posições HD específicas
 *
 * Gera permutação via 4 swaps aleatórios (fiel ao original) e aplica
 * uniformemente a todos os rows — hold continuity garantida. */
void Step_ApplyRandomShuffle(StepChart* chart, int panelMode, bool shuffleP1, bool shuffleP2);
void Step_RandomMoveArrays(bool on);

/* Mirror: espelha paineis com permutacao fixa (load time, hold-safe).
 * Single:  Z<->E, Q<->C, S fica       perm5=[3,4,2,0,1]
 * HD:      S<->5, E<->1, C<->7        perm6=[5,3,4,1,2,0]
 * DN:      Z<->9, Q<->3, S<->5, E<->1, C<->7  perm10=[8,9,7,5,6,3,4,2,0,1] */
void Step_ApplyMirror(StepChart* chart, int panelMode, bool mirrorP1, bool mirrorP2);

#endif
