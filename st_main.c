/* st_main.c -- status bar */

#include "doomdef.h"
#include "st_main.h"
#include "v_font.h"
#include "st_inter.h"
#include <stdio.h>
#include "o_local.h"
#include "r_local.h"
#include "mars.h"
#include "p_camera.h"
#include "marshw.h"

stbar_t	*stbar;
int stbar_tics;

static short stbarframe;
static short   stbar_y;

static short score, time, rings_yellow, rings_red;
static short snums; // Numbers
static short timecolon; // : for TIME
static short face, livex;
static short go_game, go_over;

// Special stage
static short narrow1;
static short narrow9;
static short nbrackt;
static short nbrackl;
static short nbrackr;
static short nbrackb;
static short nrng1;
static short nsshud;
static short chaos;

jagobj_t *narrow9_jagobj = NULL;
jagobj_t *nbrackt_jagobj = NULL;
jagobj_t *nbrackl_jagobj = NULL;
jagobj_t *nbrackr_jagobj = NULL;
jagobj_t *nbrackb_jagobj = NULL;
jagobj_t *nrng1_jagobj = NULL;
jagobj_t *nsshud_jagobj = NULL;
jagobj_t *chaos_jagobj = NULL;

static short ltzz_blue_lump, chev_blue_lump, lt_blue_lump;
static short ltzz_red_lump, chev_red_lump, lt_red_lump;
static uint16_t titlecard_x_offset;

#ifndef MARS
byte		*sbartop;
#endif

#ifndef MARS
//#define ST_EraseBlock EraseBlock
#endif

//static void ST_EraseBlock(int x, int y, int width, int height);

/*
====================
=
= ST_Init
=
= Locate and load all needed graphics
====================
*/

void ST_Init (void)
{
	V_FontInit();

	stbar = Z_Malloc(sizeof(*stbar)*MAXPLAYERS, PU_STATIC);

	score = W_CheckNumForName("STTSCORE");
	time = W_CheckNumForName("STTTIME");
	rings_yellow = W_CheckNumForName("STTRINGS");
	rings_red = W_CheckNumForName("STTRRING");
	snums = W_CheckNumForName("STTNUM0");
	timecolon = W_CheckNumForName("STTCOLON");
	face = W_CheckNumForName("STFACE");
	livex = W_CheckNumForName("STLIVEX");
	go_game = W_CheckNumForName("SLIDGAME");
	go_over = W_CheckNumForName("SLIDOVER");

	// Special stage
	narrow1 = W_CheckNumForName("NARROW1");
	narrow9 = W_CheckNumForName("NARROW9");
	nbrackt = W_CheckNumForName("NBRACKT");
	nbrackl = W_CheckNumForName("NBRACKL");
	nbrackr = W_CheckNumForName("NBRACKR");
	nbrackb = W_CheckNumForName("NBRACKB");
	nrng1 = W_CheckNumForName("NRNG1");
	nsshud = W_CheckNumForName("NSSHUD");
	chaos = W_CheckNumForName("CHAOS1");

	ltzz_blue_lump = W_CheckNumForName("LTZZTEXT");
	chev_blue_lump = W_CheckNumForName("CHEVBLUE");
	lt_blue_lump = W_CheckNumForName("LTACTBLU");
	ltzz_red_lump = W_CheckNumForName("LTZZWARN");
	chev_red_lump = W_CheckNumForName("CHEVRED");
	lt_red_lump	= W_CheckNumForName("LTACTRED");
}

void ST_ForceDraw(void)
{
	stbarframe = 0;
	ST_Ticker();
}

typedef struct
{
	int phase;
	int counter;
} mbrown_t;

mbrown_t mbrownState;

/*================================================== */
/* */
/*  Init this stuff EVERY LEVEL */
/* */
/*================================================== */
void ST_InitEveryLevel(void)
{
	int		i, p;
	int		numplayers;

	stbarframe = 0;

	numplayers = 0;
	for (i = 0; i < MAXPLAYERS; i++)
		numplayers += playeringame[i] ? 1 : 0;

	D_memset(stbar, 0, sizeof(stbar[0])*MAXPLAYERS);

	for (p = 0; p < numplayers; p++)
	{
		stbar_t* sb = &stbar[p];
		sb->score = 0;
	}
	stbar_tics = 0;

	mbrownState.phase = 0;
}

/*
====================
=
= ST_Ticker
=
====================
*/
void MBrownSequenceTicker();

static void ST_Ticker_(stbar_t* sb)
{
	player_t* p;
	int			pnum = sb - &stbar[0];

#ifdef MARS
	// double-buffered renderer on MARS
	if ((stbarframe & 1) == 1)
		return;
#endif

	p = &players[pnum];

	sb->rings = p->health - 1;
	sb->score = p->score;
	sb->lives = p->lives;
	sb->exiting = p->exiting;
	sb->deadTimer = p->deadTimer;

	if (sb->intermission)
	{
		Y_Ticker();
		return;
	}

	if (gamemapinfo.mapNumber < SSTAGE_START || gamemapinfo.mapNumber > SSTAGE_END)
	{
		if (sb->exiting >= 4*TICRATE && !sb->intermission)
		{
			Y_StartIntermission(p);
			sb->intermission = true;
		}
	}
	else if (sb->exiting >= 4*TICRATE)
	{
		gameaction = ga_specialstageexit;
	}

	if (mbrownState.phase > 0)
		MBrownSequenceTicker();
}

void ST_Ticker(void)
{
	int	p = splitscreen ? 0 : consoleplayer;
	int e = splitscreen ? MAXPLAYERS : consoleplayer + 1;

	while (p < e)
	{
		if (playeringame[p])
			ST_Ticker_(&stbar[p]);
		p++;
	}

	stbarframe++;
	stbar_tics++;
}

/*
====================
=
= ST_DrawTitleCard
=
====================
*/

static void ST_DrawTitleCard()
{
#ifdef OST_BLURNESS
	return;
#endif
	short ltzz_lump;
	short chev_lump;
	short lt_lump;

	if (gamemapinfo.act == 3) {
		ltzz_lump = ltzz_red_lump;
		chev_lump = chev_red_lump;
		lt_lump = lt_red_lump;
	}
	else {
		ltzz_lump = ltzz_blue_lump;
		chev_lump = chev_blue_lump;
		lt_lump = lt_blue_lump;
	}

	if (gametic < 30)
	{
		if (gamemapinfo.mapNumber >= SSTAGE_START && gamemapinfo.mapNumber <= SSTAGE_END)
			DrawFillRect(0, 0, 320, viewportHeight, COLOR_WHITE);
		else
			DrawFillRect(0, 0, 320, viewportHeight, COLOR_BLACK);
	}

	if (gametic < 16) {
		// Title card moving into the frame.

		if (gametic == 1) {
			titlecard_x_offset = 160;
			int width = V_GetStringWidth(&titleFont, gamemapinfo.name);
			if (width > 186) {
				titlecard_x_offset += (width - 186); // Move graphics away from the left edge.
			}
		}

		DrawScrollingBanner(ltzz_lump, (gametic-16) << 4, gametic << 1);

		DrawScrollingChevrons(chev_lump, 16 + ((gametic-16) << 4), -gametic << 1);

		if (gamemapinfo.act >= 1 && gamemapinfo.act <= 3) {
			DrawJagobjLump(lt_lump, titlecard_x_offset + 70-24 + ((16 - gametic) << 5), 78 - ((16 - gametic) << 5), NULL, NULL);
			V_DrawValueLeft(&titleNumberFont, titlecard_x_offset + 70 + ((16 - gametic) << 5), 102-4, gamemapinfo.act);
		}
		V_DrawStringRight(&titleFont, titlecard_x_offset + 68 - ((16 - gametic) << 5), 78, gamemapinfo.name);
		V_DrawStringLeft(&titleFont, titlecard_x_offset + ((16 - gametic) << 5), 102, "Zone");
	}
	else
#ifndef OST_BLACKNESS
	 if (gametic < 80)
#endif
	 {
		// Title card at rest in the frame.

		DrawScrollingBanner(ltzz_lump, 0, gametic << 1);

		DrawScrollingChevrons(chev_lump, 16, -gametic << 1);

		if (gamemapinfo.act >= 1 && gamemapinfo.act <= 3) {
			DrawJagobjLump(lt_lump, titlecard_x_offset + 68-24, 78, NULL, NULL);

			V_DrawValueLeft(&titleNumberFont, titlecard_x_offset + 68, 102-4, gamemapinfo.act);
		}
		V_DrawStringRight(&titleFont, titlecard_x_offset + 68, 78, gamemapinfo.name);
		V_DrawStringLeft(&titleFont, titlecard_x_offset, 102, "Zone");
	}
#ifndef OST_BLACKNESS
	else {
		// Title card moving out of the frame.
		DrawScrollingBanner(ltzz_lump, (80-gametic) << 4, gametic << 1);

		DrawScrollingChevrons(chev_lump, 16 + ((80-gametic) << 4), -gametic << 1);

		if (gamemapinfo.act >= 1 && gamemapinfo.act <= 3) {
			jagobj_t *lt_obj = (jagobj_t*)W_POINTLUMPNUM(lt_lump);
			VINT lt_y = 78 + ((gametic - 80) << 5);
			VINT lt_height = lt_y + lt_obj->height > viewportHeight
					? lt_obj->height - ((lt_y + lt_obj->height) - viewportHeight)
					: lt_obj->height;
			if (lt_height > 0) {
				DrawJagobj3(lt_obj, titlecard_x_offset + 68-24 - ((gametic - 80) << 5), lt_y, 0, 0,
						lt_obj->width, lt_height, 320, I_OverwriteBuffer());
			}
			
			V_DrawValueLeft(&titleNumberFont, titlecard_x_offset + 68 - ((gametic - 80) << 5), 102-4, gamemapinfo.act);
		}
		V_DrawStringRight(&titleFont, titlecard_x_offset + 68 + ((gametic - 80) << 5), 78, gamemapinfo.name);
		V_DrawStringLeft(&titleFont, titlecard_x_offset - ((gametic - 80) << 5), 102, "Zone");
	}
#endif

	if ((viewportNum & 1) == VIEWPORT_H32) {
		clear_h32_borders = 2;
	}
}

/*
====================
=
= ST_Drawer
=
====================
*/

const fixed_t hud_upscale[5] = {
//	431440,
	383502,
//	340891,
//	303014,
	269346,
//	239418,
//	212816,
	189170,
//	168151,
//	149468,
	132860,
//	118098,
//	104976,
	93312,
//	82944,
//	73728
};

static void ST_Drawer_ (stbar_t* sb)
{
#ifdef OST_BLACKNESS
	ST_DrawTitleCard();
	return;
#endif

#ifdef SKYDEBUG
	V_DrawStringRightWithColormap(&menuFont, 280, 12, "SCROLL A:", YELLOWTEXTCOLORMAP);
	V_DrawStringRightWithColormap(&menuFont, 280, 24, "SCROLL B:", YELLOWTEXTCOLORMAP);
	V_DrawStringRightWithColormap(&menuFont, 280, 36, "COPPER:", YELLOWTEXTCOLORMAP);
	V_DrawStringRightWithColormap(&menuFont, 280, 56, "PALETTE:", YELLOWTEXTCOLORMAP);
	V_DrawStringRightWithColormap(&menuFont, 280, 68, "TILES:", YELLOWTEXTCOLORMAP);
	V_DrawStringRightWithColormap(&menuFont, 280, 80, "METADATA:", YELLOWTEXTCOLORMAP);
	V_DrawValueLeft(&menuFont, 288, 12, load_sky_lump_scroll_a);
	V_DrawValueLeft(&menuFont, 288, 24, load_sky_lump_scroll_b);
	V_DrawValueLeft(&menuFont, 288, 36, load_sky_lump_copper);
	V_DrawValueLeft(&menuFont, 288, 56, load_sky_lump_palette);
	V_DrawValueLeft(&menuFont, 288, 68, load_sky_lump_tiles);
	V_DrawValueLeft(&menuFont, 288, 80, load_sky_lump_metadata);
#endif

	if (gametic <= 88 && !(gamemapinfo.mapNumber >= SSTAGE_START && gamemapinfo.mapNumber <= SSTAGE_END)) {
		ST_DrawTitleCard();
	}
	else if (gamemapinfo.mapNumber >= SSTAGE_START && gamemapinfo.mapNumber <= SSTAGE_END)
	{
		if (gametic < 120)
		{
			char getSpheres[16];
			D_snprintf(getSpheres, sizeof(getSpheres), "GET %d SPHERES", gamemapinfo.spheresNeeded);
			V_DrawStringCenterWithColormap(&menuFont, 160, viewportHeight/2, getSpheres, YELLOWTEXTCOLORMAP);
		}

		// Special stage HUD
#ifndef HIDE_HUD

		// Bracket (top)
		if (nbrackt_jagobj != NULL) {
			DrawJagobj(nbrackt_jagobj, 16+2, 2);
			DrawJagobj(nbrackt_jagobj, 72+2, 2);
			DrawJagobj(nbrackt_jagobj, 272+2, 2);
		}
		else {
			DrawJagobjLump(nbrackt, 16+2, 2, NULL, NULL);
			DrawJagobjLump(nbrackt, 72+2, 2, NULL, NULL);
			DrawJagobjLump(nbrackt, 272+2, 2, NULL, NULL);
		}

		// Bracket (left)
		if (nbrackl_jagobj != NULL) {
			DrawJagobj(nbrackl_jagobj, 16, 2+3);
			DrawJagobj(nbrackl_jagobj, 72, 2+3);
			DrawJagobj(nbrackl_jagobj, 272, 2+3);
		}
		else {
			DrawJagobjLump(nbrackl, 16, 2+3, NULL, NULL);
			DrawJagobjLump(nbrackl, 72, 2+3, NULL, NULL);
			DrawJagobjLump(nbrackl, 272, 2+3, NULL, NULL);
		}

		// Bracket (right)
		if (nbrackr_jagobj != NULL) {
			DrawJagobj(nbrackr_jagobj, 16+28, 2+3);
			DrawJagobj(nbrackr_jagobj, 72+28, 2+3);
			DrawJagobj(nbrackr_jagobj, 272+28, 2+3);
		}
		else {
			DrawJagobjLump(nbrackr, 16+28, 2+3, NULL, NULL);
			DrawJagobjLump(nbrackr, 72+28, 2+3, NULL, NULL);
			DrawJagobjLump(nbrackr, 272+28, 2+3, NULL, NULL);
		}

		// Bracket (bottom)
		if (nbrackb_jagobj != NULL) {
			DrawJagobj(nbrackb_jagobj, 16+2, 2+29);
			DrawJagobj(nbrackb_jagobj, 72+2, 2+29);
			DrawJagobj(nbrackb_jagobj, 272+2, 2+29);
		}
		else {
			DrawJagobjLump(nbrackb, 16+2, 2+29, NULL, NULL);
			DrawJagobjLump(nbrackb, 72+2, 2+29, NULL, NULL);
			DrawJagobjLump(nbrackb, 272+2, 2+29, NULL, NULL);
		}

		// Blue sphere icon
		if (nsshud_jagobj != NULL) {
			DrawJagobj(nsshud_jagobj, 24, 10);
		}
		else {
			DrawJagobjLump(nsshud, 24, 10, NULL, NULL);
		}

		// Ring icon
		if (nrng1_jagobj != NULL) {
			DrawJagobj(nrng1_jagobj, 280, 11);
		}
		else {
			DrawJagobjLump(nrng1, 280, 11, NULL, NULL);
		}

		// Chaos emerald icon
		if (chaos_jagobj != NULL) {
			DrawJagobj(chaos_jagobj, 77, 7);
		}
		else {
			DrawJagobjLump(chaos+(gamemapinfo.mapNumber - SSTAGE_START), 77, 7, NULL, NULL);
		}

		// Arrow (left side)
		DrawJagobjLump(narrow1 + ((gametic/2) & 3), 40, 7, NULL, NULL);

		// Arrow (right side)
		if (narrow9_jagobj != NULL) {
			DrawJagobj(narrow9_jagobj, 240, 7);
		}
		else {
			DrawJagobjLump(narrow9, 240, 7, NULL, NULL);
		}

		V_DrawValueCenter(&hudNumberFont, 260, 14, totalitems - sb->rings);
		V_DrawValueCenter(&hudNumberFont, 60, 14, gamemapinfo.spheresNeeded);

		V_DrawStringCenter(&menuFont, 160, 6, "TIME LEFT");
#endif
		const int delaytime = 3*TICRATE;
		int playTime = players[0].playTime - delaytime + TICRATE;
		if (sb->exiting) {
			playTime -= (sb->exiting - 1);
		}
		int timeLeft = (gamemapinfo.timeLimit - playTime + (TICRATE-1))/TICRATE;
		if (timeLeft < 0)
			timeLeft = 0;
		else if (timeLeft > gamemapinfo.timeLimit/TICRATE)
			timeLeft = gamemapinfo.timeLimit/TICRATE;
#ifndef HIDE_HUD
		if (timeLeft > 9) {
			V_DrawValueCenter(&hudNumberFont, 160, 18, timeLeft);
		}
		else if (timeLeft >= 0) {
			int size_index = sb->exiting ? 0 : (((playTime<<5) / 15) & 63);
			fixed_t size_scale = FRACUNIT + (2048 * (63 - size_index));
			DrawScaledJagobj(
					hudNumberFont.charCache[timeLeft],
					160-8+(size_index>>2)-(size_index>>3),
					18+(size_index>>3),
					size_scale,
					size_scale,
					I_OverwriteBuffer());
		}
#endif

		// Not the best thing to do gamelogic inside of the draw routine,
		// but trying to keep things simple.
		if (timeLeft == 0 && !players[0].exiting && stagefailed)
		{
			// Time up!
			S_StartSound(NULL, sfx_s3k_b2);

			for (int p = 0; p < MAXPLAYERS; p++)
			{
				players[p].exiting = 1;

				if (playeringame[p])
					players[p].mo->momx = players[p].mo->momy = players[p].mo->momz = 0;
			}
		}

		if (players[0].exiting > 3*TICRATE)
		{
			fadetime = (TICRATE/3) - (5*TICRATE - players[0].exiting);
			if (fadetime > TICRATE/3)
				fadetime = TICRATE/3;
		}

		//CONS_Printf("free_memory: %d", free_memory);	//DLG: Remove me!
	}
	else
	{
//		CONS_Printf("skyOffsetY: %d", -(vd.viewz >> 16) - (((signed int)vd.aimingangle) >> 22));	//DLG: Remove me!
//		CONS_Printf("legacy_emulator: %d", legacy_emulator);	//DLG: Remove me!

#ifndef HIDE_HUD
#ifdef INPUTDEBUG
		V_DrawValueLeft(&menuFont, 160+(8*0x0), 12, (ticrealbuttons >> 0x1F) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x1), 12, (ticrealbuttons >> 0x1E) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x2), 12, (ticrealbuttons >> 0x1D) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x3), 12, (ticrealbuttons >> 0x1C) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x4), 12, (ticrealbuttons >> 0x1B) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x5), 12, (ticrealbuttons >> 0x1A) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x6), 12, (ticrealbuttons >> 0x19) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x7), 12, (ticrealbuttons >> 0x18) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0x8), 12, (ticrealbuttons >> 0x17) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0x9), 12, (ticrealbuttons >> 0x16) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0xA), 12, (ticrealbuttons >> 0x15) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0xB), 12, (ticrealbuttons >> 0x14) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xC), 12, (ticrealbuttons >> 0x13) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xD), 12, (ticrealbuttons >> 0x12) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xE), 12, (ticrealbuttons >> 0x11) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xF), 12, (ticrealbuttons >> 0x10) & 1);

		V_DrawValueLeft(&menuFont, 160+(8*0x0), 24, (ticrealbuttons >> 0xF) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x1), 24, (ticrealbuttons >> 0xE) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x2), 24, (ticrealbuttons >> 0xD) & 1);
		V_DrawValueLeft(&menuFont, 160+(8*0x3), 24, (ticrealbuttons >> 0xC) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x4), 24, (ticrealbuttons >> 0xB) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x5), 24, (ticrealbuttons >> 0xA) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x6), 24, (ticrealbuttons >> 0x9) & 1);
		V_DrawValueLeft(&menuFont, 168+(8*0x7), 24, (ticrealbuttons >> 0x8) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0x8), 24, (ticrealbuttons >> 0x7) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0x9), 24, (ticrealbuttons >> 0x6) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0xA), 24, (ticrealbuttons >> 0x5) & 1);
		V_DrawValueLeft(&menuFont, 176+(8*0xB), 24, (ticrealbuttons >> 0x4) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xC), 24, (ticrealbuttons >> 0x3) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xD), 24, (ticrealbuttons >> 0x2) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xE), 24, (ticrealbuttons >> 0x1) & 1);
		V_DrawValueLeft(&menuFont, 184+(8*0xF), 24, (ticrealbuttons >> 0x0) & 1);

		V_DrawStringRightWithColormap(&menuFont, 256, 36, "AX:", YELLOWTEXTCOLORMAP);
		V_DrawStringRightWithColormap(&menuFont, 256, 48, "AY:", YELLOWTEXTCOLORMAP);
		V_DrawStringRightWithColormap(&menuFont, 256, 60, "AT:", YELLOWTEXTCOLORMAP);

		if (ticrealanalogx < 0) {
			V_DrawStringRight(&menuFont, 264, 36, "-");
		}
		if (ticrealanalogy < 0) {
			V_DrawStringRight(&menuFont, 264, 48, "-");
		}
		if (ticrealanalogt < 0) {
			V_DrawStringRight(&menuFont, 264, 60, "-");
		}

		V_DrawValueLeft(&menuFont, 272, 36, D_abs(ticrealanalogx));
		V_DrawValueLeft(&menuFont, 272, 48, D_abs(ticrealanalogy));
		V_DrawValueLeft(&menuFont, 272, 60, D_abs(ticrealanalogt));
#endif //INPUTDEBUG

		const int delaytime = gamemapinfo.act == 3 ? 2*TICRATE : 3*TICRATE;
		int playTime = players[0].playTime - delaytime + TICRATE;
		if (sb->exiting) {
			playTime -= (sb->exiting - 1);
		}
		if (sb->deadTimer) {
			playTime -= (sb->deadTimer - 1);
		}
		if (playTime < 0)
			playTime = 0;

		const int minutes = playTime/(60*TICRATE);
		const int seconds = (playTime/(TICRATE))%60;

		if (!optionsMenuOn || (screenpos <= ms_game)) {
			if (gametic < 94) {
				const int interval = gametic-89;
				const int offset_x = 16 + ((6-interval) << 3);
				DrawScaledJagobj(W_POINTLUMPNUM(score), offset_x, 10+((6-interval)<<1), hud_upscale[gametic-89], hud_upscale[gametic-89], I_OverwriteBuffer());
				DrawScaledJagobj(W_POINTLUMPNUM(time), offset_x, 26+((6-interval)<<2), hud_upscale[gametic-89], hud_upscale[gametic-89], I_OverwriteBuffer());
				DrawScaledJagobj(W_POINTLUMPNUM(rings_yellow), offset_x, 42+((6-interval)<<3), hud_upscale[gametic-89], hud_upscale[gametic-89], I_OverwriteBuffer());
			}
			else {
				DrawJagobjLump(score, 16, 10, NULL, NULL);
				V_DrawValuePaddedRight(&hudNumberFont, 16 + 120, 10, sb->score, 0);
				DrawJagobjLump(time, 16, 26, NULL, NULL);
				V_DrawValuePaddedRight(&hudNumberFont, 72, 26, minutes, 0);
				DrawJagobjLump(timecolon, 72, 26, NULL, NULL);
				V_DrawValuePaddedRight(&hudNumberFont, 72+8+16, 26, seconds, 2);
				if (sb->rings <= 0 && (gametic & 4))
					DrawJagobjLump(rings_red, 16, 42, NULL, NULL);
				else
					DrawJagobjLump(rings_yellow, 16, 42, NULL, NULL);
				V_DrawValuePaddedRight(&hudNumberFont, 96, 42, sb->rings, 0);
				DrawJagobjLump(face, 16, viewportHeight-24, NULL, NULL);
				V_DrawStringLeftWithColormap(&menuFont, 16 + 20, viewportHeight-24, "SONIC", YELLOWTEXTCOLORMAP);
				DrawJagobjLump(livex, 16 + 22, viewportHeight-16+2, NULL, NULL);
				V_DrawValuePaddedRight(&menuFont, 16 + 58, viewportHeight-16, sb->lives, 0);
			}
		}
#endif
	}

#ifndef HIDE_HUD

#ifdef SHOW_COORDINATES
	V_DrawValueLeft(&menuFont, 320-112, 12, (players[0].mo->x >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-112, 20, (players[0].mo->y >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-112, 28, (players[0].mo->z >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-112, 36, (players[0].mo->angle >> 16) & 0xFFFF);

	V_DrawValueLeft(&menuFont, 320-64, 12, (camera.x >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-64, 20, (camera.y >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-64, 28, (camera.z >> 16) & 0xFFFF);
	V_DrawValueLeft(&menuFont, 320-64, 36, (camera.angle >> 16) & 0xFFFF);
#endif

#if defined(REC_INPUT_DEMO) || defined(REC_POS_DEMO)
	if (IsDemoModeType(DemoMode_Recording)) {
		V_DrawStringRightWithColormap(&menuFont, 320 - 16, 168, "RECORDING", YELLOWTEXTCOLORMAP);
	}
#endif

	if (sb->lives == 0 && sb->deadTimer > 3*TICRATE)
	{
		int gameStartX = -85;
		int overStartX = 320;
		int gameX = 160 - 85 - 8;
		int overX = 160 + 8;
		int timelength = 3*TICRATE + TICRATE/2;
		int timesize = timelength - 3*TICRATE;
		if (sb->deadTimer < timelength)
		{
			int timepassed = timesize - (timelength - sb->deadTimer);
			gameX = gameStartX + (((gameX - gameStartX)/timesize) * timepassed);
			overX = overStartX + (((overX - overStartX)/timesize) * timepassed);
		}

		int gameoverY = (viewportHeight >> 1) - 12;
		DrawJagobjLump(go_game, gameX, gameoverY, NULL, NULL);
		DrawJagobjLump(go_over, overX, gameoverY, NULL, NULL);

		if ((viewportNum & 1) == VIEWPORT_H32) {
			clear_h32_borders = 2;
		}
	}

	if (sb->intermission)
		Y_IntermissionDrawer();
#endif
}

static char consoleMsg[128];
static VINT consoleMsgTics = 0;
static boolean consoleCenter = false;

void MBrownSequenceStart()
{
	if (!clearedGame)
		return;

	camBossMobj = P_SpawnMobj(1680 << FRACBITS, 4352 << FRACBITS, 768 << FRACBITS, MT_MBROWN);
	mbrownState.phase = 1;
	mbrownState.counter = TICRATE;
	CONS_Printf("You again!");
	consoleCenter = true;
}

void MBrownSequenceTicker()
{
	mbrownState.counter--;

	if (mbrownState.counter > 0)
		return;

	if (mbrownState.phase == 1)
	{
		CONS_Printf("Are you responsible...");
		consoleCenter = true;
		mbrownState.counter = TICRATE;
	}
	else if (mbrownState.phase == 2)
	{
		CONS_Printf("...for this pixellated mess!?");
		consoleCenter = true;
		mbrownState.counter = TICRATE;
	}
	else if (mbrownState.phase == 3)
	{
		CONS_Printf("Take a hike!");
		consoleCenter = true;
		mbrownState.counter = TICRATE;
	}
	else if (mbrownState.phase == 4)
	{
		CONS_Printf("In a forest.");
		consoleCenter = true;
		mbrownState.counter = TICRATE;
	}
	else if (mbrownState.phase == 5)
	{
		startmap = 10;
		gameaction = ga_warped;
	}

	mbrownState.phase++;
}

void CONS_Printf(char *msg, ...) 
{
	consoleCenter = false;
	if (stbar)
	{
		va_list ap;

		va_start(ap, msg);
		D_vsnprintf(consoleMsg, sizeof(consoleMsg), msg, ap);
		va_end(ap);

		consoleMsgTics = 4 * TICRATE;
	}
} 

void ST_Drawer(void)
{
	if (IsTitleScreen())
		return;

	if (debugmode == DEBUGMODE_NODRAW)
		return;

	int	p = splitscreen ? 0 : consoleplayer;
	int e = splitscreen ? MAXPLAYERS : consoleplayer + 1;
	int y[MAXPLAYERS];

	y[consoleplayer] = I_FrameBufferHeight();
	y[consoleplayer^1] = 0;

	while (p < e)
	{
#ifdef MARS
		stbar_y = y[p];
#else
		stbar_y = 0;
		bufferpage = sbartop;		/* draw into status bar overlay */
#endif

		if (playeringame[p])
			ST_Drawer_(&stbar[p]);
		p++;
	}

	if (consoleMsgTics)
	{
		if (consoleCenter)
			V_DrawStringCenter(&menuFont, 160, 90, consoleMsg);
		else
			V_DrawStringLeft(&menuFont, 8, 0, consoleMsg);
		
		consoleMsgTics--;

		if (consoleMsgTics <= 0)
			consoleCenter = false;
	}
}

#ifdef MARS
/*
void ST_EraseBlock(int x, int y, int width, int height)
{
	if (debugmode == DEBUGMODE_NODRAW)
		return;

	if (x & 1)
		x -= 1;
	if (width & 1)
		width -= 1;

	DrawJagobj3(sbar, x, stbar_y + y, x, y, width, height, 320, I_FrameBuffer());
}*/

#endif
