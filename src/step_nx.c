/* NX2: charts "STEP/<id>/<MODO>.NX" (magic "NX10"), sem compressao nem cifra.
 *
 * Layout (derivado dos arquivos de E:\20_nx2\game\STEP e do leitor 0x807f5d0 do piu NX2;
 * o motor que consome as notas nao esta no nx2src):
 *   +0x00 "NX10"
 *   +0x04 u32 (0; 2 nos HF; 10 nos LM)
 *   +0x08 u32 colunas por linha (5 NO/HD/CR/PR/DV, 10 NM/FR, 6 HF)            [confirmado nos 2133 arquivos]
 *   +0x0C u32 N secoes
 *   +0x10 u32 off_secao[N]  (a partir do inicio do arquivo)
 *   secao: u32 M; u32 off_bloco[M]   (M = 1, exceto DV: M ramos)
 *   bloco: +0x00 f32 inicio absoluto (ms)   +0x04 f32 BPM          +0x08 f32 beats por linha
 *          +0x0C f32 delay antes do segmento (ms)   +0x10 f32 velocidade (1.0 = normal; FIRE: BPM 544 x 0.25)
 *          +0x14 u32 0   +0x18 u16 linhas por beat   +0x1A u16 beats por compasso
 *          +0x1C u32 N linhas (slots)   +0x20 u32 off_linha[N]   (0 = linha vazia)
 *   linha: `colunas` x u16. Nibble baixo: 3 tap, 4 inicio de hold, 6 corpo, 7 fim. Os bits altos
 *          (0xB0 na maioria) e os codigos 0x...F1/0x...F2 ainda NAO foram decodificados.  [hipotese]
 * Colunas 0..4 = DL UL CN UR DR do P1, 5..9 = o mesmo do P2 (ordem herdada do .SEE: hipotese).
 * Tempo de uma linha: igual ao .SEE (delayDiv 1000): inicio do segmento = soma(linhas*spr + delay). */
#include "step.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void Log_Print(const char* fmt, ...);

static const struct { const char* name; int sec; } k_nxModes[] = {
    { "PR", 0 }, { "NO", 1 }, { "HD", 2 }, { "NM", 3 }, { "CR", 4 }, { "FR", 5 }, { "HF", 6 }, { "DV", 7 },
};

static uint32_t rd32(const uint8_t* b, size_t len, size_t o, bool* ok)
{
    uint32_t v = 0;
    if (o + 4 > len) { *ok = false; return 0; }
    memcpy(&v, b + o, 4);
    return v;
}

static float rdf(const uint8_t* b, size_t len, size_t o, bool* ok)
{
    float v = 0;
    if (o + 4 > len) { *ok = false; return 0; }
    memcpy(&v, b + o, 4);
    return v;
}

/* charts de missao do WORLD MAX (STEP/EFnnn): o byte baixo da celula e o Attr do nx2src (step.h): 0x80 bNeedCheck (a nota e
 * julgada), 0x40 bNoMiss, 0x20 bDrawBegin, 0x10 bDrawEnd. Seta falsa (Ghost 0x73): visivel e SEM bNeedCheck -> nao entra no
 * julgamento, sem spark, sem miss e sem grade; vira o codigo 0x0d (seta falsa desenhada, gameplay.c misExtract). Seta
 * Invisible/Hidden (0x83, 0xC3: julgada e sem desenho) vira 0x0e. */
static bool s_nxMission;

/* tipo da nota GHOST (NT_TAP / NT_HOLD_H / NT_HOLD_B / NT_HOLD_T) ou 0 se a celula nao e ghost. Ghost = Attr & 7 >= 3, sem bNeedCheck (0x80)
 * e com bit de visibilidade (0x30). O tap ghost das missoes (s_nxMission) e tratado em nxCell como 0x0d */
static uint8_t nxGhost(uint16_t v)
{
    if ((v & 0x80) || !(v & 0x30)) return 0;
    switch (v & 7) {
    case 3: return s_nxMission ? 0 : NT_TAP;
    case 4: return NT_HOLD_H;
    case 6: return NT_HOLD_B;
    case 7: return NT_HOLD_T;
    default: return 0;
    }
}

static uint8_t nxCell(uint16_t v)
{
    /* Item (Attr & 7 == 1, com bNeedCheck): o byte alto e o Id = tipo*4 + 3 (banco de julgamento 3). tipo 0..20 indexa k_item de
     * gameplay.c (act shi cha acc wea min min sma dra bon vel ran 3x 4x 8x 1x pot ud rd dd ld) -> codigo 0x14 + tipo.
     * Confirmado nos charts EF/EE: ids 3,7,..,83 (EF022: 71 = ud, 79 = dd; EF043: 23 = mina; EF074: 67 = pot). Antes caia no
     * default e o item sumia (Sandglass "9<=Item" nunca contava). Attr & 7 == 2 (0xB2/0xF2) continua sem decodificar [hipotese]. */
    if (s_nxMission && (v & 7) == 1 && (v & 0x80)) {
        unsigned t = (unsigned)(v >> 10);
        return (t <= 20) ? (uint8_t)(0x14 + t) : 0;
    }
    /* Item visivel SEM bNeedCheck (0x71..): enfeite, desenhado e nunca coletado/contado (EF023: 9 Actions por linha ao redor do G).
     * Codigo = 0x80 | (0x14 + tipo); o gameplay (misExtractRows) separa o bit 0x80 */
    if (s_nxMission && (v & 7) == 1 && !(v & 0x80) && (v & 0x30)) {
        unsigned t = (unsigned)(v >> 10);
        return (t <= 20) ? (uint8_t)(0x80 | (0x14 + t)) : 0;
    }
    if (s_nxMission && (v & 7) == 2 && (v & 0x80)) {
        unsigned t = (unsigned)(v >> 10);
        return (t < 5) ? (uint8_t)(0x29 + t) : 0;
    }
    if (s_nxMission && (v & 7) == 3) {
        bool chk = (v & 0x80) != 0, vis = (v & 0x30) != 0;
        if (!chk) return vis ? 0x0d : 0;
        if (!vis) return 0x0e;
    }
    /* GHOST (nota visivel sem bNeedCheck = nao julgada; nx2src step.h Attr & JudgeMiss/bNeedCheck): tap 0x73 fora das missoes (nas missoes ja
     * vira 0x0d acima) e long 0x74/0x76/0x77 em qualquer chart (EF515, E59). Era: caia no switch e virava nota julgada, dando MISS.
     * O desenho vem de StepRow.noteGhost (nxFillRow) */
    if (nxGhost(v)) return 0;
    switch (v & 0xF) {
    case 3: return NT_TAP;
    case 4: return NT_HOLD_H;
    case 6: return NT_HOLD_B;
    case 7: return NT_HOLD_T;
    default: return 0;
    }
}

/* Special (Attr & 7 == 2, bNeedCheck) do charts de missao: Id 0 = G, 1 = W (step.h: G 0x03F2, W 0x07F2). Vira o codigo 0x29 + Id; o
 * gameplay o desenha como o item Action e, ao pisar, soma m_dv[G/W] e escolhe a divisao (playengine.cpp JudgeSpecial) */
/* nxCell: ver abaixo */

/* colunas -> StepHalf; HF (6 colunas) ocupa CN1 UR1 DR1 DL2 UL2 CN2 = indices 2..7 [hipotese] */
static void nxFillRow(StepRow* r, const uint16_t* c, int cols)
{
    uint8_t v[10] = { 0 };
    if (cols == 6) { for (int i = 0; i < 6; i++) v[2 + i] = nxCell(c[i]); }
    else            { for (int i = 0; i < cols && i < 10; i++) v[i] = nxCell(c[i]); }
    for (int i = 0; i < cols && i < 10; i++) if (nxCell(c[i]) && nxCell(c[i]) < 0x14) { r->idBank = (uint8_t)(c[i] >> 8); break; }   /* item (>= 0x14): o Id e o tipo, nao o banco */   /* Id_Bank: byte alto da celula */
    /* Id_Bank por coluna (skin da nota = >> 2, nx2src playengine.cpp:2756). So Normal/Long (Attr & 7 >= 3): no Item o Id e o tipo do item */
    for (int i = 0; i < cols && i < 10; i++) {
        int d = (cols == 6) ? 2 + i : i;
        r->noteBank[d] = ((c[i] & 7) >= 3) ? (uint8_t)(c[i] >> 8) : 0;
        /* nota escondida: bNeedCheck + bNoMiss e nenhum bit de visibilidade (nx2src step.h; JudgeLine: bHidden = nomiss && !visible). Os taps hidden
         * das missoes ja viram o codigo 0x0e (nxCell); aqui entram os longs hidden (C4/C6/C7) e os taps hidden das musicas normais */
        if ((c[i] & 0x80) && (c[i] & 0x40) && !(c[i] & 0x30) && (c[i] & 7) >= 3 && !(s_nxMission && (c[i] & 7) == 3)) r->noteHid[d] = 1;
        /* INVISIBLE (0x83/0x84/0x86/0x87: bNeedCheck, SEM bNoMiss, sem bits de visibilidade): julgada e nunca desenhada, mas perder da MISS (2) */
        else if ((c[i] & 0x80) && !(c[i] & 0x40) && !(c[i] & 0x30) && (c[i] & 7) >= 3 && !(s_nxMission && (c[i] & 7) == 3)) r->noteHid[d] = 2;
        /* bNoMiss + bNeedCheck COM visibilidade (0xF3/0xE3/0xD3 e longs): perder nao da MISS (piu JudgeLine 0x8075fc0: nomiss = AND de bNoMiss) */
        if ((c[i] & 0x80) && (c[i] & 0x40) && (c[i] & 0x30) && (c[i] & 7) >= 3) r->noteNoMiss[d] = (c[i] & 0x10) ? 2 : 1;   /* 2 = bDrawEnd (bVisible do JudgeLine: so 0x10 conta; 0xE3 Vanish = 1 = bHidden) */
        r->noteGhost[d] = nxGhost(c[i]);   /* GHOST: ver nxGhost/nxCell */
        if (s_nxMission && (c[i] & 7) == 3) { int vv = (c[i] >> 4) & 3; r->noteVis[d] = (vv == 1 || vv == 2) ? (uint8_t)vv : 0; }   /* 0x63 = bDrawBegin = Vanish */
        /* ITEM (Attr & 7 == 1): mesma regra de visibilidade do tap (playengine.cpp:2779..2803, case Item). 0xC1/0xF1.. sem bits = escondido (4) */
        if (s_nxMission && (c[i] & 7) == 1) { int vv = (c[i] >> 4) & 3; r->noteVis[d] = (vv == 0) ? 4 : (vv == 3) ? 0 : (uint8_t)vv; }
    }
    r->half1.dl = v[0]; r->half1.ul = v[1]; r->half1.cn = v[2]; r->half1.ur = v[3]; r->half1.dr = v[4];
    if (cols == 5) r->half2 = r->half1;   /* single: P2 le a mesma metade (como no .SEE) */
    else { r->half2.dl = v[5]; r->half2.ul = v[6]; r->half2.cn = v[7]; r->half2.ur = v[8]; r->half2.dr = v[9]; }
}

/* Preenche dst[0..nDst) com as nSrc linhas do bloco bo. Ramos de uma mesma secao cobrem o MESMO intervalo de tempo (msStart e duracao
 * iguais) mas podem ter resolucao diferente (EF509: ramo 0 = split 4 x 32 linhas, ramo 1 = split 128 x 1024). Entao o ramo mais
 * grosso e reamostrado para a grade mais fina: a linha l vai para l * (nDst / nSrc) e o corpo de hold (Long Cont) e repetido nas
 * linhas intermediarias. Sem multiplo exato (ex.: 177 x 179 no fim do chart) as linhas entram 1:1 e a sobra fica vazia. */
static void nxFillBranch(const uint8_t* b, size_t len, uint32_t bo, uint32_t cols, uint32_t nSrc, uint32_t nDst, StepRow* dst, bool* ok, int* notes)
{
    uint32_t scale = (nSrc && nDst > nSrc && nDst % nSrc == 0) ? nDst / nSrc : 1;
    for (uint32_t l = 0; l < nSrc; l++) {
        uint32_t ro = rd32(b, len, bo + 0x20 + 4 * l, ok);
        if (!*ok) break;
        if (ro == 0 || ro + 2u * cols > len) continue;
        uint32_t d = l * scale;
        if (d >= nDst) break;
        uint16_t c[10];
        memcpy(c, b + ro, 2 * cols);
        nxFillRow(&dst[d], c, (int)cols);
        if (notes) for (uint32_t i = 0; i < cols; i++) { uint8_t t = nxCell(c[i]); if (t == NT_TAP || t == NT_HOLD_H) (*notes)++; }   /* era: c[i] & 0xF == 3 ou 4; as falsas (0x0d) e escondidas (0x0e) nao entram */
        if (scale > 1) {
            uint16_t t2[10] = { 0 };
            bool any = false;
            for (uint32_t i = 0; i < cols; i++) if (nxCell(c[i]) == NT_HOLD_B) { t2[i] = c[i]; any = true; }
            if (any) for (uint32_t j = 1; j < scale && d + j < nDst; j++) nxFillRow(&dst[d + j], t2, (int)cols);
        }
    }
}

/* Tamanho (em linhas) da secao = o do MAIOR ramo (so nas missoes, que e onde ha ramos); *boEff = bloco que dita bpm/split/delay
 * (o do maior ramo; com tamanhos iguais continua sendo o bloco 0, como antes). */
static uint32_t nxSecEff(const uint8_t* b, size_t len, uint32_t so, uint32_t* boEff, bool* ok)
{
    uint32_t M = rd32(b, len, so, ok), bo0 = rd32(b, len, so + 4, ok);
    uint32_t nBest = rd32(b, len, bo0 + 0x1C, ok);
    *boEff = bo0;
    if (!s_nxMission || M < 2) return nBest;
    for (uint32_t k = 1; k < M && k < STEP_MAX_BLOCK_X && *ok; k++) {
        uint32_t bo = rd32(b, len, so + 4 + 4 * k, ok), n = rd32(b, len, bo + 0x1C, ok);
        if (*ok && n > nBest) { nBest = n; *boEff = bo; }
    }
    return nBest;
}

/* Secao com M > 1 blocos = DIVISION (nx2src step.h Block::nDiv, CStep::SetDivision). Cada bloco e um ramo; DivInfo (bloco+0x14)
 * = int Min[10] + int Max[10] por tipo (eStepG = 5, eStepW = 6, ...). So os blocos COM DivInfo concorrem (JudgeSpecial). Os ramos
 * podem ter numero de linhas diferente (EF509); todos sao levados para n = linhas da secao (nxFillBranch).
 * era: exigia o mesmo numero de linhas em todos os ramos (EF023: 4 x 536) e descartava a pagina em silencio quando diferiam. */
static void nxAddDivPage(const uint8_t* b, size_t len, uint32_t so, uint32_t M, uint32_t row0, uint32_t prev, uint32_t cols, uint32_t n, StepChart* ch)
{
    bool ok = true;
    if (M < 2 || M > STEP_MAX_BLOCK_X || ch->divPageCount >= STEP_DIV_MAX_PAGES || n == 0) return;
    StepRow* br[STEP_MAX_BLOCK_X] = { 0 };
    int32_t cond[STEP_MAX_BLOCK_X][20];
    memset(cond, 0, sizeof(cond));
    for (uint32_t k = 0; k < M && ok; k++) {
        uint32_t bo = rd32(b, len, so + 4 + 4 * k, &ok);
        uint32_t nk = ok ? rd32(b, len, bo + 0x1C, &ok) : 0;
        if (!ok || bo + 0x20 > len) { ok = false; break; }
        br[k] = (StepRow*)calloc(n, sizeof(StepRow));
        if (!br[k]) { ok = false; break; }
        nxFillBranch(b, len, bo, cols, nk, n, br[k], &ok, NULL);
        uint32_t di = rd32(b, len, bo + 0x14, &ok);
        if (ok && di && di + 80 <= len) {
            for (int q = 0; q < 10; q++) {
                int32_t mn, mx;
                memcpy(&mn, b + di + 4 * q, 4); memcpy(&mx, b + di + 40 + 4 * q, 4);
                cond[k][2 * q] = mn; cond[k][2 * q + 1] = mx;
            }
        }
    }
    if (!ok) { for (uint32_t k = 0; k < M; k++) free(br[k]); return; }
    int pg = ch->divPageCount++;
    ch->divPages[pg].branchCount = (int)M;
    ch->divPages[pg].rowStart = row0;
    ch->divPages[pg].prevStart = prev;
    ch->divPages[pg].rowCount = n;
    for (uint32_t k = 0; k < M; k++) { ch->divPages[pg].branchRows[k] = br[k]; memcpy(ch->divPages[pg].cond[k], cond[k], sizeof(cond[k])); }
    Log_Print("NX10: secao em %u: DIVISION com %u ramos x %u linhas\n", row0, M, n);
}

static bool nxParse(const uint8_t* b, size_t len, int sec, StepChart* ch)
{
    bool ok = true;
    if (len < 0x10 || memcmp(b, "NX10", 4) != 0) return false;
    uint32_t cols = rd32(b, len, 8, &ok), nSec = rd32(b, len, 12, &ok);
    if (!ok || (cols != 5 && cols != 6 && cols != 10) || nSec == 0 || nSec > 100000) return false;

    /* 1a passada: total de linhas */
    uint64_t total = 0;
    for (uint32_t s = 0; s < nSec; s++) {
        uint32_t so = rd32(b, len, 16 + 4 * s, &ok), bo = 0;
        total += nxSecEff(b, len, so, &bo, &ok);   /* era: n do bloco 0 */
        if (!ok) return false;
    }
    if (total == 0 || total > 4000000) return false;

    StepRow* rows = (StepRow*)calloc((size_t)total, sizeof(StepRow));
    if (!rows) return false;

    memset(ch, 0, sizeof(*ch));
    ch->sectionIndex = sec;
    ch->delayDiv = 1000;
    ch->isNX10 = true;
    ch->panelCount = (cols == 5) ? STEP_PANELS_SINGLE : STEP_PANELS_DOUBLE;
    ch->rows = rows;
    /* nx2src CStep::Load: sem limite de blocos, usa o nBlock do arquivo. Um segmento por seccao no maximo. */
    ch->segments = (struct StepSegment*)calloc(nSec, sizeof(*ch->segments));
    if (!ch->segments) { free(rows); ch->rows = NULL; return false; }
    ch->segmentCap = nSec;
    ch->secRow = (uint32_t*)calloc(nSec, sizeof(uint32_t));   /* linha inicial de cada secao */
    if (!ch->secRow) { free(rows); free(ch->segments); ch->rows = NULL; ch->segments = NULL; return false; }

    uint32_t row0 = 0, nseg = 0, merged = 0, prevRow0 = 0;
    int notes = 0;
    for (uint32_t s = 0; s < nSec; s++) {
        ch->secRow[s] = row0;
        uint32_t so = rd32(b, len, 16 + 4 * s, &ok), bo0 = rd32(b, len, so + 4, &ok), bo = bo0;
        uint32_t n = nxSecEff(b, len, so, &bo, &ok);   /* bo = bloco que dita bpm/split/delay (maior ramo); n = linhas da secao */
        float bpm = rdf(b, len, bo + 4, &ok), delay = rdf(b, len, bo + 0xC, &ok), spd = rdf(b, len, bo + 0x10, &ok);
        /* nx2src Step::Div: +0x18 char nBeatSplit, +0x19 pad, +0x1A char _beatsPerMeasure, +0x1B char bmFlags
         * (bSmooth = 1). Antes lia u16 em +0x18/+0x1A e o flag entrava em beatPerMeasure (D02: 260). */
        float bpl = rdf(b, len, bo + 8, &ok);
        uint16_t split = 0, meas = 0, smooth = 0;
        if (bo + 0x1C > len) ok = false;
        if (!ok) break;
        split = b[bo + 0x18]; meas = b[bo + 0x1A]; smooth = b[bo + 0x1B] & 1;
        /* linhas do bloco 0 (ramo padrao), levadas a grade de n linhas da secao (identico ao antigo quando n == n do bloco 0) */
        nxFillBranch(b, len, bo0, cols, rd32(b, len, bo0 + 0x1C, &ok), n, &rows[row0], &ok, &notes);
        if (!ok) break;
        int32_t d = (int32_t)(delay + (delay >= 0 ? 0.5f : -0.5f));
        /* step.cpp:87..97 (CStep::Load): Speed < 0 -> sem vao de delay (Stop) e Speed = -Speed */
        uint8_t stop = (spd < 0.0f) ? 1 : 0;
        if (spd < 0.0f) spd = -spd;
        int32_t sp = (int32_t)(spd * 1000.0f + 0.5f);

        /* mescla com o anterior se for identico e sem delay (o jogo guarda ate STEP_MAX_BLOCK_Y segmentos) */
        if (nseg > 0 && d == 0 &&
            ch->segments[nseg - 1].bpm == bpm && ch->segments[nseg - 1].beatSplit == split &&
            ch->segments[nseg - 1].beatPerMeasure == meas && ch->segments[nseg - 1].speed == sp &&
            ch->segments[nseg - 1].bpl == bpl && ch->segments[nseg - 1].smooth == smooth &&
            ch->segments[nseg - 1].stopFlag == stop) {
            ch->segments[nseg - 1].rowCount += n;
            merged++;
        } else if (nseg < nSec) {
            ch->segments[nseg].bpm = bpm; ch->segments[nseg].beatSplit = split; ch->segments[nseg].beatPerMeasure = meas;
            ch->segments[nseg].delay = d; ch->segments[nseg].rowStart = row0; ch->segments[nseg].rowCount = n;
            ch->segments[nseg].speed = sp; ch->segments[nseg].stopFlag = stop;
            ch->segments[nseg].bpl = bpl; ch->segments[nseg].smooth = (uint8_t)smooth;
            nseg++;
        } else {
            ch->segments[nseg - 1].rowCount += n;   /* estourou: o resto fica no ultimo (log abaixo) */
            merged++;
        }
        if (s_nxMission) {
            uint32_t M = rd32(b, len, so, &ok);
            if (ok && M > 1) nxAddDivPage(b, len, so, M, row0, prevRow0, cols, n, ch);
        }
        prevRow0 = row0;
        row0 += n;
    }
    if (!ok || nseg == 0) { free(rows); free(ch->segments); free(ch->secRow); ch->rows = NULL; ch->segments = NULL; ch->secRow = NULL; return false; }

    ch->rowCount = row0;
    ch->secCount = nSec;
    ch->segmentCount = nseg;
    ch->bpm = ch->segments[0].bpm;
    ch->beatSplit = ch->segments[0].beatSplit;
    ch->beatPerMeasure = ch->segments[0].beatPerMeasure;
    ch->delay = ch->segments[0].delay;
    ch->hasSplit = nseg > 1;
    ch->totalNotes = notes;
    if (nSec > nseg) Log_Print("NX10: %u secoes -> %u segmentos (%u mescladas)\n", nSec, nseg, merged);
    return true;
}

/* dir = ".../STEP/<id>" (sem barra final) */
bool Step_LoadNX(const char* dir, StepSong* song)
{
    memset(song, 0, sizeof(StepSong));
    s_nxMission = strstr(dir, "/EF") != NULL || strstr(dir, "\\EF") != NULL;   /* so os charts de missao tem notas falsas/escondidas */
    for (size_t m = 0; m < sizeof(k_nxModes) / sizeof(k_nxModes[0]); m++) {
        char p[1024];
        snprintf(p, sizeof(p), "%s/%s.NX", dir, k_nxModes[m].name);
        FILE* f = fopen(p, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        uint8_t* buf = (sz > 0) ? (uint8_t*)malloc((size_t)sz) : NULL;
        bool rd = buf && fread(buf, 1, (size_t)sz, f) == (size_t)sz;
        fclose(f);
        if (rd && song->chartCount < 9 && nxParse(buf, (size_t)sz, k_nxModes[m].sec, &song->charts[song->chartCount])) {
            StepChart* c = &song->charts[song->chartCount];
            Log_Print("NX10: %s -> secao %d, %u linhas, %u segmentos, %d notas, bpm %.2f\n",
                      p, c->sectionIndex, c->rowCount, c->segmentCount, c->totalNotes, c->bpm);
            song->chartCount++;
        } else {
            Log_Print("NX10: falha ao ler '%s'\n", p);
        }
        free(buf);
    }
    return song->chartCount > 0;
}

/* true se existe pelo menos um .NX no diretorio do chart (STEP/<id>/) */
bool Step_NXExists(const char* dir)
{
    for (size_t m = 0; m < sizeof(k_nxModes) / sizeof(k_nxModes[0]); m++) {
        char p[1024];
        snprintf(p, sizeof(p), "%s/%s.NX", dir, k_nxModes[m].name);
        FILE* f = fopen(p, "rb");
        if (f) { fclose(f); return true; }
    }
    return false;
}
