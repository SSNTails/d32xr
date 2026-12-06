#include "doomdef.h"
#include "f_story.h"
#include "v_font.h"
#include "marshw.h"
#include "r_local.h"

//boolean test_always_zoom = false;
//fixed_t test_x_zoom = 0;
//fixed_t test_y_zoom = 0;
//fixed_t test_x_pos = 0;
//fixed_t test_y_pos = 0;

boolean transitionInProgress = false;
boolean transitionDirection = 0;
int8_t transitionCount = 0;
int currentPhase = 0;
int currentScene = 0;

short sceneFrameCount = 0;
short phaseFrameCount = 0;

#ifdef STORYDEBUG
int last_bgm_sync_command = 0;
#endif

typedef struct
{
	int16_t x, y;
} coord_t;

static void ExpandRectToInclude(coord_t bounds[2], const coord_t rect[2], boolean *hasBounds)
{
	if (!*hasBounds)
	{
		bounds[0] = rect[0];
		bounds[1] = rect[1];
		*hasBounds = true;
		return;
	}

	if (rect[0].x < bounds[0].x)
		bounds[0].x = rect[0].x;
	if (rect[0].y < bounds[0].y)
		bounds[0].y = rect[0].y;
	if (rect[1].x > bounds[1].x)
		bounds[1].x = rect[1].x;
	if (rect[1].y > bounds[1].y)
		bounds[1].y = rect[1].y;
}

typedef struct
{
    int16_t x, y;
    int16_t width, height;
} rect_t;

typedef struct storyscene_s
{
	VINT transitionOutHeight;
	VINT picLump;
	jagobj_t *background;
	VINT backgroundX;
	VINT backgroundY;
    const char *text;
    int16_t textPos; // Position in the string of how far along the text has been printed
    int16_t textCharDelayTics; // Number of tics to wait before incrementing textPos
    int16_t textCharDelayCounter; // Decrement this. When it hits zero, textPos++
    int16_t postTextDelay; // Number of tics to wait after printing all text before transitioning to the next scene
	int16_t preTextDelay; // Number of tics to wait before beginning text printing
    rect_t textBox; // Bounding box to print text inside
	int16_t curTextPosX;
	int16_t curTextPosY;
	int16_t drawText; // Flag to indicate that the text should be drawn this frame

	void (*init)(struct storyscene_s *self);
    void (*tic)(struct storyscene_s *self);
    void (*draw)(struct storyscene_s *self);
	void (*stop)(struct storyscene_s *self);
} storyscene_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *satellite;
	VINT picSatellite;
	fixed_t satX, satY, satZ;
	VINT prevSatX[2], prevSatY[2];
	fixed_t prevSatZ[2];
} scene_1_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *asteroid;
	jagobj_t *appear;
} scene_4_t;

typedef struct
{
	storyscene_t scene;
	VINT picRadar;
	VINT picSweep;
	jagobj_t *radar;
	jagobj_t *sweep;
	jagobj_t *radWave[4];
	jagobj_t *actBar[4];
	jagobj_t *warning;
	jagobj_t *blip;
	int blipShift;
	int animationCounter;
} scene_5_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *flicker[3];
	jagobj_t *stache[2];
	jagobj_t *metal;
	jagobj_t *noflash;
	fixed_t metalX, metalY;
	boolean talking;
	int stacheCounter;
	int flickerCounter;
} scene_6_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *sleep[3]; // SLEEP2, SLEEP3, SLEEP4
	int sleepCounter; // For eye animation
	int blendDrawCount;
} scene_7_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *crosshair;
	jagobj_t *targetAcquired;
	jagobj_t *gfzMountainText;
	jagobj_t *compass;
	jagobj_t *bar;
	jagobj_t *bottomLeftInd[4];
	jagobj_t *left;
	jagobj_t *right;
	int barAnim;
	int acquiredWidth;
	int gfzWidth;
	int slideCount;
	fixed_t crosshairScale;
} scene_8_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *sonic;
	jagobj_t *aura;
	jagobj_t *zoom[14];
	coord_t zoomCoords[14];
	fixed_t sonicPosX;
	fixed_t sonicPosY;
	fixed_t sonicScale;
	fixed_t auraScale;
	coord_t previousBgRect[2][2];
	boolean hasPreviousBgRect[2];
	int16_t zoomStartDelay;
	int16_t zoomChangeInterval;
	int16_t zoomCurIndex;
	int16_t sonicCounter;
	int16_t auraCounter;
} scene_9_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *briteEggBg;
	jagobj_t *darkEggBg;
	VINT briteEgg[2];
	VINT darkEgg[2];
	fixed_t eggScale;
	jagobj_t *runGrass;
	jagobj_t *knux[2];
	jagobj_t *runPeel[4];
	jagobj_t *sonic[2];
	jagobj_t *tails[2];
	int bgScrollCount;
	int groundScrollCount;
	int sonicAnimCount;
	coord_t sonicPos;
	coord_t tailsPos;
	coord_t knuxPos;
} scene_10_t;

typedef struct 
{
	storyscene_t scene;
} scene_11_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *talk[4];
	int talkCounter;
} scene_12_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *egg[2];
	jagobj_t *jettA[2];
	jagobj_t *jettB[2];
	jagobj_t *steam;
} scene_13_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *sonic;
	jagobj_t *jettA[2];
	jagobj_t *jettB[2];
	jagobj_t *tails[2];
	coord_t sonicPos;
	coord_t tailsPos;
	coord_t jettPos;
	fixed_t sonicScale;
	fixed_t tailsScale;
	fixed_t jettScale;
} scene_13_a_t;

typedef struct
{
	storyscene_t scene;
	jagobj_t *sonic;
	jagobj_t *jettA[2];
	jagobj_t *jettB[2];
	jagobj_t *tails[2];
	jagobj_t *boom[6];
	coord_t sonicPos;
	coord_t tailsPos;
	coord_t jettPos;
	coord_t boomPos;
	int boomIndex;
	fixed_t sonicScale;
	fixed_t tailsScale;
	fixed_t jettScale;
	fixed_t boomScale;
} scene_13_b_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *talk[4];
	int talkCounter;
} scene_14_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *soniceyes;
	jagobj_t *talk[4];
	boolean eyesOpen;
	int talkCounter;
} scene_15_t;

typedef struct 
{
	storyscene_t scene;
	jagobj_t *stalk[2];
	jagobj_t *ttalk[2];
	boolean sonicTalking; // Otherwise, draw nothing (waiting for Tails to finish)
	int sTalkCounter;
	int tTalkCounter;
} scene_16_t;

typedef struct
{
	storyscene_t scene;
} scene_2_t, scene_3_t;

//#define NUMSCENES 12
#define NUMSCENES	18
storyscene_t *introScenes[NUMSCENES];

// TODO: belongs elsewhere as a utility function - can often be calculated at runtime.
uint16_t RGBto15bpp(uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t r5 = r >> 3;
	uint8_t g5 = g >> 3;
	uint8_t b5 = b >> 3;

	/* Pack: p bbbbb ggggg rrrrr */
	uint16_t word =
		((uint16_t)b5 << 10) |
		((uint16_t)g5 << 5) |
		r5;

	// Non-cyan pixels should be marked high-priority.
	if (!(b == 255 && g == 255 && r == 0))
		word |= 0x8000;

	return word;
}

/*
void DebugControls()
{
	if ((ticrealbuttons & BT_ACTION_MODE) && !(oldticrealbuttons & BT_ACTION_MODE)) {
		test_always_zoom ^= true;
	}

	if (ticrealbuttons & BT_ACTION_START) {
		test_always_zoom = false;
		test_x_pos = 0;
		test_y_pos = 0;
		test_x_zoom = 0;
		test_y_zoom = 0;
	}

	if (ticrealanalogx == 0 && ticrealanalogy == 0) {
		if (ticrealbuttons & BT_ACTION_UP) {
			test_y_pos -= 0x40000;
		}
		else if (ticrealbuttons & BT_ACTION_DOWN) {
			test_y_pos += 0x40000;
		}

		if (ticrealbuttons & BT_ACTION_LEFT) {
			test_x_pos -= 0x40000;
		}
		else if (ticrealbuttons & BT_ACTION_RIGHT) {
			test_x_pos += 0x40000;
		}
	}
	else {
		if (D_abs(ticrealanalogx) > 0x1F || (D_abs(ticrealanalogy) > 0x1F && D_abs(ticrealanalogx) > 0x0F)) {
			test_x_pos += (ticrealanalogx << 10);
		}

		if (D_abs(ticrealanalogy) > 0x1F || (D_abs(ticrealanalogx) > 0x1F && D_abs(ticrealanalogy) > 0x0F)) {
			test_y_pos += (ticrealanalogy << 10);
		}
	}

	if (ticrealanalogt == 0) {
		if (ticrealbuttons & BT_ACTION_CAMLEFT) {
			test_x_zoom -= 0x1800;
			test_y_zoom -= 0x1800;
		}
		else if (ticrealbuttons & BT_ACTION_CAMRIGHT) {
			test_x_zoom += 0x1800;
			test_y_zoom += 0x1800;
		}
	}
	else if (ticrealanalogt > 0x1F) {
		test_x_zoom += ((ticrealanalogt-0x1F) << 6);
		test_y_zoom += ((ticrealanalogt-0x1F) << 6);
	}
	else if (ticrealanalogt < -0x1F) {
		test_x_zoom += ((ticrealanalogt+0x1F) << 6);
		test_y_zoom += ((ticrealanalogt+0x1F) << 6);
	}

	if (test_x_zoom < -0xFE00) {
		test_x_zoom = -0xFE00;
	}
	else if (test_x_zoom > 0xFFFFFF) {
		test_x_zoom = 0xFFFFFF;
	}

	if (test_y_zoom < -0xFE00) {
		test_y_zoom = -0xFE00;
	}
	else if (test_y_zoom > 0xFFFFFF) {
		test_y_zoom = 0xFFFFFF;
	}
}
*/


void NextScene()
{
	introScenes[currentScene]->stop(introScenes[currentScene]);

	currentScene++;
	//if (currentScene >= NUMSCENES) // We're done. How to signal?
	//	currentScene = currentScene-1;

	if (currentScene < NUMSCENES) {
		currentPhase = 0;
		introScenes[currentScene]->init(introScenes[currentScene]);
	}

	sceneFrameCount = 0;
	phaseFrameCount = 0;

	// A transition or something?
	StartTransition();
}

void NextPhase()
{
	currentPhase++;

	phaseFrameCount = 0;
}

void TIC_Text(storyscene_t *scene)
{
	if (scene->preTextDelay > 0)
	{
		scene->preTextDelay--;
		if (scene->preTextDelay <= 0)
			scene->drawText = 2; // Start drawing text

		return;
	}

	// If not at the end of the string, run the char counter
	if (scene->text[scene->textPos] != '\0')
	{
		scene->textCharDelayCounter--;
		if (scene->textCharDelayCounter <= 0)
		{
			scene->textCharDelayCounter = scene->textCharDelayTics;

			char c = scene->text[scene->textPos];
			if (c == 0x20) // Space
				scene->curTextPosX += menuFont.spaceWidthSize;
			else if (c == '\n') // Newline
			{
				scene->curTextPosX = 0;
				scene->curTextPosY += menuFont.verticalOffset;
			}
			else if (c >= menuFont.minChar && c <= menuFont.maxChar)
			{
				if (menuFont.fixedWidth)
					scene->curTextPosX += menuFont.fixedWidthSize;
				else
				{
					jagobj_t *charObj = menuFont.charCache[c - menuFont.lumpStartChar];
					if (charObj != NULL)
						scene->curTextPosX += charObj->width;
					else
						scene->curTextPosX += menuFont.fixedWidthSize;
				}
			}

			scene->textPos++;
			scene->drawText = 2;
		}
	}
	/*else // We're at the end
	{
		if (scene->postTextDelay > 0)
			scene->postTextDelay--;

		if (scene->postTextDelay <= 0)
			NextScene();
	}*/
}

void DrawText(storyscene_t *scene)
{
    // Common function to handle drawing the text, including how much of it to draw
	char c = scene->text[scene->textPos];

	if (c == '\0')
		return;

	// Constantly draw the last character in the string.
	if (scene->drawText > 0)
	{
		V_DrawChar_15bpp(&menuFont, scene->textBox.x + scene->curTextPosX, scene->textBox.y + scene->curTextPosY, c);
		scene->drawText--;
	}
}

void StartTransition(void) {
	transitionCount = 8;
	transitionDirection = 0;
	transitionInProgress = true;
}

void RunTransition(void) {
	if (transitionDirection == 0) {
		if (transitionCount >= 0) {
			TransitionOut();
			if (transitionCount == -1) {
				transitionDirection = 1;
			}
		}
	}
	else if (transitionCount < 8) {
		TransitionIn();
		if (transitionCount == 8) {
			transitionInProgress = false;
		}
	}
}

void TransitionOut(void) {
	transitionCount--;

	int transitionOutHeight = introScenes[currentScene]->transitionOutHeight;
	pixel_t *framebuffer;

	if (transitionCount >= 0) {
		framebuffer = I_FrameBuffer() + (transitionCount * 320);

		for (int section = transitionCount; section < transitionOutHeight; section += 8) {
			for (int x=0; x < 320; x += 4) {
				*framebuffer++ = 0;
				*framebuffer++ = 0;
				*framebuffer++ = 0;
				*framebuffer++ = 0;
			}
			framebuffer += (7 * 320);
		}
	}

	if (transitionCount < 7) {
		framebuffer = I_FrameBuffer() + ((transitionCount+1) * 320);

		for (int section = transitionCount+1; section < transitionOutHeight; section += 8) {
			for (int x=0; x < 320; x += 4) {
				*framebuffer++ = 0;
				*framebuffer++ = 0;
				*framebuffer++ = 0;
				*framebuffer++ = 0;
			}
			framebuffer += (7 * 320);
		}
	}
}

void TransitionIn(void) {
	transitionCount++;

	jagobj_t *background = introScenes[currentScene]->background;
	int backgroundX = introScenes[currentScene]->backgroundX;
	int backgroundY = introScenes[currentScene]->backgroundY;

	for (int section = transitionCount; section < background->height; section += 8) {
		DrawJagobj3_15bpp(
			background,
			backgroundX,
			backgroundY + section,
			0,
			section,
			background->width,
			1,
			320,
			true,
			I_FrameBuffer()
		);
	}

	if (transitionCount > 0) {
		for (int section = transitionCount-1; section < background->height; section += 8) {
			DrawJagobj3_15bpp(
				background,
				backgroundX,
				backgroundY + section,
				0,
				section,
				background->width,
				1,
				320,
				true,
				I_FrameBuffer()
			);
		}
	}
}

void Scene_1_Init(scene_1_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
	scene->satellite = W_CacheLumpNum(scene->picSatellite, PU_LEVEL);
	scene->satX = (24<<16);
	scene->satY = (32<<16);
	scene->satZ = (1<<16);

	scene->prevSatX[0] = 0;
	scene->prevSatX[1] = 0;
	scene->prevSatY[0] = 0;
	scene->prevSatY[1] = 0;
	scene->prevSatZ[0] = 0;
	scene->prevSatZ[1] = 0;
}

void Scene_1_Tick(scene_1_t *scene)
{
	TIC_Text(&scene->scene);

	scene->satX += (finesine(2048 - (sceneFrameCount<<1)) >> 2);
	scene->satY -= (finesine(2048 - (sceneFrameCount<<2)) >> 5);
	scene->satZ -= 96 - (sceneFrameCount >> 4) - (sceneFrameCount >> 5);
}

void Scene_1_Draw(scene_1_t *scene)
{
	if (sceneFrameCount <= 2) {
		// Draw background
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}
	else {
		// Draw background fragment
		if (scene->prevSatZ[1] != 0) {
			int width = (int)FixedMul((fixed_t)(scene->satellite->width << FRACBITS), scene->prevSatZ[1]) >> FRACBITS;
			int height = (int)FixedMul((fixed_t)(scene->satellite->height << FRACBITS), scene->prevSatZ[1]) >> FRACBITS;

			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->prevSatX[1],
				scene->prevSatY[1],
				scene->prevSatX[1],
				scene->prevSatY[1],
				width,
				height,
				320,
				false,
				I_FrameBuffer()
			);
		}
	}

	// Draw satellite drifting overtop
	DrawScaledJagobj_15bpp(
		scene->satellite,
		(scene->satX >> 16) & 0x1FF,
		(scene->satY >> 16) & 0xFF,
		scene->satZ,
		scene->satZ,
		true,
		I_FrameBuffer()
	);

	// Keep track of the previous two satellite positions for clearing it on new frames.
	scene->prevSatX[1] = scene->prevSatX[0];
	scene->prevSatY[1] = scene->prevSatY[0];
	scene->prevSatZ[1] = scene->prevSatZ[0];

	scene->prevSatX[0] = (scene->satX >> 16) & 0x1FF;
	scene->prevSatY[0] = (scene->satY >> 16) & 0xFF;
	scene->prevSatZ[0] = scene->satZ;

	DrawText(&scene->scene);
}

void Scene_1_Stop(scene_1_t *scene)
{
	// Free any resources
	Z_Free(scene->satellite);
	Z_Free(scene->scene.background);
}

void Scene_2_Init(scene_2_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
}

void Scene_2_Tick(scene_2_t *scene)
{
	TIC_Text(&scene->scene);
}

void Scene_2_Draw(scene_2_t *scene)
{
	if (sceneFrameCount <= 2) {
		// Draw background
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);

}

void Scene_2_Stop(scene_2_t *scene)
{
	// Free any resources
	Z_Free(scene->scene.background);
}

void Scene_3_Init(scene_3_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
}

void Scene_3_Tick(scene_3_t *scene)
{
	TIC_Text(&scene->scene);
}

void Scene_3_Draw(scene_3_t *scene)
{
	if (sceneFrameCount <= 2) {
		// Draw background
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);
}

void Scene_3_Stop(scene_3_t *scene)
{
	// Free any resources
	Z_Free(scene->scene.background);
}

void Scene_4_Init(scene_4_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->asteroid = W_CacheLumpName("ASTEROID", PU_LEVEL);
	scene->appear = W_CacheLumpName("ASTAPPR", PU_LEVEL);
}

void Scene_4_Tick(scene_4_t *scene)
{
	TIC_Text(&scene->scene);
}

void Scene_4_Draw(scene_4_t *scene)
{
	if (sceneFrameCount <= 2) {
		// Draw background
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}
	else if (sceneFrameCount < 46) {
		// Entrance of the asteroid
		const int asteroidX = 280 - (scene->asteroid->width >> 1);
		const int asteroidY = 48 - (scene->asteroid->height >> 1);
		const int appearOriginX = 280;
		const int appearOriginY = 48;

		if (sceneFrameCount < 36) {
			// Appear glow
			fixed_t sizeMul = FRACUNIT - ((36 - sceneFrameCount) << 12);
			fixed_t objSize = scene->appear->width * sizeMul;
			DrawScaledJagobj_15bppBlend(
				scene->appear,
				appearOriginX - (objSize >> 17),
				appearOriginY - (objSize >> 17),
				sizeMul,
				sizeMul,
				3, //4 - ((sceneFrameCount-20) >> 2),
				true,
				I_FrameBuffer()
			);
		}

		if (sceneFrameCount >= 44) {
			// Redraw background
			DrawJagobj3_15bpp(
				scene->scene.background,
				appearOriginX - (scene->appear->width >> 1),
				appearOriginY - (scene->appear->height >> 1),
				appearOriginX - (scene->appear->width >> 1),
				appearOriginY - (scene->appear->height >> 1),
				scene->appear->width,
				scene->appear->height,
				320,
				false,
				I_FrameBuffer()
			);

			// Asteroid (not rotating)
			DrawJagobj3_15bpp(
				scene->asteroid,
				asteroidX,
				asteroidY,
				0,
				0,
				scene->asteroid->width,
				scene->asteroid->height,
				320,
				true,
				I_FrameBuffer()
			);
		}
		else if (sceneFrameCount >= 28) {
			// Fade in asteroid
			DrawScaledJagobj_15bppBlend(
				scene->asteroid,
				asteroidX + ((44 - sceneFrameCount) >> 1),
				asteroidY + ((44 - sceneFrameCount) >> 1),
				FRACUNIT - ((44 - sceneFrameCount) << 10),
				FRACUNIT - ((44 - sceneFrameCount) << 10),
				4 - ((sceneFrameCount-28) >> 2),
				true,
				I_FrameBuffer()
			);
		}
	}
	else /*if (sceneFrameCount >= 46)*/ {
		const int asteroidX = 280 - ((sceneFrameCount-46) >> 2);
		const int asteroidY = 48;
		const angle_t asteroidAngle = ((((sceneFrameCount-46) << 4) + ((sceneFrameCount-46) << 3)) & 0x1FFF);

		// Redraw background
		DrawJagobj3_15bpp(
			scene->scene.background,
			asteroidX - 29,
			asteroidY - 28,
			asteroidX - 29,
			asteroidY - 28,
			29*2,
			28*2,
			320,
			false,
			I_FrameBuffer()
		);

		// Move asteroid (rotating)
		DrawRotatedJagobj_15bpp(
			scene->asteroid,
			asteroidX,
			asteroidY,
			asteroidAngle,
			true,
			true,
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);
}

void Scene_4_Stop(scene_4_t *scene)
{
	// Free any resources
	Z_Free(scene->appear);
	Z_Free(scene->asteroid);
	Z_Free(scene->scene.background);
}

void Scene_5_Init(scene_5_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
	scene->radar = W_CacheLumpNum(scene->picRadar, PU_LEVEL);
	scene->sweep = W_CacheLumpNum(scene->picSweep, PU_LEVEL);

	scene->radWave[0] = W_CacheLumpName("RADWAVE1", PU_LEVEL);
	scene->radWave[1] = W_CacheLumpName("RADWAVE2", PU_LEVEL);
	scene->radWave[2] = W_CacheLumpName("RADWAVE3", PU_LEVEL);
	scene->radWave[3] = W_CacheLumpName("RADWAVE4", PU_LEVEL);
	scene->actBar[0] = W_CacheLumpName("ACTBAR1", PU_LEVEL);
	scene->actBar[1] = W_CacheLumpName("ACTBAR2", PU_LEVEL);
	scene->actBar[2] = W_CacheLumpName("ACTBAR3", PU_LEVEL);
	scene->actBar[3] = W_CacheLumpName("ACTBAR4", PU_LEVEL);
	scene->warning = W_CacheLumpName("ANOMALY", PU_LEVEL);
	scene->blip = W_CacheLumpName("RADBLIP", PU_LEVEL);

	scene->blipShift = 6; // <= 5 means it draws

	S_StartSound(NULL, sfx_s3k_5f);
}

void Scene_5_Tick(scene_5_t *scene)
{
	TIC_Text(&scene->scene);

	if ((sceneFrameCount & 7) == 0)
	{
		scene->animationCounter++;
		if (scene->animationCounter > 3)
			scene->animationCounter = 0;
	}

	if (scene->blipShift < 6 && (phaseFrameCount & 3) == 0)
		scene->blipShift++;

	if (scene->blipShift >= 6)
		scene->blipShift = 6;

	if (currentPhase >= 1 && (phaseFrameCount & 127) == 0) // Just a test
		scene->blipShift = 0;

	if (currentPhase == 1 && phaseFrameCount == 0)
	{
		jagobj_t *swap = scene->scene.background;
		scene->scene.background = scene->radar;
		scene->radar = swap;
		scene->scene.backgroundX = 160 - (scene->scene.background->width >> 1);
		scene->scene.backgroundY = 128 - scene->scene.background->height;

		scene->sweep = W_CacheLumpNum(scene->picSweep, PU_LEVEL);
	}
}

void Scene_5_Draw(scene_5_t *scene)
{
	uint8_t displacement[] = { 2, 1, 3, 0 };

	if (sceneFrameCount < 26) {
		if (sceneFrameCount <= 2 || sceneFrameCount >= 24) {
			// Draw background
			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX,
				scene->scene.backgroundY,
				0,
				0,
				scene->scene.background->width,
				scene->scene.background->height,
				320,
				false,
				I_FrameBuffer()
			);
		}
		else {
			// Draw background shaking
			int verticalShift = displacement[(int)(sceneFrameCount & 3)];
			int bottomEdge = scene->scene.background->height - displacement[(int)(sceneFrameCount & 3)];

			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX,
				scene->scene.backgroundY,
				0,
				verticalShift,
				scene->scene.background->width,
				bottomEdge,
				320,
				false,
				I_FrameBuffer()
			);
			
			pixel_t *framebuffer = I_FrameBuffer() + (bottomEdge * 320);

			for (int i = 0; i < verticalShift; i++) {
				for (int x=0; x < 320; x += 4) {
					*framebuffer++ = 0;
					*framebuffer++ = 0;
					*framebuffer++ = 0;
					*framebuffer++ = 0;
				}
			}
		}
	}
	else if (currentPhase == 1) {
		if (phaseFrameCount <= 2) {
			if (phaseFrameCount == 0)
			{
				StartTransition();
			}
			else {
				// Clear to black
				pixel_t *framebuffer = I_FrameBuffer();

				for (int i = 0; i < (scene->scene.backgroundY + scene->scene.background->height); i++) {
					// Top
					for (int x=0; x < 320; x += 4) {
						*framebuffer++ = 0;
						*framebuffer++ = 0;
						*framebuffer++ = 0;
						*framebuffer++ = 0;
					}
				}

				// Draw radar screen
				DrawJagobj3_15bpp(
					scene->scene.background,
					scene->scene.backgroundX,
					scene->scene.backgroundY,
					0,
					0,
					scene->scene.background->width,
					scene->scene.background->height,
					320,
					true,
					I_FrameBuffer()
				);
			}
		}
		else {
			angle_t sweepAngle = 0x1FFF - (((phaseFrameCount << 6) + (phaseFrameCount << 5)) & 0x1FFF);
			// Draw radar sweep
			DrawRotatedJagobj_15bpp(
				scene->sweep,
				scene->scene.backgroundX + (scene->scene.background->width >> 1) - 1,
				scene->scene.backgroundY + (scene->scene.background->height >> 1),
				sweepAngle,
					false,
				true,
					I_FrameBuffer()
				);

			// Draw radar screen overlay
			int overlayWidth = scene->scene.background->width;
			int overlayHeight = scene->scene.background->height;
			int srcX = 0;
			int srcY = 0;

			if (sweepAngle < 0x800) {
				overlayWidth >>= 1;
				srcX = overlayWidth;

				if (sweepAngle == 0) {
					overlayHeight >>= 1;
					srcY = overlayHeight;
				}
			}
			else if (sweepAngle < 0x1000) {
				overlayHeight >>= 1;

				if (sweepAngle == 0x800) {
					overlayWidth >>= 1;
					srcX = overlayWidth;
				}
			}
			else if (sweepAngle < 0x1800) {
				overlayWidth >>= 1;

				if (sweepAngle == 0x1000) {
					overlayHeight >>= 1;
				}
			}
			else /*if (sweepAngle < 0x2000)*/ {
				overlayHeight >>= 1;
				srcY = overlayHeight;

				if (sweepAngle == 0x1800) {
					overlayWidth >>= 1;
				}
			}

			const int radarPosX = scene->scene.backgroundX;
			const int radarPosY = scene->scene.backgroundY;

			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX + srcX,
				scene->scene.backgroundY + srcY,
				srcX,
				srcY,
				overlayWidth,
				overlayHeight,
				320,
				true,
				I_FrameBuffer()
			);

			DrawJagobj3_15bpp(
				scene->actBar[scene->animationCounter],
				radarPosX + 5,
				radarPosY + 108,
				0, 0,
				scene->actBar[scene->animationCounter]->width,
				scene->actBar[scene->animationCounter]->height,
				320,
				false,
				I_FrameBuffer()
			);

			DrawJagobj3_15bpp(
				scene->radWave[scene->animationCounter],
				radarPosX + 108,
				radarPosY + 3,
				0, 0,
				scene->radWave[scene->animationCounter]->width,
				scene->radWave[scene->animationCounter]->height,
				320,
				false,
				I_FrameBuffer()
			);

			if (scene->animationCounter & 1)
			{
				DrawJagobj3_15bpp(
					scene->warning,
					radarPosX + 95,
					radarPosY + 113,
					0, 0,
					scene->warning->width,
					scene->warning->height,
					320,
					false,
					I_FrameBuffer()
				);
			}
			else
			{
				DrawFillRect_15bpp(radarPosX + 95, radarPosY + 113, scene->warning->width, scene->warning->height, 0x8000);
			}

			if (scene->blipShift <= 5)
			{
				DrawJagobj3_15bpp(
					scene->scene.background,
					scene->scene.backgroundX + 96,
					scene->scene.backgroundY + 32,
					96,
					32,
					scene->blip->width,
					scene->blip->height,
					320,
					true,
					I_FrameBuffer()
				);

				DrawScaledJagobj_15bppBlend(
					scene->blip,
					radarPosX + 96,
					radarPosY + 32,
					FRACUNIT, FRACUNIT,
					scene->blipShift, true, I_FrameBuffer()
				);
			}
		}
	}

	DrawText(&scene->scene);
}

void Scene_5_Stop(scene_5_t *scene)
{
	// Free any resources
	Z_Free(scene->blip);
	Z_Free(scene->warning);
	Z_Free(scene->actBar[3]);
	Z_Free(scene->actBar[2]);
	Z_Free(scene->actBar[1]);
	Z_Free(scene->actBar[0]);
	Z_Free(scene->radWave[3]);
	Z_Free(scene->radWave[2]);
	Z_Free(scene->radWave[1]);
	Z_Free(scene->radWave[0]);
	Z_Free(scene->sweep);
	Z_Free(scene->radar);
	Z_Free(scene->scene.background);
}

void Scene_6_Init(scene_6_t *scene)
{
	// Cache any graphics, etc.
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->flicker[0] = W_CacheLumpName("THKFLIK1", PU_LEVEL);
	scene->flicker[1] = W_CacheLumpName("THKFLIK2", PU_LEVEL);
	scene->flicker[2] = W_CacheLumpName("THKFLIK3", PU_LEVEL);
	scene->stache[0] = W_CacheLumpName("THKTALK1", PU_LEVEL);
	scene->stache[1] = W_CacheLumpName("THKTALK2", PU_LEVEL);
	scene->metal = W_CacheLumpName("THKMETAL", PU_LEVEL);
	scene->noflash = W_CacheLumpName("THFLASH", PU_LEVEL);
}

void Scene_6_Tick(scene_6_t *scene)
{
	int16_t lastTextPos = scene->scene.textPos;
	TIC_Text(&scene->scene);

	if (scene->scene.textPos != lastTextPos)
	{
		if (scene->scene.text[scene->scene.textPos] == '\xA7')
		{
			scene->talking = !scene->talking;
			scene->stacheCounter = 0;
			scene->scene.textPos++;
		}
	}

	if ((sceneFrameCount & 7) == 0)
		scene->stacheCounter++;

	if ((sceneFrameCount & 3) == 0)
	{
		scene->flickerCounter++;
		if (scene->flickerCounter > 2)
			scene->flickerCounter = 0;
	}
}

void Scene_6_Draw(scene_6_t *scene)
{
	if (sceneFrameCount < 2)
	{
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}
	else
	{
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX + 17,
			scene->scene.backgroundY + 6,
			17,
			6,
			scene->scene.background->width - 27,
			104 - 6,
			320,
			false,
			I_FrameBuffer()
		);
	}

	if ((sceneFrameCount & 7) < 4)
		DrawJagobj3_15bpp(
			scene->noflash,
			105,
			55,
			0,
			0,
			scene->noflash->width,
			scene->noflash->height,
			320,
			false,
			I_FrameBuffer()
		);

	jagobj_t *flicker = scene->flicker[scene->flickerCounter];
	DrawJagobj3_15bpp(
		flicker,
		50,
		6,
		0,
		0,
		flicker->width,
		flicker->height,
		320,
		true,
		I_FrameBuffer()
	);

	int metalY = scene->metalY + (finesine(sceneFrameCount<<5) >> 15);

	DrawJagobj3_15bpp(
		scene->metal,
		scene->metalX,
		metalY,
		0,
		0,
		scene->metal->width,
		scene->metal->height,
		320,
		true,
		I_FrameBuffer()
	);

	jagobj_t *stache = (scene->talking && (scene->stacheCounter & 1)) ? scene->stache[1] : scene->stache[0];
	DrawJagobj3_15bpp(
		stache,
		55,
		70,
		0,
		0,
		stache->width,
		stache->height,
		320,
		true,
		I_FrameBuffer()
	);

	DrawText(&scene->scene);
}

void Scene_6_Stop(scene_6_t *scene)
{
	// Free any resources
	Z_Free(scene->noflash);
	Z_Free(scene->metal);
	Z_Free(scene->stache[1]);
	Z_Free(scene->stache[0]);
	Z_Free(scene->flicker[2]);
	Z_Free(scene->flicker[1]);
	Z_Free(scene->flicker[0]);
	Z_Free(scene->scene.background);
}

void Scene_7_Init(scene_7_t *scene)
{
	scene->sleep[0] = W_CacheLumpName("SLEEP2", PU_LEVEL);
	scene->sleep[1] = W_CacheLumpName("SLEEP3", PU_LEVEL);
	scene->sleep[2] = W_CacheLumpName("SLEEP4", PU_LEVEL);
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);

	scene->sleepCounter = 0;
}

void Scene_7_Tick(scene_7_t *scene)
{
	TIC_Text(&scene->scene);

	if (currentPhase == 0)
	{
		if (phaseFrameCount >= 6 * 60)
		{
			NextPhase();
			Z_Free(scene->scene.background);
			scene->scene.background = W_CacheLumpName("SLEEP1D", PU_LEVEL);
		}
	}
	else if (currentPhase == 1) // Fade to dark
	{
		//if (scene->blendDrawCount > 8)
		//	NextPhase();
	}
	else if (currentPhase == 2) // Surprised
	{
		if ((sceneFrameCount & 31) == 0)
			scene->sleepCounter++;

		if (scene->sleepCounter >= 3)
			NextPhase();
	}
}

void Scene_7_Draw(scene_7_t *scene)
{
	if (currentPhase == 0 && sceneFrameCount < 2)
	{
		DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX,
				scene->scene.backgroundY,
				0,
				0,
				scene->scene.background->width,
				scene->scene.background->height,
				320,
				false,
				I_FrameBuffer()
			);
	}
	else if (currentPhase == 1) // Fade to dark.. we can just keep redrawing!
	{
		/*DrawJagobj_15bppBlendNomask(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			1,
			I_FrameBuffer());*/

		/*if (scene->blendDrawCount < (200/4)) {
			DitheredVerticalShadow_15bpp(I_FrameBuffer(), scene->blendDrawCount << 2, 4, true, false);
			for (int i=1; i < 4 && i <= scene->blendDrawCount; i++) {
				DitheredVerticalShadow_15bpp(I_FrameBuffer(), (scene->blendDrawCount-i) << 2, 4, true, true);
			}
			if ((scene->blendDrawCount >= 4)) {
				DitheredVerticalShadow_15bpp(I_FrameBuffer(), (scene->blendDrawCount-4) << 2, 4, false, true);
			}
		}*/

		const int offset = scene->blendDrawCount << 1;
		const int majorCount = scene->blendDrawCount >> 1;
		const int minorCount = scene->blendDrawCount & 1;
		const boolean displacement = (scene->blendDrawCount >> 1) & 1;
		const int intervalHeight = 2;

		if (majorCount < (200/4)) {
			DitheredVerticalShadow_15bpp(I_FrameBuffer(), offset, intervalHeight, displacement, !displacement);
			for (int i=1; i < 4 && i <= majorCount; i++) {
				DitheredVerticalShadow_15bpp(I_FrameBuffer(), offset - (i<<2), intervalHeight, displacement, !displacement);
			}

			if  (scene->blendDrawCount > 0) {
				DitheredVerticalShadow_15bpp(I_FrameBuffer(), offset-intervalHeight, intervalHeight, !displacement, displacement);
				for (int i=1; i < 4 && i <= majorCount - (1-minorCount); i++) {
					DitheredVerticalShadow_15bpp(I_FrameBuffer(), offset-intervalHeight - (i<<2), intervalHeight, !displacement, displacement);
				}
			}
		}

		scene->blendDrawCount++;
	}
	else if (currentPhase == 2) // Surprised
	{
		VINT x, y;
		if (scene->sleepCounter == 0)
		{
			x = 126;
			y = 4;
		}
		else if (scene->sleepCounter == 1)
		{
			x = 94;
			y = 1;
		}
		else // 2
		{
			x = 94;
			y = 1;
		}

		jagobj_t *gfx = scene->sleep[scene->sleepCounter];
		DrawJagobj3_15bpp(gfx, x, y, 0, 0,
			gfx->width, gfx->height,
			320, false, I_FrameBuffer());
	}

	DrawText(&scene->scene);
}

void Scene_7_Stop(scene_7_t *scene)
{
	// Free any resources
	Z_Free(scene->sleep[2]);
	Z_Free(scene->sleep[1]);
	Z_Free(scene->sleep[0]);
	Z_Free(scene->scene.background);
}

void Scene_8_Init(scene_8_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 68;
	scene->scene.backgroundY = 0;

	scene->crosshair = W_CacheLumpName("TGCROSSH", PU_LEVEL);
	scene->targetAcquired = W_CacheLumpName("TGACQ", PU_LEVEL);
	scene->gfzMountainText = W_CacheLumpName("TGGFZ", PU_LEVEL);
	scene->compass = W_CacheLumpName("TGCOMPAS", PU_LEVEL);
	scene->bar = W_CacheLumpName("TGBAR", PU_LEVEL);
	scene->bottomLeftInd[0] = W_CacheLumpName("TGBAR1", PU_LEVEL);
	scene->bottomLeftInd[1] = W_CacheLumpName("TGBAR2", PU_LEVEL);
	scene->bottomLeftInd[2] = W_CacheLumpName("TGBAR3", PU_LEVEL);
	scene->bottomLeftInd[3] = W_CacheLumpName("TGBAR4", PU_LEVEL);
	scene->left = W_CacheLumpName("TAILSPOI", PU_LEVEL);
	scene->right = W_CacheLumpName("CLIFFKNX", PU_LEVEL);
	scene->gfzWidth = 0;
	scene->acquiredWidth = 0;
}

void Scene_8_Tick(scene_8_t *scene)
{
	TIC_Text(&scene->scene);

	if ((sceneFrameCount & 7) == 0)
	{
		scene->barAnim++;
		if (scene->barAnim > 3)
			scene->barAnim = 0;		
	}

	if (currentPhase == 0 && phaseFrameCount > 120)
	{
		// Play sound
		NextPhase();
	}
	else if (currentPhase == 1)
	{
		scene->acquiredWidth++;
		if (scene->acquiredWidth > scene->targetAcquired->width)
			scene->acquiredWidth = scene->targetAcquired->width;

		if (phaseFrameCount > scene->targetAcquired->width)
			NextPhase();
	}
	else if (currentPhase == 2)
	{
		scene->gfzWidth++;
		if (scene->gfzWidth > scene->gfzMountainText->width)
			scene->gfzWidth = scene->gfzMountainText->width;

		if (phaseFrameCount > scene->gfzMountainText->width)
		{
			NextPhase();
			scene->crosshairScale = 8*FRACUNIT;
		}
	}
	else if (currentPhase == 3)
	{
		if (scene->crosshairScale > FRACUNIT)
			scene->crosshairScale -= FRACUNIT;

		if (scene->crosshairScale <= FRACUNIT)
		{
			scene->crosshairScale = FRACUNIT;
			NextPhase();
		}
	}
	else if (currentPhase == 4 && phaseFrameCount >= 60)
	{
		// Things!
		scene->slideCount++;
		if (scene->slideCount > 160)
			scene->slideCount = 160;
	}
}

void Scene_8_Draw(scene_8_t *scene)
{
	if (!(currentPhase == 4 && scene->slideCount >= 160))
	{
		if (sceneFrameCount < 2)
			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX,
				scene->scene.backgroundY,
				0,
				0,
				scene->scene.background->width,
				scene->scene.background->height,
				320,
				false,
				I_FrameBuffer()
			);
		else
			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX + 2,
				scene->scene.backgroundY + 114,
				2, 114,
				scene->bottomLeftInd[scene->barAnim]->width,
				scene->bottomLeftInd[scene->barAnim]->height,
				320,
				false,
				I_FrameBuffer()
			);

		if (currentPhase > 0)
		{
			if (scene->acquiredWidth > 0)
			{
				DrawJagobj3_15bpp(
					scene->targetAcquired,
					scene->scene.backgroundX + 2,
					scene->scene.backgroundY + 4,
					0, 0,
					scene->acquiredWidth,
					scene->targetAcquired->height,
					320,
					true,
					I_FrameBuffer()
				);
			}

			if (scene->gfzWidth > 0)
			{
				DrawJagobj3_15bpp(
					scene->gfzMountainText,
					scene->scene.backgroundX + 2,
					scene->scene.backgroundY + 10,
					0, 0,
					scene->gfzWidth,
					scene->gfzMountainText->height,
					320,
					true,
					I_FrameBuffer()
				);
			}

			DrawJagobj3_15bpp(
				scene->compass,
				scene->scene.backgroundX + 155,
				scene->scene.backgroundY + 98,
				0, 0,
				scene->compass->width,
				scene->compass->height,
				320,
				true,
				I_FrameBuffer()
			);
			
			DrawJagobj3_15bpp(
				scene->bottomLeftInd[scene->barAnim],
				scene->scene.backgroundX + 2,
				scene->scene.backgroundY + 114,
				0, 0,
				scene->bottomLeftInd[scene->barAnim]->width,
				scene->bottomLeftInd[scene->barAnim]->height,
				320,
				true,
				I_FrameBuffer()
			);

			if (currentPhase >= 3)
			{
				if (currentPhase >= 4)
				{
					if (phaseFrameCount < 2)
					{
						DrawJagobj3_15bpp(
							scene->scene.background,
							scene->scene.backgroundX,
							scene->scene.backgroundY,
							0,
							0,
							scene->scene.background->width,
							scene->scene.background->height,
							320,
							false,
							I_FrameBuffer()
						);

						// Clear outside area
						DrawFillRect_15bpp(0, 0, scene->scene.backgroundX, scene->scene.background->height, RGBto15bpp(0, 0, 0));
						DrawFillRect_15bpp(scene->scene.backgroundX + scene->scene.background->width, 0, 320 - scene->scene.background->width - scene->scene.backgroundX, scene->scene.background->height, RGBto15bpp(0, 0, 0));
					}
					
					if ((phaseFrameCount & 15) < 8)
					{
						DrawScaledJagobj_15bppBlendWithOrigin(
							scene->crosshair,
							scene->scene.backgroundX + (scene->scene.background->width / 2),
							scene->scene.backgroundY + (scene->scene.background->height / 2),
							scene->crosshair->width / 2,
							scene->crosshair->height / 2,
							scene->crosshairScale,
							scene->crosshairScale,
							1,
							true,
							I_FrameBuffer()
						);
					}
					else if (phaseFrameCount >= 2)
					{
						DrawJagobj3_15bpp(
							scene->scene.background,
							scene->scene.backgroundX + 68,
							scene->scene.backgroundY + 39,
							68, 39,
							scene->crosshair->width,
							scene->crosshair->height + 1,
							320,
							false,
							I_FrameBuffer()
						);
					}
				}
				else
					DrawScaledJagobj_15bppBlendWithOriginAndClipRect(
						scene->crosshair,
						scene->scene.backgroundX + (scene->scene.background->width / 2),
						scene->scene.backgroundY + (scene->scene.background->height / 2),
						scene->crosshair->width / 2,
						scene->crosshair->height / 2,
						scene->crosshairScale,
						scene->crosshairScale,
						1,
						true,
						0,
						0,
						320,
						128,
						I_FrameBuffer()
					);
			}
		}
	}

	if (currentPhase == 4)
	{
		DrawJagobj3_15bpp(scene->left,
			-160 + scene->slideCount, 
			0, 
			0, 
			0, 
			scene->left->width, 
			scene->left->height, 
			320, 
			false, 
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(scene->right, 
			320 - scene->slideCount, 
			0, 
			0, 
			0, 
			scene->right->width, 
			scene->right->height, 
			320, 
			false, 
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);
}

void Scene_8_Stop(scene_8_t *scene)
{
	// Free any resources
	Z_Free(scene->right);
	Z_Free(scene->left);
	Z_Free(scene->bottomLeftInd[3]);
	Z_Free(scene->bottomLeftInd[2]);
	Z_Free(scene->bottomLeftInd[1]);
	Z_Free(scene->bottomLeftInd[0]);
	Z_Free(scene->bar);
	Z_Free(scene->compass);
	Z_Free(scene->gfzMountainText);
	Z_Free(scene->targetAcquired);
	Z_Free(scene->crosshair);
	Z_Free(scene->scene.background);
}

void Scene_9_Init(scene_9_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->sonic = W_CacheLumpName("SPRSONIC", PU_LEVEL);
	scene->aura = W_CacheLumpName("SPRAURA", PU_LEVEL);

	for (int i = 1; i <= 14; i++)
	{
		char ln[12];
		D_snprintf(ln, 10, "SPRZ%02d", i);
		scene->zoom[i - 1] = W_CacheLumpName(ln, PU_LEVEL);
	}

	scene->zoomStartDelay = 2*TICRATE;
	scene->zoomChangeInterval = 4;
	scene->sonicScale = 0;
	scene->auraScale = 0;

	scene->sonicPosX = 234 << FRACBITS;
	scene->sonicPosY = 110 << FRACBITS;
	scene->hasPreviousBgRect[0] = false;
	scene->hasPreviousBgRect[1] = false;
}

void Scene_9_Tick(scene_9_t *scene)
{
	TIC_Text(&scene->scene);

	if (scene->zoomStartDelay)
	{
		scene->zoomStartDelay--;
		return;
	}

	if (scene->zoomCurIndex < 14)
	{
		if (scene->zoomChangeInterval)
		{
			if (--scene->zoomChangeInterval <= 0)
			{
				scene->zoomChangeInterval = 4;
				scene->zoomCurIndex++;

				if (scene->zoomCurIndex >= 14)
					S_StartSound(NULL, sfx_s3k_b1);
			}
		}

		return;
	}

	if (currentPhase == 0)
	{
		scene->auraScale += 1 << 12;
		scene->sonicScale = scene->auraScale;
		scene->sonicPosX -= 4 << 16; 
		scene->sonicPosY += 3 << 15;

		if (scene->sonicScale > FRACUNIT)
		{
			scene->sonicScale = FRACUNIT;
			scene->auraScale = FRACUNIT;
			scene->sonicPosX += 4 << 16; 
			scene->sonicPosY -= 3 << 15;
			NextPhase();
			scene->sonicCounter = 0;
		}
	}
	else if (currentPhase == 1)
	{
		scene->sonicCounter++;
		scene->sonicPosX -= 1 << 16;

		if (scene->sonicCounter > 4)
		{
			NextPhase();
			scene->sonicCounter = 0;
		}
	}
	else if (currentPhase == 2)
	{
		scene->sonicPosX -= 1 << 16;
		scene->sonicCounter++;

		if (scene->sonicCounter > 5)
		{
			scene->sonicCounter = 0;
			NextPhase();
		}
	}
	else if (currentPhase == 3)
	{
		scene->sonicScale += 10 << 10;
		scene->sonicPosX -= 8 << 16; 
		scene->sonicPosY += 5 << 15;
		scene->sonicCounter++;

		scene->sonicPosY -= FRACUNIT;

		if (scene->sonicCounter > 20)
			NextPhase(); // No drawing of Sonic
	}
}

void Scene_9_Draw(scene_9_t *scene)
{
	if (sceneFrameCount < 2)
	{
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}
	else if (scene->zoomCurIndex < 14)
	{
		// Lazy... just redraw the right half.
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX + (scene->scene.background->width / 2),
			scene->scene.backgroundY,
			(scene->scene.background->width / 2),
			0,
			scene->scene.background->width / 2,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	}

	if (scene->zoomStartDelay <= 0 && scene->zoomCurIndex < 14)
	{
		const int drawX = 182;
		const int drawY = 62;

		jagobj_t *zoom = scene->zoom[scene->zoomCurIndex];
		DrawJagobj3_15bpp(
			zoom,
			drawX + scene->zoomCoords[scene->zoomCurIndex].x,
			drawY + scene->zoomCoords[scene->zoomCurIndex].y,
			0,
			0,
			zoom->width,
			zoom->height,
			320,
			true,
			I_FrameBuffer()
		);
	}

	if (scene->zoomCurIndex >= 14)
	{
		const coord_t auraPos = { 234, 110 };
		const int backBuffer = Mars_BackBuffer();

		coord_t currentBgRect[2];
		boolean hasCurrentBgRect = false;

		if (currentPhase < 1)
		{
			DrawJagobj3_15bpp(
				scene->scene.background,
				scene->scene.backgroundX + 230,
				scene->scene.backgroundY + 84,
				230,
				84,
				320-230,
				scene->scene.background->height - 84,
				320,
				false,
				I_FrameBuffer()
			);
		}

		coord_t sonicRect[2];
		sonicRect[0].x = (scene->sonicPosX >> FRACBITS) - (FixedMul(64 << FRACBITS, scene->sonicScale) >> FRACBITS);
		sonicRect[0].y = (scene->sonicPosY >> FRACBITS) - (FixedMul(126 << FRACBITS, scene->sonicScale) >> FRACBITS);
		sonicRect[1].x = sonicRect[0].x + (FixedMul(scene->sonicScale, scene->sonic->width << FRACBITS) >> FRACBITS);
		sonicRect[1].y = sonicRect[0].y + (FixedMul(scene->sonicScale, scene->sonic->height << FRACBITS) >> FRACBITS);

		ExpandRectToInclude(currentBgRect, sonicRect, &hasCurrentBgRect);

		if (currentPhase <= 2)
		{
			coord_t auraRect[2];
			auraRect[0].x = auraPos.x - (FixedMul(93 << FRACBITS, scene->auraScale) >> FRACBITS);
			auraRect[0].y = auraPos.y - (FixedMul(92 << FRACBITS, scene->auraScale) >> FRACBITS);
			auraRect[1].x = auraRect[0].x + (FixedMul(scene->auraScale, scene->aura->width << FRACBITS) >> FRACBITS);
			auraRect[1].y = auraRect[0].y + (FixedMul(scene->auraScale, scene->aura->height << FRACBITS) >> FRACBITS);

			ExpandRectToInclude(currentBgRect, auraRect, &hasCurrentBgRect);
		}

		// Restore the last sprite area drawn into this backbuffer.
		if (scene->hasPreviousBgRect[backBuffer])
		{
			if (scene->previousBgRect[backBuffer][1].x - scene->previousBgRect[backBuffer][0].x > 0
				&& scene->previousBgRect[backBuffer][1].y - scene->previousBgRect[backBuffer][0].y > 0)
				DrawJagobj3_15bpp(
					scene->scene.background,
					scene->previousBgRect[backBuffer][0].x,
					scene->previousBgRect[backBuffer][0].y,
					scene->previousBgRect[backBuffer][0].x,
					scene->previousBgRect[backBuffer][0].y,
					scene->previousBgRect[backBuffer][1].x - scene->previousBgRect[backBuffer][0].x,
					scene->previousBgRect[backBuffer][1].y - scene->previousBgRect[backBuffer][0].y,
					320,
					false,
					I_FrameBuffer()
				);
		}

		scene->hasPreviousBgRect[backBuffer] = hasCurrentBgRect;
		if (hasCurrentBgRect)
		{
			scene->previousBgRect[backBuffer][0] = currentBgRect[0];
			scene->previousBgRect[backBuffer][1] = currentBgRect[1];
		}

		if (currentPhase < 4)
		{
			// Spring OUT!
			if (currentPhase == 2)
			{
				if (scene->sonicCounter < 5)
				{
					DrawScaledJagobj_15bppBlendWithOrigin(
						scene->aura, auraPos.x, auraPos.y, 93, 92, scene->auraScale, scene->auraScale, scene->sonicCounter + 1, true, I_FrameBuffer());
				}
			}
			else if (currentPhase < 2)
			{
				DrawScaledJagobj_15bppBlendWithOrigin(
					scene->aura, auraPos.x, auraPos.y, 93, 92, scene->auraScale, scene->auraScale, 1, true, I_FrameBuffer());
			}

			int sonicPosX = (scene->sonicPosX  - FixedMul(64 * FRACUNIT, scene->sonicScale)) >> 16;
			int sonicPosY = (scene->sonicPosY - FixedMul(126 * FRACUNIT, scene->sonicScale)) >> 16;
			if (scene->sonicScale == FRACUNIT)
			{
				DrawJagobj3_15bpp(
					scene->sonic,
					sonicPosX,
					sonicPosY,
					0, 0,
					scene->sonic->width,
					scene->sonic->height,
					320,
					true,
					I_FrameBuffer()
				);
			}
			else
			{
				DrawScaledJagobj_15bpp(
					scene->sonic,
					sonicPosX,
					sonicPosY,
					scene->sonicScale,
					scene->sonicScale,
					true,
					I_FrameBuffer()
				);
			}
		}
	}

	DrawText(&scene->scene);
}

void Scene_9_Stop(scene_9_t *scene)
{
	// Free any resources
	for (int i = 14-1; i >= 1-1; i--) {
		Z_Free(scene->zoom[i]);
	}

	Z_Free(scene->aura);
	Z_Free(scene->sonic);
	Z_Free(scene->scene.background);
}

void Scene_10_Init(scene_10_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
	scene->runGrass = W_CacheLumpName("RUNGRASS", PU_LEVEL);

	scene->briteEggBg = W_CacheLumpName("BRITEGG1", PU_LEVEL);
	scene->darkEggBg = W_CacheLumpName("DARKEGG1", PU_LEVEL);

	scene->briteEgg[0] = W_GetNumForName("BRITEGG2");
	scene->briteEgg[1] = W_GetNumForName("BRITEGG3");
	scene->darkEgg[0] = W_GetNumForName("DARKEGG2");
	scene->darkEgg[1] = W_GetNumForName("DARKEGG3");

	scene->runPeel[0] = W_CacheLumpName("RUNPEEL1", PU_LEVEL);
	scene->runPeel[1] = W_CacheLumpName("RUNPEEL2", PU_LEVEL);
	scene->runPeel[2] = W_CacheLumpName("RUNPEEL3", PU_LEVEL);
	scene->runPeel[3] = W_CacheLumpName("RUNPEEL4", PU_LEVEL);

	scene->sonic[0] = W_CacheLumpName("RUNSON1", PU_LEVEL);
	scene->sonic[1] = W_CacheLumpName("RUNSON2", PU_LEVEL);

	scene->tails[0] = W_CacheLumpName("RUNTAIL1", PU_LEVEL);
	scene->tails[1] = W_CacheLumpName("RUNTAIL2", PU_LEVEL);

	scene->knux[0] = W_CacheLumpName("RUNKNUX1", PU_LEVEL);
	scene->knux[1] = W_CacheLumpName("RUNKNUX2", PU_LEVEL);

	scene->sonicPos.x = 320 - 32;
	scene->sonicPos.y = scene->scene.backgroundY + 52;

	scene->tailsPos.x = 320;
	scene->tailsPos.y = 12;

	scene->knuxPos.x = 320;
	scene->knuxPos.y = 37;

	scene->eggScale = 52428; // 80%
}

void Scene_10_Tick(scene_10_t *scene)
{
	TIC_Text(&scene->scene);

	scene->bgScrollCount += 2;
	scene->groundScrollCount += 8;

	if (sceneFrameCount & 1)
		scene->sonicAnimCount++;

	if (currentPhase & 1)
	{
		if (currentPhase == 1)
			scene->eggScale += 128;
		else if (currentPhase == 3)
			scene->eggScale += 160;
		else
			scene->eggScale += 192;
	}

	if (currentPhase == 7)
	{
		scene->sonicPos.x -= 16;
		scene->tailsPos.x -= 16;
		scene->knuxPos.x -= 16;
	}
	else
	{
		if ((sceneFrameCount & 3) == 0)
			scene->sonicPos.x -= 1;

		if (currentPhase == 2)
		{
			// Tails enters the scene
			if (scene->tailsPos.x > 130)
				scene->tailsPos.x -= 6;
			else if ((sceneFrameCount & 3) == 0)
				scene->tailsPos.x--;
		}
		else if (currentPhase == 4)
		{
			// Knuckles enters the scene
			if (scene->knuxPos.x > 190)
				scene->knuxPos.x -= 4;
			else if ((sceneFrameCount & 3) == 0)
				scene->knuxPos.x--;
		}
	}
}

void Scene_10_Draw(scene_10_t *scene)
{
	if (currentPhase & 1)
	{
		VINT eggIndex = 0;
		if (currentPhase == 1) // Happy Eggman
			eggIndex = 0;
		else if (currentPhase == 3) // Sinister Eggman
			eggIndex = 1;
		else if (currentPhase == 5) // Evil Eggman
			eggIndex = 2;

		jagobj_t *eggPic = (phaseFrameCount & 7) < 4 ? scene->briteEggBg : scene->darkEggBg;
		int eggOriginX = 106;
		int eggOriginY = 106;

		if (phaseFrameCount < 2)
		{
			int eggX = 160 - (FixedMul(eggOriginX * FRACUNIT, scene->eggScale) >> 16);
			int eggY = 128 - (FixedMul(eggOriginY * FRACUNIT, scene->eggScale) >> 16);
			int eggWidth = FixedMul(eggPic->width << 16, scene->eggScale) >> 16;
			int eggRight = eggX + eggWidth;
			pixel_t black = RGBto15bpp(0, 0, 0);

			DrawFillRect_15bpp(
				0,
				0,
				320,
				eggY,
				black
			);
			DrawFillRect_15bpp(
				0,
				eggY,
				eggX,
				128 - eggY,
				black
			);
			DrawFillRect_15bpp(
				eggRight,
				eggY,
				320 - eggRight,
				128 - eggY,
				black
			);
		}

		DrawScaledJagobj_15bppWithOrigin(
			eggPic,
			160,
			128,
			eggOriginX,
			eggOriginY,
			scene->eggScale,
			scene->eggScale,
			false,
			I_FrameBuffer()
		);

		if (eggIndex == 1)
		{
			jagobj_t *eggFace = W_POINTLUMPNUM((phaseFrameCount & 7) < 4 ? scene->briteEgg[0] : scene->darkEgg[0]);

			// 90 pixels from bottom of eggman
			fixed_t faceX = FixedMul(eggFace->width / 2 * FRACUNIT, scene->eggScale);
			fixed_t faceY = FixedMul((79 + eggFace->height) * FRACUNIT, scene->eggScale);
			
			DrawScaledJagobj_15bpp(
				eggFace,
				160 - (faceX >> 16),
				128 - (faceY >> 16),
				scene->eggScale,
				scene->eggScale,
				false,
				I_FrameBuffer()
			);
		}
		else if (eggIndex == 2)
		{
			jagobj_t *eggFace = W_POINTLUMPNUM((phaseFrameCount & 7) < 4 ? scene->briteEgg[1] : scene->darkEgg[1]);

			// 39 pixels from bottom of eggman
			fixed_t faceX = FixedMul(eggFace->width / 2 * FRACUNIT, scene->eggScale);
			fixed_t faceY = FixedMul((39 + eggFace->height) * FRACUNIT, scene->eggScale);
			
			DrawScaledJagobj_15bpp(
				eggFace,
				160 - (faceX >> 16),
				128 - (faceY >> 16),
				scene->eggScale,
				scene->eggScale,
				false,
				I_FrameBuffer()
			);
		}
	}
	else
	{
		coord_t sonicPos = scene->sonicPos;
		coord_t tailsPos = scene->tailsPos;
		coord_t knuxPos = scene->knuxPos;

		sonicPos.x += (finesine(sceneFrameCount<<5) >> 12);
		tailsPos.y += (finesine(sceneFrameCount<<8) >> 15);
		knuxPos.y += (finesine(sceneFrameCount<<7) >> 15);

		int peelFrame = scene->sonicAnimCount & 3;
		coord_t peelOffset = { 0, 0};
		if (peelFrame == 1)
		{
			peelOffset.x -= 2;
			peelOffset.y -= 3;
		}
		else if (peelFrame == 2)
		{
			peelOffset.x = 0;
			peelOffset.y += 3;
		}
		else if (peelFrame == 3)
		{
			peelOffset.x = 0;
			peelOffset.y += 3;
		}

		int skyLeft = 0;
		int skyWidth = 320;
		int waterLeft = 0;
		int waterWidth = 320;
		// Top sky gradient
		if ((currentPhase == 0 && phaseFrameCount >= 24)
			|| (phaseFrameCount < 2))
		{
			if (tailsPos.x < 320)
			{
				skyLeft = tailsPos.x;
				skyWidth = scene->tails[0]->width + 8;
			}

			waterLeft = sonicPos.x - 11;
			waterWidth = 78 + 2; // A little extra for movement
		}

		DrawFillRect_15bpp(
			skyLeft,
			0,
			skyWidth,
			4,
			RGBto15bpp(33, 140, 231)
		);

		DrawFillRect_15bpp(
			skyLeft,
			4,
			skyWidth,
			6,
			RGBto15bpp(33, 148, 231)
		);

		DrawFillRect_15bpp(
			skyLeft,
			10,
			skyWidth,
			6,
			RGBto15bpp(41, 156, 239)
		);

		DrawFillRect_15bpp(
			skyLeft,
			16,
			skyWidth,
			7,
			RGBto15bpp(49, 165, 239)
		);

		DrawFillRect_15bpp(
			skyLeft,
			23,
			skyWidth,
			6,
			RGBto15bpp(57, 173, 239)
		);

		DrawFillRect_15bpp(
			skyLeft,
			29,
			skyWidth,
			6,
			RGBto15bpp(66, 181, 239)
		);

		// Water below
		DrawFillRect_15bpp(
			waterLeft,
			89,
			waterWidth,
			39,
			RGBto15bpp(0, 90, 90)
		);

		int xOffset = scene->bgScrollCount % 320;

		DrawJagobj3_15bpp(
				scene->scene.background,
				xOffset,
				35,
				0,
				0,
				320 - xOffset,
				scene->scene.background->height,
				320,
				false,
				I_FrameBuffer()
			);

		if (xOffset != 0)
		{
			DrawJagobj3_15bpp(
				scene->scene.background,
				0,
				35,
				scene->scene.background->width - xOffset,
				0,
				xOffset,
				scene->scene.background->height,
				320,
				false,
				I_FrameBuffer()
			);
		}

		int grassWidth = scene->runGrass->width;
		int grassHeight = scene->runGrass->height;
		int grassOffset = scene->groundScrollCount % grassWidth;
		for (int x = grassOffset - grassWidth; x < 320; x += grassWidth)
		{
			DrawJagobj3_15bpp(
				scene->runGrass,
				x,
				128 - 24,
				0,
				0,
				grassWidth,
				grassHeight,
				320,
				false,
				I_FrameBuffer()
			);
		}

		// Draw background behind animated parts
/*
		// Sonic
		DrawJagobj3_15bpp(
				scene->scene.background,
				sonicPos.x - 8 + peelOffset.x - 3,
				89,
				sonicPos.x - 8 + peelOffset.x - 3,
				89,
				scene->runPeel[peelFrame]->width + 7,
				scene->scene.background->height - 24 - 89,
				320,
				false,
				I_FrameBuffer()
			);

		// Tails
		if (35 - scene->tailsPos.y > 0)
		{
			DrawJagobj3_15bpp(
				scene->scene.background,
				tailsPos.x,
				tailsPos.y,
				tailsPos.x,
				tailsPos.y,
				scene->tails[scene->sonicAnimCount & 1]->width,
				35 - tailsPos.y,
				320,
				true,
				I_FrameBuffer()
			);
		}*/

		// Knuckles never flies above pixel height 35 and stays in the area that is already getting redrawn.

		// Draw Sonic, then Runpeel overtop
		DrawJagobj3_15bpp(
			scene->sonic[scene->sonicAnimCount & 1],
			sonicPos.x,
			sonicPos.y,
			0,
			0,
			scene->sonic[scene->sonicAnimCount & 1]->width,
			scene->sonic[scene->sonicAnimCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->runPeel[peelFrame],
			sonicPos.x - 8 + peelOffset.x,
			sonicPos.y + 36 + peelOffset.y,
			0,
			0,
			scene->runPeel[peelFrame]->width,
			scene->runPeel[peelFrame]->height,
			320,
			true,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->tails[scene->sonicAnimCount & 1],
			tailsPos.x,
			tailsPos.y,
			0,
			0,
			scene->tails[scene->sonicAnimCount & 1]->width,
			scene->tails[scene->sonicAnimCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->knux[scene->sonicAnimCount & 1],
			knuxPos.x,
			knuxPos.y,
			0,
			0,
			scene->knux[scene->sonicAnimCount & 1]->width,
			scene->knux[scene->sonicAnimCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);
}

void Scene_10_Stop(scene_10_t *scene)
{
	// Free any resources
	Z_Free(scene->knux[1]);
	Z_Free(scene->knux[0]);
	Z_Free(scene->tails[1]);
	Z_Free(scene->tails[0]);
	Z_Free(scene->sonic[1]);
	Z_Free(scene->sonic[0]);
	Z_Free(scene->runPeel[3]);
	Z_Free(scene->runPeel[2]);
	Z_Free(scene->runPeel[1]);
	Z_Free(scene->runPeel[0]);
	Z_Free(scene->darkEggBg);
	Z_Free(scene->briteEggBg);
	Z_Free(scene->runGrass);
	Z_Free(scene->scene.background);
}

void Scene_11_Init(scene_11_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
}

void Scene_11_Tick(scene_11_t *scene)
{
	TIC_Text(&scene->scene);
}

void Scene_11_Draw(scene_11_t *scene)
{
	if (sceneFrameCount < 2)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);

	DrawText(&scene->scene);
}

void Scene_11_Stop(scene_11_t *scene)
{
	// Free any resources
	Z_Free(scene->scene.background);
}

void Scene_12_Init(scene_12_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;
	scene->talk[0] = W_CacheLumpName("PTALK1", PU_LEVEL);
	scene->talk[1] = W_CacheLumpName("PTALK2", PU_LEVEL);
	scene->talk[2] = W_CacheLumpName("PTALK3", PU_LEVEL);
	scene->talk[3] = W_CacheLumpName("PTALK4", PU_LEVEL);
}

void Scene_12_Tick(scene_12_t *scene)
{
	int16_t lastTextPos = scene->scene.textPos;
	TIC_Text(&scene->scene);

	if (scene->scene.textPos != lastTextPos)
	{
		switch(scene->scene.text[scene->scene.textPos])
		{
			case '\xA0':
				scene->talkCounter = 0;
				scene->scene.textPos++;
				break;
			case '\xA1':
				scene->talkCounter = 1;
				scene->scene.textPos++;
				break;
			case '\xA2':
				scene->talkCounter = 2;
				scene->scene.textPos++;
				break;
			case '\xA3':
				scene->talkCounter = 3;
				scene->scene.textPos++;
				break;
			default:
				break;
		}
	}
}

void Scene_12_Draw(scene_12_t *scene)
{
	if (sceneFrameCount < 2)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);

	DrawJagobj3_15bpp(
		scene->talk[scene->talkCounter],
		66,
		82,
		0,
		0,
		scene->talk[scene->talkCounter]->width,
		scene->talk[scene->talkCounter]->height,
		320,
		false,
		I_FrameBuffer()
	);

	DrawText(&scene->scene);
}

void Scene_12_Stop(scene_12_t *scene)
{
	// Free any resources
	Z_Free(scene->talk[3]);
	Z_Free(scene->talk[2]);
	Z_Free(scene->talk[1]);
	Z_Free(scene->talk[0]);
	Z_Free(scene->scene.background);
}

void Scene_13_Init(scene_13_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->egg[0] = W_CacheLumpName("EJEGG1", PU_LEVEL);
	scene->egg[1] = W_CacheLumpName("EJEGG2", PU_LEVEL);
	scene->jettA[0] = W_CacheLumpName("EJJETA1", PU_LEVEL);
	scene->jettA[1] = W_CacheLumpName("EJJETA2", PU_LEVEL);
	scene->jettB[0] = W_CacheLumpName("EJJETB1", PU_LEVEL);
	scene->jettB[1] = W_CacheLumpName("EJJETB2", PU_LEVEL);
	scene->steam = W_CacheLumpName("EJSTEAM", PU_LEVEL);
}

void Scene_13_Tick(scene_13_t *scene)
{
	TIC_Text(&scene->scene);
}

void Scene_13_Draw(scene_13_t *scene)
{
	if (sceneFrameCount < 2)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);
	else
	{
		coord_t eggPos = { 3, 3 };
		coord_t jettAPos = { 90, 74 };
		coord_t jettBPos = { 210, 42 };
		coord_t steamPos = { 277, 66 };

		eggPos.y += (finesine(sceneFrameCount<<6) >> 15);
		jettAPos.y -= (finesine(sceneFrameCount<<8) >> 14);
		jettBPos.y += (finesine(sceneFrameCount<<7) >> 15);

		DrawJagobj3_15bpp(
			scene->scene.background,
			eggPos.x,
			eggPos.y - 2,
			eggPos.x,
			eggPos.y - 2,
			scene->egg[1]->width,
			scene->egg[1]->height + 4,
			320,
			false,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->scene.background,
			jettAPos.x,
			jettAPos.y - 6,
			jettAPos.x,
			jettAPos.y - 6,
			scene->jettA[phaseFrameCount & 1]->width,
			scene->jettA[phaseFrameCount & 1]->height + 12,
			320,
			false,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->egg[phaseFrameCount & 1],
			eggPos.x,
			eggPos.y,
			0,
			0,
			scene->egg[phaseFrameCount & 1]->width,
			scene->egg[phaseFrameCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->jettA[phaseFrameCount & 1],
			jettAPos.x,
			jettAPos.y,
			0,
			0,
			scene->jettA[phaseFrameCount & 1]->width,
			scene->jettA[phaseFrameCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->scene.background,
			jettBPos.x,
			jettBPos.y - 4,
			jettBPos.x,
			jettBPos.y - 4,
			scene->jettB[phaseFrameCount & 1]->width,
			scene->jettB[phaseFrameCount & 1]->height + 8,
			320,
			false,
			I_FrameBuffer()
		);

		DrawJagobj3_15bpp(
			scene->jettB[phaseFrameCount & 1],
			jettBPos.x,
			jettBPos.y,
			0,
			0,
			scene->jettB[phaseFrameCount & 1]->width,
			scene->jettB[phaseFrameCount & 1]->height,
			320,
			true,
			I_FrameBuffer()
		);

		int steamShift = ((finesine(sceneFrameCount << 8) + FRACUNIT) * 5) >> 17;

		DrawJagobj3_15bpp(
			scene->scene.background,
			steamPos.x,
			steamPos.y,
			steamPos.x,
			steamPos.y,
			scene->steam->width,
			scene->steam->height,
			320,
			false,
			I_FrameBuffer()
		);

		DrawJagobj_15bppBlendNomask(
			scene->steam,
			steamPos.x,
			steamPos.y,
			steamShift,
			I_FrameBuffer()
		);
	}

	DrawText(&scene->scene);
}

void Scene_13_Stop(scene_13_t *scene)
{
	// Free any resources
	Z_Free(scene->steam);
	Z_Free(scene->jettB[1]);
	Z_Free(scene->jettB[0]);
	Z_Free(scene->jettA[1]);
	Z_Free(scene->jettA[0]);
	Z_Free(scene->egg[1]);
	Z_Free(scene->egg[0]);
	Z_Free(scene->scene.background);	
}

void Scene_13_A_Init(scene_13_a_t *scene)
{
	scene->sonic = W_CacheLumpName("CHSSON1", PU_LEVEL);
	scene->tails[0] = W_CacheLumpName("CHSTLSA1", PU_LEVEL);
	scene->tails[1] = W_CacheLumpName("CHSTLSA2", PU_LEVEL);
	scene->jettA[0] = W_CacheLumpName("EJJETA1", PU_LEVEL);
	scene->jettA[1] = W_CacheLumpName("EJJETA2", PU_LEVEL);
	scene->jettB[0] = W_CacheLumpName("CHSJETA1", PU_LEVEL);
	scene->jettB[1] = W_CacheLumpName("CHSJETA2", PU_LEVEL);

	scene->sonicPos.x = -scene->sonic->width;
	scene->sonicPos.y = -(scene->sonic->height >> 2);

	scene->jettPos.x = -scene->jettA[0]->width * 2;
	scene->jettPos.y = -scene->jettA[0]->height;

	scene->sonicScale = scene->tailsScale = scene->jettScale = (FRACUNIT / 16) * 14;
	scene->jettScale <<= 1;

	scene->tailsPos.x = 320 + scene->tails[0]->width;
	scene->tailsPos.y = 200;
}

void Scene_13_A_Tick(scene_13_a_t *scene)
{
	if (currentPhase == 0)
	{
		if (phaseFrameCount > 60)
		{
			scene->sonicPos.x += 16;
			scene->sonicPos.y += 8;
			scene->sonicScale += 512;
		}
		if (phaseFrameCount > 120)
		{
			scene->jettPos.x += 16;
			scene->jettPos.y += 8;
			scene->jettScale += 512;

			if (scene->jettPos.x > 400)
			{
				scene->jettScale = (FRACUNIT / 16) * 14;
				scene->jettScale <<= 1;
				NextPhase();
			}
		}
	}
	else if (currentPhase == 1)
	{
		if (phaseFrameCount > 60)
		{
			scene->tailsPos.x -= 16;
			scene->tailsPos.y -= 8;
			scene->tailsScale += 512;
		}
		if (phaseFrameCount > 120)
		{
			scene->jettPos.x -= 16;
			scene->jettPos.y -= 8;
			scene->jettScale += 512;

			if (scene->jettPos.x < -80)
				NextPhase();
		}
	}
}

void Scene_13_A_Draw(scene_13_a_t *scene)
{
	DrawFillRect_15bpp(
		0,
		0,
		320,
		200,
		RGBto15bpp(128, 0, 128)
	);

	if (currentPhase == 0)
	{
		fixed_t sonicPosX = scene->sonicPos.x - (FixedMul(scene->sonic->width * FRACUNIT / 2, scene->sonicScale) >> 16);
		fixed_t sonicPosY = scene->sonicPos.y - (FixedMul(scene->sonic->height * FRACUNIT / 2, scene->sonicScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->sonic,
			sonicPosX,
			sonicPosY,
			scene->sonicScale,
			scene->sonicScale,
			true,
			I_FrameBuffer()
		);

		fixed_t jettPosX = scene->jettPos.x - (FixedMul(scene->jettA[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->jettScale) >> 16);
		fixed_t jettPosY = scene->jettPos.y - (FixedMul(scene->jettA[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->jettScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->jettA[phaseFrameCount & 1],
			jettPosX,
			jettPosY,
			scene->jettScale,
			scene->jettScale,
			true,
			I_FrameBuffer());
	}

	if (currentPhase == 1)
	{
		fixed_t tailsPosX = scene->tailsPos.x - (FixedMul(scene->tails[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->tailsScale) >> 16);
		fixed_t tailsPosY = scene->tailsPos.y - (FixedMul(scene->tails[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->tailsScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->tails[phaseFrameCount & 1],
			tailsPosX,
			tailsPosY,
			scene->tailsScale,
			scene->tailsScale,
			true,
			I_FrameBuffer()
		);

		fixed_t jettPosX = scene->jettPos.x - (FixedMul(scene->jettA[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->jettScale) >> 16);
		fixed_t jettPosY = scene->jettPos.y - (FixedMul(scene->jettA[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->jettScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->jettB[phaseFrameCount & 1],
			jettPosX,
			jettPosY,
			scene->jettScale,
			scene->jettScale,
			true,
			I_FrameBuffer()
		);
	}
}

void Scene_13_A_Stop(scene_13_a_t *scene)
{
	// Free any resources
	Z_Free(scene->jettB[1]);
	Z_Free(scene->jettB[0]);
	Z_Free(scene->jettA[1]);
	Z_Free(scene->jettA[0]);
	Z_Free(scene->tails[1]);
	Z_Free(scene->tails[0]);
	Z_Free(scene->sonic);
}

void Scene_13_B_Init(scene_13_b_t *scene)
{
	scene->sonic = W_CacheLumpName("CHSSON2", PU_LEVEL);
	scene->tails[0] = W_CacheLumpName("CHSTLSB1", PU_LEVEL);
	scene->tails[1] = W_CacheLumpName("CHSTLSB2", PU_LEVEL);
	scene->jettA[0] = W_CacheLumpName("EJJETA1", PU_LEVEL);
	scene->jettA[1] = W_CacheLumpName("EJJETA2", PU_LEVEL);
	scene->jettB[0] = W_CacheLumpName("CHSJETA1", PU_LEVEL);
	scene->jettB[1] = W_CacheLumpName("CHSJETA2", PU_LEVEL);
	scene->boom[0] = W_CacheLumpName("CHSBOOM1", PU_LEVEL);
	scene->boom[1] = W_CacheLumpName("CHSBOOM2", PU_LEVEL);
	scene->boom[2] = W_CacheLumpName("CHSBOOM3", PU_LEVEL);
	scene->boom[3] = W_CacheLumpName("CHSBOOM4", PU_LEVEL);
	scene->boom[4] = W_CacheLumpName("CHSBOOM5", PU_LEVEL);
	scene->boom[5] = W_CacheLumpName("CHSBOOM6", PU_LEVEL);

	scene->sonicPos.x = 0 - scene->sonic->width;
	scene->sonicPos.y = 0;
	scene->sonicScale = FRACUNIT;

	scene->tailsPos.x = 160;
	scene->tailsPos.y = 0 - scene->tails[0]->height;
	scene->tailsScale = FRACUNIT;

	scene->jettPos.x = 320 + scene->jettB[0]->width;
	scene->jettPos.y = 180;

	scene->jettScale = FRACUNIT * 2;
	scene->boomScale = FRACUNIT * 4;

	scene->boomIndex = 0;
}

void Scene_13_B_Tick(scene_13_b_t *scene)
{
	if (currentPhase == 0)
	{
		if (phaseFrameCount > 60)
		{
			scene->sonicPos.x += 24;
			scene->sonicPos.y += 8;
			scene->jettPos.x -= 12;
			scene->jettPos.y -= 6;
		}

		if (scene->sonicPos.x + (FixedMul(scene->sonic->width * FRACUNIT, scene->sonicScale) >> 16) - 16 > scene->jettPos.x)
		{
			NextPhase();
			scene->boomPos.x = scene->jettPos.x;
			scene->boomPos.y = scene->jettPos.y;
			scene->boomIndex = 0;
			S_StartSound(NULL, sfx_s3k_3d);
		}
	}
	else if (currentPhase == 1)
	{
		if (phaseFrameCount > 5)
			NextPhase();
	}
	else if (currentPhase == 2)
	{
		scene->sonicPos.x += 6;
		scene->sonicPos.y += 2;
		scene->boomScale += 512;

		if ((phaseFrameCount & 3) == 0 && scene->boomIndex >= 0)
		{
			scene->boomIndex++;
			if (scene->boomIndex > 5)
				scene->boomIndex = -1;
		}

		if (scene->boomIndex == -1)
		{
			scene->sonicPos.x += 18;
			scene->sonicPos.y += 6;
		}

		if (scene->sonicPos.x > 320)
		{
			NextPhase();
			scene->jettPos.x = 160;
			scene->jettPos.y = 260;
			scene->boomScale = FRACUNIT * 4;
		}
	}
	else if (currentPhase == 3)
	{
		if (phaseFrameCount > 60)
		{
			scene->tailsPos.y += 24;
			scene->jettPos.y -= 12;
		}

		if (scene->tailsPos.y + 96 > scene->jettPos.y)
		{
			NextPhase();
			scene->boomPos.x = scene->jettPos.x;
			scene->boomPos.y = scene->jettPos.y;
			scene->boomIndex = 0;
			S_StartSound(NULL, sfx_s3k_3d);
		}
	}
	else if (currentPhase == 4)
	{
		if (phaseFrameCount > 5)
			NextPhase();
	}
	else if (currentPhase == 5)
	{
		scene->tailsPos.y += 6;
		scene->boomScale += 512;

		if ((phaseFrameCount & 3) == 0 && scene->boomIndex >= 0)
		{
			scene->boomIndex++;
			if (scene->boomIndex > 5)
				scene->boomIndex = -1;
		}

		if (scene->boomIndex == -1)
		{
			scene->tailsPos.y += 18;
		}
	}
}

void Scene_13_B_Draw(scene_13_b_t *scene)
{
	if (currentPhase == 1 || currentPhase == 4)
	{
		DrawFillRect_15bpp(
			0,
			0,
			320,
			200,
			RGBto15bpp(255, 255, 255)
		);

		return;
	}

	DrawFillRect_15bpp(
		0,
		0,
		320,
		200,
		RGBto15bpp(128, 0, 128)
	);

	if (currentPhase == 0)
	{
		fixed_t sonicPosX = scene->sonicPos.x - (FixedMul(scene->sonic->width * FRACUNIT / 2, scene->sonicScale) >> 16);
		fixed_t sonicPosY = scene->sonicPos.y - (FixedMul(scene->sonic->height * FRACUNIT / 2, scene->sonicScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->sonic,
			sonicPosX,
			sonicPosY,
			scene->sonicScale,
			scene->sonicScale,
			true,
			I_FrameBuffer()
		);

		fixed_t jettPosX = scene->jettPos.x - (FixedMul(scene->jettB[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->jettScale) >> 16);
		fixed_t jettPosY = scene->jettPos.y - (FixedMul(scene->jettB[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->jettScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->jettB[phaseFrameCount & 1],
			jettPosX,
			jettPosY,
			scene->jettScale,
			scene->jettScale,
			true,
			I_FrameBuffer()
		);
	}
	else if (currentPhase == 2)
	{
		// BOOM!
		fixed_t sonicPosX = scene->sonicPos.x - (FixedMul(scene->sonic->width * FRACUNIT / 2, scene->sonicScale) >> 16);
		fixed_t sonicPosY = scene->sonicPos.y - (FixedMul(scene->sonic->height * FRACUNIT / 2, scene->sonicScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->sonic,
			sonicPosX,
			sonicPosY,
			scene->sonicScale,
			scene->sonicScale,
			true,
			I_FrameBuffer()
		);

		if (scene->boomIndex >= 0)
		{
			fixed_t boomPosX = scene->boomPos.x - (FixedMul(scene->boom[scene->boomIndex]->width * FRACUNIT / 2, scene->boomScale) >> 16);
			fixed_t boomPosY = scene->boomPos.y - (FixedMul(scene->boom[scene->boomIndex]->height * FRACUNIT / 2, scene->boomScale) >> 16);

			DrawScaledJagobj_15bppBlend(
				scene->boom[scene->boomIndex],
				boomPosX,
				boomPosY,
				scene->boomScale,
				scene->boomScale,
				scene->boomIndex > 2 ? scene->boomIndex - 2 : 0,
				true,
				I_FrameBuffer()
			);
		}
	}
	else if (currentPhase == 3)
	{
		fixed_t tailsPosX = scene->tailsPos.x - (FixedMul(scene->tails[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->tailsScale) >> 16);
		fixed_t tailsPosY = scene->tailsPos.y - (FixedMul(scene->tails[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->tailsScale) >> 16);

		// Chase
		DrawScaledJagobj_15bpp(
			scene->tails[phaseFrameCount & 1],
			tailsPosX,
			tailsPosY,
			scene->tailsScale,
			scene->tailsScale,
			true,
			I_FrameBuffer()
		);

		fixed_t jettPosX = scene->jettPos.x - (FixedMul(scene->jettA[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->jettScale) >> 16);
		fixed_t jettPosY = scene->jettPos.y - (FixedMul(scene->jettA[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->jettScale) >> 16);

		DrawScaledJagobj_15bpp(
			scene->jettB[phaseFrameCount & 1],
			jettPosX,
			jettPosY,
			scene->jettScale,
			scene->jettScale,
			true,
			I_FrameBuffer()
		);
	}
	else if (currentPhase == 5)
	{
		// BOOM!
		fixed_t tailsPosX = scene->tailsPos.x - (FixedMul(scene->tails[phaseFrameCount & 1]->width * FRACUNIT / 2, scene->tailsScale) >> 16);
		fixed_t tailsPosY = scene->tailsPos.y - (FixedMul(scene->tails[phaseFrameCount & 1]->height * FRACUNIT / 2, scene->tailsScale) >> 16);

		// Chase
		DrawScaledJagobj_15bpp(
			scene->tails[phaseFrameCount & 1],
			tailsPosX,
			tailsPosY,
			scene->tailsScale,
			scene->tailsScale,
			true,
			I_FrameBuffer()
		);

		if (scene->boomIndex >= 0)
		{
			fixed_t boomPosX = scene->boomPos.x - (FixedMul(scene->boom[scene->boomIndex]->width * FRACUNIT / 2, scene->boomScale) >> 16);
			fixed_t boomPosY = scene->boomPos.y - (FixedMul(scene->boom[scene->boomIndex]->height * FRACUNIT / 2, scene->boomScale) >> 16);

			DrawScaledJagobj_15bppBlend(
				scene->boom[scene->boomIndex],
				boomPosX,
				boomPosY,
				scene->boomScale,
				scene->boomScale,
				scene->boomIndex > 2 ? scene->boomIndex - 2 : 0,
				true,
				I_FrameBuffer()
			);
		}
	}
}

void Scene_13_B_Stop(scene_13_b_t *scene)
{
	// Free any resources
	Z_Free(scene->boom[5]);
	Z_Free(scene->boom[4]);
	Z_Free(scene->boom[3]);
	Z_Free(scene->boom[2]);
	Z_Free(scene->boom[1]);
	Z_Free(scene->boom[0]);
	Z_Free(scene->jettA[1]);
	Z_Free(scene->jettA[0]);
	Z_Free(scene->jettB[1]);
	Z_Free(scene->jettB[0]);
	Z_Free(scene->tails[1]);
	Z_Free(scene->tails[0]);
	Z_Free(scene->sonic);
}

void Scene_14_Init(scene_14_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->talk[0] = W_CacheLumpName("TTALK1", PU_LEVEL);
	scene->talk[1] = W_CacheLumpName("TTALK2", PU_LEVEL);
	scene->talk[2] = W_CacheLumpName("TTALK3", PU_LEVEL);
	scene->talk[3] = W_CacheLumpName("TTALK4", PU_LEVEL);
}

void Scene_14_Tick(scene_14_t *scene)
{
	int16_t lastTextPos = scene->scene.textPos;
	TIC_Text(&scene->scene);

	if (scene->scene.textPos != lastTextPos)
	{
		switch(scene->scene.text[scene->scene.textPos])
		{
			case '\xA0':
				scene->talkCounter = 0;
				scene->scene.textPos++;
				break;
			case '\xA1':
				scene->talkCounter = 1;
				scene->scene.textPos++;
				break;
			case '\xA2':
				scene->talkCounter = 2;
				scene->scene.textPos++;
				break;
			case '\xA3':
				scene->talkCounter = 3;
				scene->scene.textPos++;
				break;
			default:
				break;
		}
	}
}

void Scene_14_Draw(scene_14_t *scene)
{
	if (sceneFrameCount < 2)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);

	DrawJagobj3_15bpp(
			scene->talk[scene->talkCounter],
			76,
			120,
			0,
			0,
			scene->talk[scene->talkCounter]->width,
			scene->talk[scene->talkCounter]->height,
			320,
			false,
			I_FrameBuffer()
		);

	DrawText(&scene->scene);
}

void Scene_14_Stop(scene_14_t *scene)
{
	// Free any resources
	Z_Free(scene->talk[3]);
	Z_Free(scene->talk[2]);
	Z_Free(scene->talk[1]);
	Z_Free(scene->talk[0]);
	Z_Free(scene->scene.background);
}

void Scene_15_Init(scene_15_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->soniceyes = W_CacheLumpName("STALKE", PU_LEVEL);

	scene->talk[0] = W_CacheLumpName("STALK1", PU_LEVEL);
	scene->talk[1] = W_CacheLumpName("STALK2", PU_LEVEL);
	scene->talk[2] = W_CacheLumpName("STALK3", PU_LEVEL);
	scene->talk[3] = W_CacheLumpName("STALK4", PU_LEVEL);
}

void Scene_15_Tick(scene_15_t *scene)
{
	int16_t lastTextPos = scene->scene.textPos;
	TIC_Text(&scene->scene);

	if (scene->scene.textPos != lastTextPos)
	{
		switch(scene->scene.text[scene->scene.textPos])
		{
			case '\xA0':
				scene->talkCounter = 0;
				scene->scene.textPos++;
				break;
			case '\xA1':
				scene->talkCounter = 1;
				scene->scene.textPos++;
				break;
			case '\xA2':
				scene->talkCounter = 2;
				scene->scene.textPos++;
				break;
			case '\xA3':
				scene->talkCounter = 3;
				scene->scene.textPos++;
				break;
			case '\xA6':
				scene->eyesOpen = true;
				scene->scene.textPos++;
				break;
			default:
				break;
		}
	}
}

void Scene_15_Draw(scene_15_t *scene)
{
	if (sceneFrameCount < 4)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);

	if (scene->eyesOpen)
	{
		DrawJagobj3_15bpp(
				scene->soniceyes,
				104,
				68,
				0,
				0,
				scene->soniceyes->width,
				scene->soniceyes->height,
				320,
				false,
				I_FrameBuffer()
			);
	}

	DrawJagobj3_15bpp(
			scene->talk[scene->talkCounter],
			93,
			106,
			0,
			0,
			scene->talk[scene->talkCounter]->width,
			scene->talk[scene->talkCounter]->height,
			320,
			false,
			I_FrameBuffer()
		);

	DrawText(&scene->scene);
}

void Scene_15_Stop(scene_15_t *scene)
{
	// Free any resources
	Z_Free(scene->talk[3]);
	Z_Free(scene->talk[2]);
	Z_Free(scene->talk[1]);
	Z_Free(scene->talk[0]);
	Z_Free(scene->soniceyes);
	Z_Free(scene->scene.background);
}

void Scene_16_Init(scene_16_t *scene)
{
	scene->scene.background = W_CacheLumpNum(scene->scene.picLump, PU_LEVEL);
	scene->scene.backgroundX = 0;
	scene->scene.backgroundY = 0;

	scene->stalk[0] = W_CacheLumpName("MOSTALK1", PU_LEVEL);
	scene->stalk[1] = W_CacheLumpName("MOSTALK2", PU_LEVEL);
	scene->ttalk[0] = W_CacheLumpName("MOTTALK1", PU_LEVEL);
	scene->ttalk[1] = W_CacheLumpName("MOTTALK2", PU_LEVEL);
}

void Scene_16_Tick(scene_16_t *scene)
{
	int16_t lastTextPos = scene->scene.textPos;
	TIC_Text(&scene->scene);

	if (scene->scene.textPos != lastTextPos)
	{
		switch(scene->scene.text[scene->scene.textPos])
		{
			case '\xA0':
				if (scene->sonicTalking)
					scene->sTalkCounter = 0;
				else
					scene->tTalkCounter = 0;
				scene->scene.textPos++;
				break;
			case '\xA1':
				if (scene->sonicTalking)
					scene->sTalkCounter = 1;
				else
					scene->tTalkCounter = 1;
				scene->scene.textPos++;
				break;
			case '\xA6':
				scene->sonicTalking = true;
				scene->scene.textPos++;
				break;
			default:
				break;
		}
	}
}

void Scene_16_Draw(scene_16_t *scene)
{
	if (sceneFrameCount < 2)
		DrawJagobj3_15bpp(
			scene->scene.background,
			scene->scene.backgroundX,
			scene->scene.backgroundY,
			0,
			0,
			scene->scene.background->width,
			scene->scene.background->height,
			320,
			false,
			I_FrameBuffer()
		);

	if (scene->sonicTalking)
	{
		DrawJagobj3_15bpp(
			scene->stalk[scene->sTalkCounter],
			67,
			52,
			0,
			0,
			scene->stalk[scene->sTalkCounter]->width,
			scene->stalk[scene->sTalkCounter]->height,
			320,
			false,
			I_FrameBuffer()
		);
	}

	DrawJagobj3_15bpp(
		scene->ttalk[scene->tTalkCounter],
		131,
		75,
		0,
		0,
		scene->ttalk[scene->tTalkCounter]->width,
		scene->ttalk[scene->tTalkCounter]->height,
		320,
		false,
		I_FrameBuffer()
	);

	DrawText(&scene->scene);
}

void Scene_16_Stop(scene_16_t *scene)
{
	// Free any resources
	Z_Free(scene->scene.background);
	Z_Free(scene->ttalk[1]);
	Z_Free(scene->ttalk[0]);
	Z_Free(scene->stalk[1]);
	Z_Free(scene->stalk[0]);
}

const char *intro1text =
"Two months had passed since Dr. Eggman\n"
"tried to take over the world using his\n"
"Ring Satellite.";

const char *intro2text =
"As it was about to drain the rings\n"
"away from the planet, Sonic burst into\n"
"the control room and for what he\n"
"thought would be the last time,\n"
"defeated Dr. Eggman.";

const char *intro3text =
"What Sonic, Tails, and Knuckles had\n"
"not anticipated was that Eggman would\n"
"return, bringing an all new threat.";

const char *intro4text =
"About every five years, a strange\n"
"asteroid hovers around the planet.\n"
"It suddenly appears from nowhere,\n"
"circles around, and - just as\n"
"mysteriously as it arrives -\n"
"vanishes after only one week.\n"
"No one knows why it appears, or how.";

const char *intro5text = 
"\"Curses!\" Eggman yelled. \"That\n"
"hedgehog and his ridiculous friends\n"
"will pay dearly for this!\"\xC8Just\n"
"then his scanner blipped as the Black\n"
"Rock made its appearance from nowhere.\n"
"Eggman looked at the screen, and just\n"
"shrugged it off.";

const char *intro6text =
"It was hours later\n"
"that he had an\n"
"idea. \xA7\"The Black\n"
"Rock has a large\n"
"amount of energy\n"
"within it\xA7...\xA7\n"
"If I can somehow\n"
"harness this\xA7, \xA7I\n"
"can turn it into\n"
"the ultimate\n"
"battle station\xA7...\xA7\n"
"And every last\n"
"person will be\n"
"begging for mercy,\n"
"including Sonic!\"\xA7";

const char *intro7text =
"Before beginning his scheme,\n"
"Eggman decided to give Sonic\n"
"a reunion party...";

const char *intro8text =
"\"PRE-PARING-TO-FIRE-IN-15-SECONDS!\"\n"
"his targeting system crackled\n"
"robotically down the com-link. \"Good!\"\n"
"Eggman sat back in his eggmobile and\n"
"began to count down as he saw the\n"
"Greenflower mountain on the monitor.";

const char *intro9text =
"\"10...9...8...\"\n"
"Meanwhile, Sonic was tearing across the\n"
"zones. Everything became a blur as he\n"
"ran up slopes, skimmed over water,\n"
"and catapulted himself off rocks with\n"
"his phenomenal speed.";

const char *intro10text =
"\"6...5...4...\"\n"
"Sonic knew he was getting closer to the\n"
"zone, and pushed himself harder.\n"
"Finally, the mountain appeared on the\n"
"horizon.\n"
"\"3...2...1...Zero.\"";

const char *intro11text =
"Greenflower Mountain was no more.\xC4\n"
"Sonic was now staring down a massive\n"
"visage of Eggman looking back at him.\n"
"The natural beauty of the zone\n"
"had been obliterated.";

const char *intro12text =
"\"\xA2Yo\xA1u'\xA3re\xA0 \xA1n\xA2o\xA1t\xA0\n"
"\xA3qu\xA2it\xA1""e\xA0 \xA1""as\xA0 \xA2go\xA1ne\xA0\n"
"\xA1""as\xA0 \xA1we\xA0 \xA2tho\xA1ught\xA0,\n"
"\xA1huh?\xA0 \xA1""Are\xA0 \xA3you\xA0\n"
"\xA1g\xA0o\xA1ing\xA0 \xA3to\xA0 \xA1tell\xA0\n"
"\xA1us\xA0 \xA1y\xA3our\xA0 \xA2pl\xA1""an\xA0 \xA1""as\xA0\n"
"\xA3u\xA1s\xA3u\xA1""al\xA0 \xA3or\xA0 \xA3w\xA1ill\xA0 \xA1I\xA0\n"
"\xA1'\xA2ha\xA1ve\xA0 \xA3to\xA0 \xA3wo\xA1rk\xA0\n"
"\xA1it\xA0 \xA2o\xA1u\xA3t'\xA0 \xA3or\xA0\n"
"\xA1s\xA2om\xA1""e\xA0th\xA1ing\xA0?\"";

const char *intro13text =
"\"We'll see... let's give you a quick\n"
"warm up, Sonic! JETTYSYNS! Open fire!\"";

const char *intro14text =
"Eggman took this\n"
"as his cue and\n"
"blasted off,\n"
"leaving Sonic\n"
"and Tails behind.\n"
"Tails looked at\n"
"the once-perfect\n"
"mountainside\n"
"with a grim face\n"
"and sighed.\n"
"\xA2\"N\xA1o\xA3w \xA1what\xA0 ""\xA3""do \xA1we\n"
"\xA3""do?\"\xA0, he asked.";

const char *intro15text =
"\n\xA2\"E\xA0""a\xA1sy!\xA0 \xA1We\xA0 \xA3go\xA0\n"
"\xA1""find\xA0 \xA1""Eg\xA0gm\xA2""a\xA1n\xA0\n"
"\xA1""and\xA0 \xA2sto\xA1p\xA0 \xA1his\xA0\n"
"\xA2l\xA1""a\xA0t\xA2""e\xA1st\xA0\n"
"\xA1in\xA0s\xA2""an\xA1""e\xA0 \xA2pl\xA1""an\xA0.\n"
"\xA2Jus\xA1t\xA0 \xA1lik\xA0""e\n"
"\xA1we'v\xA0""e \xA2""a\xA1l\xA0w\xA2""a\xA1ys\xA0\n"
"\xA2""don\xA1""e\xA0, \xA1r\xA2ig\xA1ht\xA0?\xA7\n\n"
"...\xA6\n\n"
"\xA1\"T\xA2""ai\xA1ls\xA0, \xA3wh\xA1""at\xA0\n"
"*\xA2""AR\xA1""E\xA0* \xA1y\xA3ou\xA0\n"
"\xA1""d\xA3""oi\xA1""ng\xA0""?\"";

const char *intro16text =
"\"\xA1I'\xA0m j\xA1us\xA0t f\xA1in\xA0""d\xA1in\xA0g w\xA1ha\xA0t m\xA1is\xA0s\xA1io\xA0n \xA1ob\xA0j\xA1""e\xA0...\n"
"\xA1""a\xA0-\xA1ha\xA0! \xA1Her\xA0""e \xA1i\xA0t \xA1i\xA0s! T\xA1hi\xA0s w\xA1il\xA0l \xA1on\xA0l\xA1y\xA0 g\xA1iv\xA0""e \xA1u\xA0s\n"
"\xA1th\xA0""e r\xA1o\xA0""b\xA1o\xA0t's p\xA1ri\xA0m\xA1""a\xA0r\xA1y\xA0 \xA1ob\xA0j\xA1""ec\xA0t\xA1i\xA0ve. \xA1I\xA0t s\xA1""ay\xA0s...\"\n"
"\n"
"* LOCATE  AND  RETRIEVE:  CHAOS  EMERALDS *"
"\n"
"*  CLOSEST  LOCATION:  GREENFLOWER  ZONE  *"
"\n"
"\"\xA6""\xA1""Al\xA0l r\xA1igh\xA0t, t\xA1he\xA0n... \xA1le\xA0t's \xA1go\xA0!\"";

void BuildScenes()
{
	int i = 0;

	scene_1_t *scene1 = Z_Calloc(sizeof(*scene1), PU_STATIC);
	scene1->scene.transitionOutHeight = 204;
	scene1->scene.picLump = W_GetNumForName("PLANET");
	scene1->picSatellite = W_GetNumForName("SATELLIT");
	scene1->scene.text = intro1text;
	scene1->scene.textCharDelayTics = scene1->scene.textCharDelayCounter = 4;
	scene1->scene.preTextDelay = TICRATE;
	scene1->scene.postTextDelay = 2*TICRATE;
	scene1->scene.textBox.x = 16;
	scene1->scene.textBox.y = 128 + 8;
	scene1->scene.textBox.width = 320 - (scene1->scene.textBox.x * 2);
	scene1->scene.textBox.height = 224 - 16 - scene1->scene.textBox.y;
	scene1->scene.init = (void(*)(storyscene_t *))Scene_1_Init;
	scene1->scene.tic = (void(*)(storyscene_t *))Scene_1_Tick;
	scene1->scene.draw = (void(*)(storyscene_t *))Scene_1_Draw;
	scene1->scene.stop = (void(*)(storyscene_t *))Scene_1_Stop;
	introScenes[i++] = (storyscene_t*)scene1;

	scene_2_t *scene2 = Z_Calloc(sizeof(*scene2), PU_STATIC);
	scene2->scene.transitionOutHeight = 204;
	scene2->scene.picLump = W_GetNumForName("RSBG");
	scene2->scene.text = intro2text;
	scene2->scene.textCharDelayTics = scene2->scene.textCharDelayCounter = 4;
	scene2->scene.preTextDelay = TICRATE;
	scene2->scene.postTextDelay = 2*TICRATE;
	scene2->scene.textBox.x = 16;
	scene2->scene.textBox.y = 128 + 8;
	scene2->scene.textBox.width = 320 - (scene2->scene.textBox.x * 2);
	scene2->scene.textBox.height = 224 - 16 - scene2->scene.textBox.y;
	scene2->scene.init = (void(*)(storyscene_t *))Scene_2_Init;
	scene2->scene.tic = (void(*)(storyscene_t *))Scene_2_Tick;
	scene2->scene.draw = (void(*)(storyscene_t *))Scene_2_Draw;
	scene2->scene.stop = (void(*)(storyscene_t *))Scene_2_Stop;
	introScenes[i++] = (storyscene_t*)scene2;

	scene_3_t *scene3 = Z_Calloc(sizeof(*scene3), PU_STATIC);
	scene3->scene.transitionOutHeight = 204;
	scene3->scene.picLump = W_GetNumForName("PLANET2");
	scene3->scene.text = intro3text;
	scene3->scene.textCharDelayTics = scene3->scene.textCharDelayCounter = 4;
	scene3->scene.preTextDelay = TICRATE;
	scene3->scene.postTextDelay = 2*TICRATE;
	scene3->scene.textBox.x = 16;
	scene3->scene.textBox.y = 128 + 8;
	scene3->scene.textBox.width = 320 - (scene3->scene.textBox.x * 2);
	scene3->scene.textBox.height = 224 - 16 - scene3->scene.textBox.y;
	scene3->scene.init = (void(*)(storyscene_t *))Scene_3_Init;
	scene3->scene.tic = (void(*)(storyscene_t *))Scene_3_Tick;
	scene3->scene.draw = (void(*)(storyscene_t *))Scene_3_Draw;
	scene3->scene.stop = (void(*)(storyscene_t *))Scene_3_Stop;
	introScenes[i++] = (storyscene_t*)scene3;

	scene_4_t *scene4 = Z_Calloc(sizeof(*scene4), PU_STATIC);
	scene4->scene.transitionOutHeight = 204;
	scene4->scene.picLump = W_GetNumForName("ROCKBG");
	scene4->scene.text = intro4text;
	scene4->scene.textCharDelayTics = scene4->scene.textCharDelayCounter = 4;
	scene4->scene.preTextDelay = TICRATE;
	scene4->scene.postTextDelay = 2*TICRATE;
	scene4->scene.textBox.x = 16;
	scene4->scene.textBox.y = 128 + 8;
	scene4->scene.textBox.width = 320 - (scene4->scene.textBox.x * 2);
	scene4->scene.textBox.height = 224 - 16 - scene4->scene.textBox.y;
	scene4->scene.init = (void(*)(storyscene_t *))Scene_4_Init;
	scene4->scene.tic = (void(*)(storyscene_t *))Scene_4_Tick;
	scene4->scene.draw = (void(*)(storyscene_t *))Scene_4_Draw;
	scene4->scene.stop = (void(*)(storyscene_t *))Scene_4_Stop;
	introScenes[i++] = (storyscene_t*)scene4;

	scene_5_t *scene5 = Z_Calloc(sizeof(*scene5), PU_STATIC);
	scene5->scene.transitionOutHeight = 204;
	scene5->scene.picLump = W_GetNumForName("EGGMAD");
	scene5->picRadar = W_GetNumForName("RADARBG");
	scene5->picSweep = W_GetNumForName("RSWEEP");
	scene5->scene.text = intro5text;
	scene5->scene.textCharDelayTics = scene5->scene.textCharDelayCounter = 4;
	scene5->scene.preTextDelay = TICRATE;
	scene5->scene.postTextDelay = 2*TICRATE;
	scene5->scene.textBox.x = 16;
	scene5->scene.textBox.y = 128 + 8;
	scene5->scene.textBox.width = 320 - (scene5->scene.textBox.x * 2);
	scene5->scene.textBox.height = 224 - 16 - scene5->scene.textBox.y;
	scene5->scene.init = (void(*)(storyscene_t *))Scene_5_Init;
	scene5->scene.tic = (void(*)(storyscene_t *))Scene_5_Tick;
	scene5->scene.draw = (void(*)(storyscene_t *))Scene_5_Draw;
	scene5->scene.stop = (void(*)(storyscene_t *))Scene_5_Stop;
	introScenes[i++] = (storyscene_t*)scene5;

	scene_6_t *scene6 = Z_Calloc(sizeof(*scene6), PU_STATIC);
	scene6->scene.transitionOutHeight = 204;
	scene6->scene.picLump = W_GetNumForName("THINKBG");
	scene6->scene.text = intro6text;
	scene6->scene.textCharDelayTics = scene6->scene.textCharDelayCounter = 4;
	scene6->scene.preTextDelay = TICRATE;
	scene6->scene.postTextDelay = 2*TICRATE;
	scene6->scene.textBox.x = 182;
	scene6->scene.textBox.y = 32;
	scene6->scene.textBox.width = 320 - 184 - 32;
	scene6->scene.textBox.height = 200 - 64;
	scene6->metalX = 27 - 10;
	scene6->metalY = 64 - 25;
	scene6->scene.init = (void(*)(storyscene_t *))Scene_6_Init;
	scene6->scene.tic = (void(*)(storyscene_t *))Scene_6_Tick;
	scene6->scene.draw = (void(*)(storyscene_t *))Scene_6_Draw;
	scene6->scene.stop = (void(*)(storyscene_t *))Scene_6_Stop;
	introScenes[i++] = (storyscene_t*)scene6;

	scene_7_t *scene7 = Z_Calloc(sizeof(*scene7), PU_STATIC);
	scene7->scene.transitionOutHeight = 204;
	scene7->scene.picLump = W_GetNumForName("SLEEP1");
	scene7->scene.text = intro7text;
	scene7->scene.textCharDelayTics = scene7->scene.textCharDelayCounter = 4;
	scene7->scene.preTextDelay = TICRATE;
	scene7->scene.postTextDelay = 4*TICRATE;
	scene7->scene.textBox.x = 16;
	scene7->scene.textBox.y = 128 + 8;
	scene7->scene.textBox.width = 320 - (scene7->scene.textBox.x * 2);
	scene7->scene.textBox.height = 224 - 16 - scene7->scene.textBox.y;
	scene7->scene.init = (void(*)(storyscene_t *))Scene_7_Init;
	scene7->scene.tic = (void(*)(storyscene_t *))Scene_7_Tick;
	scene7->scene.draw = (void(*)(storyscene_t *))Scene_7_Draw;
	scene7->scene.stop = (void(*)(storyscene_t *))Scene_7_Stop;
	introScenes[i++] = (storyscene_t*)scene7;

	scene_8_t *scene8 = Z_Calloc(sizeof(*scene8), PU_STATIC);
	scene8->scene.transitionOutHeight = 204;
	scene8->scene.picLump = W_GetNumForName("TARGETBG");
	scene8->scene.text = intro8text;
	scene8->scene.textCharDelayTics = scene8->scene.textCharDelayCounter = 4;
	scene8->scene.preTextDelay = TICRATE;
	scene8->scene.postTextDelay = 2*TICRATE;
	scene8->scene.textBox.x = 16;
	scene8->scene.textBox.y = 128 + 8;
	scene8->scene.textBox.width = 320 - (scene8->scene.textBox.x * 2);
	scene8->scene.textBox.height = 224 - 16 - scene8->scene.textBox.y;
	scene8->scene.init = (void(*)(storyscene_t *))Scene_8_Init;
	scene8->scene.tic = (void(*)(storyscene_t *))Scene_8_Tick;
	scene8->scene.draw = (void(*)(storyscene_t *))Scene_8_Draw;
	scene8->scene.stop = (void(*)(storyscene_t *))Scene_8_Stop;
	introScenes[i++] = (storyscene_t*)scene8;

	scene_9_t *scene9 = Z_Calloc(sizeof(*scene9), PU_STATIC);
	scene9->scene.transitionOutHeight = 204;
	scene9->scene.picLump = W_GetNumForName("SPRINGBG");
	scene9->scene.text = intro9text;
	scene9->scene.textCharDelayTics = scene9->scene.textCharDelayCounter = 4;
	scene9->scene.preTextDelay = TICRATE;
	scene9->scene.postTextDelay = 2*TICRATE;
	scene9->scene.textBox.x = 12;
	scene9->scene.textBox.y = 128 + 8;
	scene9->scene.textBox.width = 320 - (scene9->scene.textBox.x * 2);
	scene9->scene.textBox.height = 224 - 16 - scene9->scene.textBox.y;
	scene9->scene.init = (void(*)(storyscene_t *))Scene_9_Init;
	scene9->scene.tic = (void(*)(storyscene_t *))Scene_9_Tick;
	scene9->scene.draw = (void(*)(storyscene_t *))Scene_9_Draw;
	scene9->scene.stop = (void(*)(storyscene_t *))Scene_9_Stop;
	scene9->zoomCoords[0].x = 128;
	scene9->zoomCoords[0].y = 19;
	scene9->zoomCoords[1].x = 118;
	scene9->zoomCoords[1].y = 11;
	scene9->zoomCoords[2].x = 118;
	scene9->zoomCoords[2].y = 11;
	scene9->zoomCoords[3].x = 65;
	scene9->zoomCoords[3].y = 3;
	scene9->zoomCoords[4].x = 59;
	scene9->zoomCoords[4].y = 2;
	scene9->zoomCoords[5].x = 11;
	scene9->zoomCoords[5].y = 0;
	scene9->zoomCoords[6].x = 3;
	scene9->zoomCoords[6].y = 0;
	scene9->zoomCoords[7].x = 0;
	scene9->zoomCoords[7].y = 1;
	scene9->zoomCoords[8].x = 0;
	scene9->zoomCoords[8].y = 12;
	scene9->zoomCoords[9].x = 9;
	scene9->zoomCoords[9].y = 16;
	scene9->zoomCoords[10].x = 24;
	scene9->zoomCoords[10].y = 16;
	scene9->zoomCoords[11].x = 48;
	scene9->zoomCoords[11].y = 17;
	scene9->zoomCoords[12].x = 50;
	scene9->zoomCoords[12].y = 24;
	scene9->zoomCoords[13].x = 50;
	scene9->zoomCoords[13].y = 40;
	introScenes[i++] = (storyscene_t*)scene9;

	scene_10_t *scene10 = Z_Calloc(sizeof(*scene10), PU_STATIC);
	scene10->scene.transitionOutHeight = 204;
	scene10->scene.picLump = W_GetNumForName("RUNBG");
	scene10->scene.text = intro10text;
	scene10->scene.textCharDelayTics = scene10->scene.textCharDelayCounter = 4;
	scene10->scene.preTextDelay = TICRATE;
	scene10->scene.postTextDelay = 2*TICRATE;
	scene10->scene.textBox.x = 16;
	scene10->scene.textBox.y = 128 + 8;
	scene10->scene.textBox.width = 320 - (scene10->scene.textBox.x * 2);
	scene10->scene.textBox.height = 224 - 16 - scene10->scene.textBox.y;
	scene10->scene.init = (void(*)(storyscene_t *))Scene_10_Init;
	scene10->scene.tic = (void(*)(storyscene_t *))Scene_10_Tick;
	scene10->scene.draw = (void(*)(storyscene_t *))Scene_10_Draw;
	scene10->scene.stop = (void(*)(storyscene_t *))Scene_10_Stop;
	introScenes[i++] = (storyscene_t*)scene10;

	scene_11_t *scene11 = Z_Calloc(sizeof(*scene11), PU_STATIC);
	scene11->scene.transitionOutHeight = 204;
	scene11->scene.picLump = W_GetNumForName("EGGMOUNT");
	scene11->scene.text = intro11text;
	scene11->scene.textCharDelayTics = scene11->scene.textCharDelayCounter = 4;
	scene11->scene.preTextDelay = TICRATE;
	scene11->scene.postTextDelay = 2*TICRATE;
	scene11->scene.textBox.x = 16;
	scene11->scene.textBox.y = 128 + 8;
	scene11->scene.textBox.width = 320 - (scene11->scene.textBox.x * 2);
	scene11->scene.textBox.height = 224 - 16 - scene11->scene.textBox.y;
	scene11->scene.init = (void(*)(storyscene_t *))Scene_11_Init;
	scene11->scene.tic = (void(*)(storyscene_t *))Scene_11_Tick;
	scene11->scene.draw = (void(*)(storyscene_t *))Scene_11_Draw;
	scene11->scene.stop = (void(*)(storyscene_t *))Scene_11_Stop;
	introScenes[i++] = (storyscene_t*)scene11;

	scene_12_t *scene12 = Z_Calloc(sizeof(*scene12), PU_STATIC);
	scene12->scene.transitionOutHeight = 204;
	scene12->scene.picLump = W_GetNumForName("POINT");
	scene12->scene.text = intro12text;
	scene12->scene.textCharDelayTics = scene12->scene.textCharDelayCounter = 4;
	scene12->scene.preTextDelay = TICRATE;
	scene12->scene.postTextDelay = 2*TICRATE;
	scene12->scene.textBox.x = 204;
	scene12->scene.textBox.y = 32;
	scene12->scene.textBox.width = 320 - scene12->scene.textBox.x - 32;
	scene12->scene.textBox.height = 200 - 32 - scene12->scene.textBox.y;
	scene12->scene.init = (void(*)(storyscene_t *))Scene_12_Init;
	scene12->scene.tic = (void(*)(storyscene_t *))Scene_12_Tick;
	scene12->scene.draw = (void(*)(storyscene_t *))Scene_12_Draw;
	scene12->scene.stop = (void(*)(storyscene_t *))Scene_12_Stop;
	introScenes[i++] = (storyscene_t*)scene12;

	scene_13_t *scene13 = Z_Calloc(sizeof(*scene13), PU_STATIC);
	scene13->scene.transitionOutHeight = 204;
	scene13->scene.picLump = W_GetNumForName("EJBG");
	scene13->scene.text = intro13text;
	scene13->scene.textCharDelayTics = scene13->scene.textCharDelayCounter = 4;
	scene13->scene.preTextDelay = TICRATE;
	scene13->scene.postTextDelay = 2*TICRATE;
	scene13->scene.textBox.x = 16;
	scene13->scene.textBox.y = 168;
	scene13->scene.textBox.width = 320 - (scene13->scene.textBox.x * 2);
	scene13->scene.textBox.height = 200 - 16;
	scene13->scene.init = (void(*)(storyscene_t *))Scene_13_Init;
	scene13->scene.tic = (void(*)(storyscene_t *))Scene_13_Tick;
	scene13->scene.draw = (void(*)(storyscene_t *))Scene_13_Draw;
	scene13->scene.stop = (void(*)(storyscene_t *))Scene_13_Stop;
	introScenes[i++] = (storyscene_t*)scene13;

	scene_13_a_t *scene13_a = Z_Calloc(sizeof(*scene13_a), PU_STATIC);
	scene13_a->scene.transitionOutHeight = 204;
	scene13_a->scene.picLump = W_GetNumForName("EJBG");
	scene13_a->scene.init = (void(*)(storyscene_t *))Scene_13_A_Init;
	scene13_a->scene.tic = (void(*)(storyscene_t *))Scene_13_A_Tick;
	scene13_a->scene.draw = (void(*)(storyscene_t *))Scene_13_A_Draw;
	scene13_a->scene.stop = (void(*)(storyscene_t *))Scene_13_A_Stop;
	introScenes[i++] = (storyscene_t*)scene13_a;

	scene_13_b_t *scene13_b = Z_Calloc(sizeof(*scene13_b), PU_STATIC);
	scene13_b->scene.transitionOutHeight = 204;
	scene13_b->scene.picLump = W_GetNumForName("EJBG");
	scene13_b->scene.init = (void(*)(storyscene_t *))Scene_13_B_Init;
	scene13_b->scene.tic = (void(*)(storyscene_t *))Scene_13_B_Tick;
	scene13_b->scene.draw = (void(*)(storyscene_t *))Scene_13_B_Draw;
	scene13_b->scene.stop = (void(*)(storyscene_t *))Scene_13_B_Stop;
	introScenes[i++] = (storyscene_t*)scene13_b;

	scene_14_t *scene14 = Z_Calloc(sizeof(*scene14), PU_STATIC);
	scene14->scene.transitionOutHeight = 204;
	scene14->scene.picLump = W_GetNumForName("SADTAILS");
	scene14->scene.text = intro14text;
	scene14->scene.textCharDelayTics = scene14->scene.textCharDelayCounter = 4;
	scene14->scene.preTextDelay = TICRATE;
	scene14->scene.postTextDelay = 2*TICRATE;
	scene14->scene.textBox.x = 176 + 8;
	scene14->scene.textBox.y = 32;
	scene14->scene.textBox.width = 320 - 176 - 32;
	scene14->scene.textBox.height = 200 - 32;
	scene14->scene.init = (void(*)(storyscene_t *))Scene_14_Init;
	scene14->scene.tic = (void(*)(storyscene_t *))Scene_14_Tick;
	scene14->scene.draw = (void(*)(storyscene_t *))Scene_14_Draw;
	scene14->scene.stop = (void(*)(storyscene_t *))Scene_14_Stop;
	introScenes[i++] = (storyscene_t*)scene14;

	scene_15_t *scene15 = Z_Calloc(sizeof(*scene15), PU_STATIC);
	scene15->scene.transitionOutHeight = 204;
	scene15->scene.picLump = W_GetNumForName("STALK");
	scene15->scene.text = intro15text;
	scene15->scene.textCharDelayTics = scene15->scene.textCharDelayCounter = 4;
	scene15->scene.preTextDelay = TICRATE;
	scene15->scene.postTextDelay = 2*TICRATE;
	scene15->scene.textBox.x = 218 + 8;
	scene15->scene.textBox.y = 24;
	scene15->scene.textBox.width = 320 - 218 - 16;
	scene15->scene.textBox.height = 200 - 16 - scene15->scene.textBox.y;
	scene15->scene.init = (void(*)(storyscene_t *))Scene_15_Init;
	scene15->scene.tic = (void(*)(storyscene_t *))Scene_15_Tick;
	scene15->scene.draw = (void(*)(storyscene_t *))Scene_15_Draw;
	scene15->scene.stop = (void(*)(storyscene_t *))Scene_15_Stop;
	introScenes[i++] = (storyscene_t*)scene15;

	scene_16_t *scene16 = Z_Calloc(sizeof(*scene16), PU_STATIC);
	scene16->scene.transitionOutHeight = 204;
	scene16->scene.picLump = W_GetNumForName("MOBG");
	scene16->scene.text = intro16text;
	scene16->scene.textCharDelayTics = scene16->scene.textCharDelayCounter = 4;
	scene16->scene.preTextDelay = TICRATE;
	scene16->scene.postTextDelay = 2*TICRATE;
	scene16->scene.textBox.x = 16;
	scene16->scene.textBox.y = 128 + 8;
	scene16->scene.textBox.width = 320 - 32 - 32;
	scene16->scene.textBox.height = 224 - 16 - scene16->scene.textBox.y;
	scene16->scene.init = (void(*)(storyscene_t *))Scene_16_Init;
	scene16->scene.tic = (void(*)(storyscene_t *))Scene_16_Tick;
	scene16->scene.draw = (void(*)(storyscene_t *))Scene_16_Draw;
	scene16->scene.stop = (void(*)(storyscene_t *))Scene_16_Stop;
	introScenes[i++] = (storyscene_t*)scene16;
}

#ifdef STORYDEBUG
void DrawStoryDebug()
{
	char cs[12];
	char cp[12];
	char sfcount[12];
	char pfcount[12];

	valtostr(cs, currentScene+1);
	valtostr(cp, currentPhase+1);
	valtostr(sfcount, sceneFrameCount);
	valtostr(pfcount, phaseFrameCount);

	// Clear area where text will be displayed.
	pixel_t *framebuffer = I_FrameBuffer();
	framebuffer += (320 * (200-(8*2))) + (320-(8*25));
	for (int y=0; y < 8; y++) {
		for (int x=0; x < ((8*25)>>2); x++) {
			*framebuffer++ = 0x8000;
			*framebuffer++ = 0x8000;
			*framebuffer++ = 0x8000;
			*framebuffer++ = 0x8000;
		}
		framebuffer += (8*15);
	}

	// Draw last BGM sync command.
	int bsc = last_bgm_sync_command;
	for (int i=0; i < 4; i++) {
		int digit = bsc & 0xF;
		bsc >>= 4;
		if (digit < 10) {
			V_DrawChar_15bpp(&menuFont, (320-(8*22))-(i<<3), 200-(8*2), '0' + digit);
		}
		else {
			V_DrawChar_15bpp(&menuFont, (320-(8*22))-(i<<3), 200-(8*2), 'A'-10 + digit);
		}
	}

	// Draw scene number.
	for (int i=0; i < 2; i++) {
		if (cs[i] == '\0') {
			break;
		}
		V_DrawChar_15bpp(&menuFont, (320-(8*19))+(i<<3), 200-(8*2), cs[i]);
	}

	// Draw phase number.
	V_DrawChar_15bpp(&menuFont, (320-(8*16)), 200-(8*2), cp[0]);

	// Draw scene frame count.
	for (int i=0; i < 6; i++) {
		if (sfcount[i] == '\0') {
			break;
		}
		V_DrawChar_15bpp(&menuFont, (320-(8*12))+(i<<3), 200-(8*2), sfcount[i]);
	}

	// Draw phase frame count.
	for (int i=0; i < 6; i++) {
		if (pfcount[i] == '\0') {
			break;
		}
		V_DrawChar_15bpp(&menuFont, (320-(8*6))+(i<<3), 200-(8*2), pfcount[i]);
	}
}
#endif

void START_Story (void)
{
	DoubleBufferSetup();	// Clear frame buffers to black.

	screenCount = 0;

	fadetime = 0;

	startmap = 1;

	sceneFrameCount = 0;
	phaseFrameCount = 0;

	I_SetPalette(dc_playpals);

	Z_FreeTags(mainzone);

	R_InitColormap();

	clearscreen = 2;

	for (int i = 0; i < 2; i++)
	{
		I_FillFrameBuffer(COLOR_THRU);
		UpdateBuffer();
	}

	effects_flags = EFFECTS_COPPER_ENABLED;

	I_SetBankPageExplicit(7, 12, true);

	BuildScenes();
	currentScene = 6;
	introScenes[currentScene]->init(introScenes[currentScene]);

	StartTransition();

	S_StartSong(W_CheckNumForName("VGM_STOR"), false, cdtrack_story);
}

int TIC_Story (void)
{
	int exit = ga_nothing;

	screenCount++;
	sceneFrameCount++;
	phaseFrameCount++;

	//DebugControls();

	// Command format:
	// 0000000x sssssppp
	// x - 1 for new command; 0 otherwise
	// s - Scene number (0-31)
	// p - Phase number (0-7)

	if (bgm_sync_command != 0) {
		//currentPhase = (bgm_sync_command & 7);
		//currentScene = ((bgm_sync_command >> 3) & 0x1F);

#ifdef STORYDEBUG
		last_bgm_sync_command = bgm_sync_command;
#endif

		// If phase is 0, we're starting a new scene; otherwise, we're starting a new phase.
		if (bgm_sync_command & 7) {
			NextPhase();
		}
		else {
			NextScene();
		}

		bgm_sync_command = 0;
	}

	if ((ticrealbuttons & BT_ACTION_START && !(oldticrealbuttons & BT_ACTION_START)) || currentScene >= NUMSCENES) {
		exit = ga_startnew;
	}
	else {
		introScenes[currentScene]->tic(introScenes[currentScene]);
	}

	return exit;
}

void DRAW_Story (void)
{
	if (currentScene >= NUMSCENES) {
		return;
	}

	// Sync frames.
	while (frame_sync == mars_vblank_count);
	frame_sync = mars_vblank_count;

	// Initialize framebuffers if necessary.
	if (clearscreen > 0) {
		h32_adjust = !upscalerOptimized;
		Mars_SetVideoMode(MARS_VDP_MODE_32K, 12);
		clearscreen--;
	}

	if (transitionInProgress) {
		RunTransition();
	}
	else {
		introScenes[currentScene]->draw(introScenes[currentScene]);
	}
#ifdef STORYDEBUG
	DrawStoryDebug();
#endif
}

void STOP_Story (void)
{
	S_StopSong();
	
	// Sync frames.
	while (frame_sync == mars_vblank_count);
	frame_sync = mars_vblank_count;

	// Initialize framebuffers if necessary.
	clearscreen = 2;
	if (clearscreen > 0) {
		h32_adjust = !upscalerOptimized;
		Mars_SetVideoMode(MARS_VDP_MODE_256, 0);
		clearscreen--;
	}

	//introScenes[currentScene]->stop(introScenes[currentScene]);

	for (int i = 0; i < NUMSCENES; i++) {
		Z_Free(introScenes[i]);
	}

	I_SetBankPageExplicit(6, 6, false);
	I_SetBankPageExplicit(7, 7, true);

	DoubleBufferSetup();	// Clear frame buffers to black.
}
