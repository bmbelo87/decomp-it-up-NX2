/* Porte de X1Rus src/testbga.cpp (starfield). Lógica preservada;
 * S3D* trocado pelas chamadas OpenGL equivalentes. */
#include "pumpy.h"
#include "testbga.h"
#include <SDL.h>
#include <stdlib.h>
#include <time.h>

///// Sobre o plano de fundo
#define ZMAX        800
#define ZMIN        -100
#define STAR_COUNT  200

#define random(x) (rand() % x)

typedef struct
{
	int PosX, PosY;
	int CurZ;
	int OldX, OldY;
	int Type;
	float Color[3];
} STAR;

static STAR Star[STAR_COUNT];

static int CenterX = 0, CenterY = 0;
static int StepZ;

/* O original chamava DrawStar() uma vez por quadro de render, e o render era 60 fps. No port o vsync acompanha o monitor (120/144 Hz) e as
 * estrelas andavam 2x+ mais rapido. Agora MoveStars e um TICK de 60 Hz (relogio do SDL) que so GRAVA o que o original plotava (ponto branco
 * na posicao antiga, ponto colorido na nova); DrawStar replota o que foi gravado a cada quadro. Type e Color sao copiados porque NewStars
 * (InitStar) os sorteia de novo logo depois do tick, antes do desenho. */
#define STAR_TICK_SEC (1.0 / 60.0)
static int    RecWX[STAR_COUNT], RecWY[STAR_COUNT], RecWT[STAR_COUNT];
static int    RecCX[STAR_COUNT], RecCY[STAR_COUNT], RecCT[STAR_COUNT];
static float  RecCol[STAR_COUNT][3];
static char   RecColOn[STAR_COUNT];
static int    RecValid;                 /* ja existe um tick gravado */
static double TickAcc;                  /* tempo acumulado, em s */
static Uint64 TickLast;                 /* SDL_GetPerformanceCounter da ultima chamada; 0 = ainda nao iniciado */

static void InitStar( int no )
{
	Star[no].PosX  = random( 800 ) - 400;
	Star[no].PosY  = random( 600 ) - 300;
	Star[no].CurZ  = 100 + random( ZMAX - 100 );
	Star[no].Color[0] = random(255) / 255.0f;
	Star[no].Color[1] = random(255) / 255.0f;
	Star[no].Color[2] = random(255) / 255.0f;
	Star[no].OldX = CenterX + Star[no].PosX;
	Star[no].OldY = CenterY + Star[no].PosY;
	Star[no].Type = random(5);
}

/* Type != 0: 1 ponto; Type == 0: cruz de 5 pontos (como no original) */
static void PlotStar( int x, int y, int type )
{
	glBegin(GL_POINTS);
		glVertex2i( x, y );
		if (!type)
		{
			glVertex2i( x-1, y );
			glVertex2i( x+1, y );
			glVertex2i( x, y+1 );
			glVertex2i( x, y-1 );
		}
	glEnd();
}

static void MoveStars( void )
{
	int i, NewX, NewY;
	long scale;

	if(random(2))
	{
		if(random(2)) CenterX++;
		else CenterX--;
		if(random(2)) CenterY++;
		else CenterY--;
	}

	for ( i = 0; i < STAR_COUNT; i++ )
	{
		Star[i].CurZ -= StepZ;
		scale = ((long)-ZMIN * 100) / ( Star[i].CurZ - ZMIN );

		NewX =(int)( CenterX + Star[i].PosX * scale / 100);
		NewY =(int)( CenterY + Star[i].PosY * scale / 100);

		/* era: glColor3f( 1,1,1 ); PlotStar( OldX, OldY, Type );  (plotava aqui, uma vez por quadro de render) */
		RecWX[i] = Star[i].OldX; RecWY[i] = Star[i].OldY; RecWT[i] = Star[i].Type;

		Star[i].OldX = NewX;
		Star[i].OldY = NewY;

		if(NewX < 639 && NewX > 1 && NewY < 479 && NewY > 1) ;
		else Star[i].CurZ = -20;

		if ( Star[i].CurZ > -10 )
		{
			/* era: glColor3fv( Color ); PlotStar( OldX, OldY, Type ); */
			RecColOn[i] = 1;
			RecCX[i] = Star[i].OldX; RecCY[i] = Star[i].OldY; RecCT[i] = Star[i].Type;
			RecCol[i][0] = Star[i].Color[0]; RecCol[i][1] = Star[i].Color[1]; RecCol[i][2] = Star[i].Color[2];
		}
		else RecColOn[i] = 0;
	}
	RecValid = 1;
}

static void NewStars( void )
{
	int i;

	for (i=0;i<STAR_COUNT;i++) if(Star[i].CurZ<-10)	InitStar(i);
}

void InitS( void )
{
	int i;

	srand((unsigned)time(NULL));

	CenterX = 320;
	CenterY = 240;
	StepZ = 5;
	RecValid = 0; TickAcc = 0.0; TickLast = 0;   /* relogio e gravacao recomecam */

	for ( i = 0; i < STAR_COUNT; i++ )
	{
		InitStar(i);
	}
}

void DrawStar(void)
{
	/* Não assumir estado GL: salva/restaura textura e cor */
	/* ticks de 60 Hz devidos desde a ultima chamada (no maximo 4: depois de um HITCH nao ha rajada). O limiar fica 2 ms abaixo de
	 * 1/60 s para o jitter do vsync de 60 Hz nao pular nem duplicar tick; o excesso volta como saldo negativo e se compensa. */
	Uint64 now = SDL_GetPerformanceCounter();
	if (TickLast) {
		TickAcc += (double)(now - TickLast) / (double)SDL_GetPerformanceFrequency();
		if (TickAcc > 4.0 * STAR_TICK_SEC) TickAcc = 4.0 * STAR_TICK_SEC;
	}
	TickLast = now;
	if (!RecValid) { MoveStars(); NewStars(); }   /* primeiro quadro: ja sai com estrelas */
	while (TickAcc >= STAR_TICK_SEC - 0.002) {
		MoveStars();
		NewStars();
		TickAcc -= STAR_TICK_SEC;
	}

	glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);
	glDisable(GL_TEXTURE_2D);
	for (int i = 0; i < STAR_COUNT; i++) {
		glColor3f( 1.0f, 1.0f, 1.0f );
		PlotStar( RecWX[i], RecWY[i], RecWT[i] );
		if (RecColOn[i]) {
			glColor3fv( RecCol[i] );
			PlotStar( RecCX[i], RecCY[i], RecCT[i] );
		}
	}
	glColor3f (1.0f, 1.0f, 1.0f );
	glPopAttrib();
}
