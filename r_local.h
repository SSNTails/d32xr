/* R_local.h */

#ifndef __R_LOCAL__
#define __R_LOCAL__

#include "doomdef.h"

extern int16_t viewportWidth, viewportHeight;
extern int16_t centerX, centerY;
extern boolean lowResMode;
extern fixed_t centerXFrac, centerYFrac;
extern fixed_t centerXViewportFrac, centerYViewportFrac;
extern fixed_t stretch;
extern fixed_t stretchX;

#define	PROJECTION			centerXFrac

#define	ANGLETOSKYSHIFT		22		/* sky map is 256*128*4 maps */

#define	BASEYCENTER			100

#define	MINZ				(FRACUNIT*4)

#define	FIELDOFVIEW			2048   /* fineangles in the SCREENWIDTH wide window */

#define VIEWPORT_OVERDRAW_AREA		8	// This must be a multiple of 8.
#define VIEWPORT_WIDTH_H32				(SCREENWIDTH - VIEWPORT_OVERDRAW_AREA)
#define VIEWPORT_WIDTH_H40				SCREENWIDTH

#define VIEWPORT_H32			0
#define VIEWPORT_H40			1
#define VIEWPORT_H32_OPTIMIZED	2
#define VIEWPORT_H40_OPTIMIZED	3


// These are addresses to different entries in the COLORMAP lump.
// Many account for all 256 colors, but some only have 16 or 32.
#define	BOSSFLASHCOLORMAP			(17)*256
//#define YELLOWTEXTCOLORMAP      	(18)*256
#define SIXBUTTONINPUT1COLORMAP		((0x2600-0x100)>>1)
#define SIXBUTTONINPUT2COLORMAP		((0x2620-0x100)>>1)
#define SIXBUTTONINPUT3COLORMAP		((0x2640-0x100)>>1)
#define SIXBUTTONINPUT4COLORMAP		((0x2660-0x100)>>1)
#define SIXBUTTONINPUT5COLORMAP		((0x2680-0x100)>>1)
#define SIXBUTTONINPUT6COLORMAP		((0x26A0-0x100)>>1)
#define SIXBUTTONINPUT7COLORMAP		((0x26C0-0x100)>>1)
#define SIXBUTTONINPUT8COLORMAP		((0x26E0-0x100)>>1)
#define ANALOGBUTTONINPUT1COLORMAP	((0x2700-0x100)>>1)
#define ANALOGBUTTONINPUT2COLORMAP	((0x2720-0x100)>>1)
#define YELLOWTEXTCOLORMAP			((0x2740-0x100)>>1)
#define DARKLIMETEXTCOLORMAP		((0x2780-0x100)>>1)
#define DARKGREENTEXTCOLORMAP		((0x27C0-0x100)>>1)


#ifdef MARS
#define HWLIGHT(light) ((((255 - (light)) >> 4) & 15) * 256)
#else
#define HWLIGHT(light) -((255 - (light)) << 14) & 0xffffff
#endif

#define MINLIGHT 0

extern VINT viewportnum;
extern VINT anamorphicview;

extern VINT hardwareOptimized;
extern VINT upscalerOptimized;

/*
==============================================================================

					INTERNAL MAP TYPES

==============================================================================
*/

/*================ used by play and refresh */

typedef struct
{
	fixed_t		x,y;
} vertex_t;

struct line_s;

#define SF_FOF_INVISIBLE_TANGIBLE    1
#define SF_FOF_SWAPHEIGHTS           2
#define SF_FLOATBOB                  4
#define SF_AIRBOB                    8
#define SF_CRUMBLE                  16
#define SF_RESPAWN                  32
#define SF_FOF_CONTROLSECTOR        64
#define SF_CONVEYOR            128

typedef	struct
{
	fixed_t		floorheight, ceilingheight;

	SPTR        specialdata;		/* thinker_t for reversable actions */
	uint8_t		floorpic, ceilingpic;	/* if ceilingpic == (uint8_t)-1,draw sky */

	uint8_t		lightlevel, special;
	uint8_t		tag;
	uint8_t     flags;
	
	uint16_t    floor_xoffs; // Upper X, Lower Y.

	// killough 3/7/98: support flat heights drawn at another sector's heights
  	VINT        heightsec;    // other sector, or -1 if no other sector

	VINT        fofsec;

	VINT        specline; // Reference to a line of the sector for special reasons (i.e., FOF control line)
	VINT        extrasecdata; // TBD
} sector_t;

typedef struct sectorBBox_s
{
	struct sectorBBox_s *prev;
	struct sectorBBox_s *next;

	sector_t *sector;
	VINT bbox[4];
} sectorBBox_t;

sectorBBox_t *P_AddSectorBBox(sector_t *sector_, VINT bbox[4]);
VINT *P_GetSectorBBox(sector_t *sector);
void P_ChangeSectorPlayer(player_t *player);

typedef struct
{
	VINT tag;
	VINT bbox[4];
	mapvertex_t delta;
} polyobj_t;

extern VINT numpolyobjects;
extern polyobj_t *polyobjects;

typedef struct
{
	VINT		sector;
	uint8_t		texIndex;
	uint8_t		rowoffset;			/* add this to the calculated texture top */
	int16_t		textureoffset;		/* 8.4, add this to the calculated texture col */
} side_t;

typedef struct
{
	uint8_t toptexture;
	uint8_t midtexture;
	uint8_t bottomtexture;
} sidetex_t;

#define SIDETEX(side) (&sidetexes[(side)->texIndex])

typedef struct line_s
{
	VINT 		v1, v2;
	VINT		sidenum[2];			/* sidenum[1] will be -1 if one sided */
	VINT 		flags;
} line_t;

typedef struct lineinfo_s
{
	VINT line;
	uint8_t special;
	uint8_t tag;
} lineinfo_t;

#define I_TO_SS(x) (&subsectors[x])
#define SS_TO_I(x) (x - subsectors)
#define I_TO_SEC(x) (dpsectors[x])

//sector_t *I_TO_SEC(int16_t i);

#define SS_SECTOR(x) (I_TO_SEC(subsectors[x].isector))

#define LD_SIDESECTOR(ld,s) (I_TO_SEC(sides[(ld)->sidenum[s]].sector))
#define LD_FRONTSECTOR(ld) LD_SIDESECTOR(ld,0)
#define LD_BACKSECTOR(ld) ((ld)->sidenum[1] >= 0 ? LD_SIDESECTOR(ld,1) : NULL)
#define LD_IFRONTSECTOR(ld) (sides[(ld)->sidenum[0]].sector)
#define LD_IBACKSECTOR(ld) ((ld)->sidenum[1] >= 0 ? sides[ld->sidenum[1]].sector : -1)

typedef struct subsector_s
{
	VINT		firstline;
	VINT        isector;
} subsector_t;

typedef struct seg_s
{
	VINT 		v1, v2;
	VINT		sideoffset;
	VINT		linedef;
} seg_t;

typedef struct
{
	int16_t		x,y,dx,dy;			/* partition line */
	uint16_t	children[2];		/* if NF_SUBSECTOR its a subsector */
	uint16_t 	encbbox[2]; 		/* encoded bounding box for each child */
} node_t;

#define MIPLEVELS 4

#ifdef USE_DECALS
typedef struct
{
	VINT	mincol, maxcol;
	VINT	minrow, maxrow;
	VINT 	texturenum;
} texdecal_t;
#endif

typedef struct
{
//	char		naame[8];		/* for switch changing, etc */
	VINT		fullWidth;
	VINT		fullHeight;
	VINT        halfWidth;
	VINT        halfHeight;
	VINT        dblWidth;
	VINT        dblHeight;
	VINT		lumpnum;
#ifdef USE_DECALS
	uint16_t	decals;
#endif
#if MIPLEVELS > 1
	VINT		mipcount;
#endif
#ifdef MARS
	inpixel_t 	*data[MIPLEVELS];
#else
	pixel_t		*data[MIPLEVELS];			/* cached data to draw from */
#endif
#ifndef MARS
	int			usecount;		/* for precaching */
	int			pad;
#endif
} texture_t;

#define FLF_WAVY 1
#define FLF_ROTATE 2
#define FLF_COLOR 4 // Drawn as solid color
#define FLF_SPIN 8 // Records

typedef struct
{
#ifdef MARS
#if FLATMIPS
	inpixel_t 	*data[MIPLEVELS];
#else
	inpixel_t   *data[1];
#endif
#else
	pixel_t		*data[MIPLEVELS];			/* cached data to draw from */
#endif
	uint8_t width;
	uint8_t height;
	uint8_t flags;
	int8_t sizeShift;
} flattex_t;

/*
==============================================================================

						OTHER TYPES

==============================================================================
*/

/* Sprites are patches with a special naming convention so they can be  */
/* recognized by R_InitSprites.  The sprite and frame specified by a  */
/* thing_t is range checked at run time. */
/* a sprite is a patch_t that is assumed to represent a three dimensional */
/* object and may have multiple rotations pre drawn.  Horizontal flipping  */
/* is used to save space. Some sprites will only have one picture used */
/* for all views.   */

typedef struct
{
	VINT		lump;	/* lump to use for view angles 0-7 */
						/* if lump[1] == -1, use 0 for any position */
} spriteframe_t;

typedef struct
{
	short			numframes;
	short			firstframe; /* index in the spriteframes array */
} spritedef_t;

extern	spriteframe_t	*spriteframes;
extern	VINT 			*spritelumps;
extern	spritedef_t		sprites[NUMSPRITES];

/*
===============================================================================

							MAP DATA

===============================================================================
*/

extern	uint16_t			numvertexes;
extern	uint16_t			numsegs;
extern	uint16_t			numsectors;
extern  uint16_t            numstaticsectors;
extern  uint16_t            numdynamicsectors;
extern	uint16_t			numsubsectors;
extern	uint16_t			numnodes;
extern	uint16_t			numlines;
extern	uint16_t			numsides;
extern  uint16_t            numsidetexes;

extern 	uint16_t 		numlineinfos;
extern 	lineinfo_t 		*lineinfos;

extern	mapvertex_t	*vertexes;
extern	seg_t		*segs;
extern	sector_t	**dpsectors;
extern  sector_t    *static_sectors;
extern  sector_t    *dynamic_sectors;
extern  SPTR        *sector_thinglist;
extern	subsector_t	*subsectors;
extern	node_t		*nodes;
extern	line_t		*lines;
extern	side_t		*sides;
extern  sidetex_t   *sidetexes;

extern 	int16_t 	worldbbox[4];

/*============================================================================= */

extern VINT viewportNum;
extern const VINT numViewports;

/*
===============================================================================
=
= R_MulsW
=
= Signed 16x16 -> 32-bit product of the low 16 bits of a and b. GCC emits
= mul.l for int16_t operands that are not loaded straight from memory, so
= on MARS this forces muls.w.
===============================================================================
*/
#ifdef MARS
static ATTR_FORCE_INLINE
int R_MulsW(int a, int b)
{
	int r;
	__asm ("muls.w %1,%2\n\tsts macl,%0" : "=r"(r) : "r"(a), "r"(b) : "macl");
	return r;
}
#else
#define R_MulsW(a,b) ((int16_t)(a) * (int16_t)(b))
#endif

/*
===============================================================================
=
= R_PointOnSide
=
= Returns side 0 (front) or 1 (back)
===============================================================================
*/
ATTR_DATA_CACHE_ALIGN
static inline int R_PointOnSide (int x, int y, node_t *node)
{
	int32_t	dx,dy;
	int32_t r1, r2;

	dx = x - ((fixed_t)node->x << FRACBITS);
#ifdef MARS
	dx = (unsigned)dx >> FRACBITS;
	__asm volatile(
		"muls.w %0,%1\n\t"
		: : "r"(node->dy), "r"(dx) : "macl", "mach");
#else
	dx >>= FRACBITS;
	r1 = node->dy * dx;
#endif

	dy = y - ((fixed_t)node->y << FRACBITS);
#ifdef MARS
	dy = (unsigned)dy >> FRACBITS;
	__asm volatile(
		"sts macl, %0\n\t"
		"muls.w %2,%3\n\t"
		"sts macl, %1\n\t"
		: "=&r"(r1), "=&r"(r2) : "r"(dy), "r"(node->dx) : "macl", "mach");
#else
	dy >>= FRACBITS;
	r2 = dy * node->dx;
#endif

    return (r1 <= r2);
}

//
// To get a global angle from Cartesian coordinates, the coordinates are
// flipped until they are in the first octant of the coordinate system,
// then the y (<= x) is scaled and divided by x to get a tangent (slope)
// value which is looked up in the tantoangle table.
//
#define R_PointToAngle(x,y) R_PointToAngle2(vd.viewx,vd.viewy,x,y)
void	R_InitData (void);
void	R_SetViewportSize(int num);
int		R_DefaultViewportSize(void); // returns the viewport id for fullscreen, low detail mode
void	R_SetDrawMode(void);
void    R_SetFlatData(int f, uint8_t *start, int size);
void    R_ResetTextures(void);
int		R_SetupMDPalettes(const char *name, int palettes_lump, int bank, int flags);
void	R_SetupBackground(const char *background, int palettes_lump, int copper_lump);
void	R_SetupMDSky(const char *name, int palettes_lump);
int		R_SetupLetterBox(int border_type);
int		R_SetupCopperTable(const char *background, int copper_lump, int table_bank);
void	R_SetupLevel(int gamezonemargin, char *background, int border_type);
void	R_SetupTextureCaches(int gamezonemargin);
// killough 4/13/98: fake floors/ceilings for deep water / fake ceilings:
const sector_t *R_FakeFlat(const sector_t *, sector_t *, boolean) ATTR_DATA_CACHE_ALIGN;

#define PLANECOLSHIFT 2

typedef void (*drawcol_t)(int, int, int, int, fixed_t, fixed_t, inpixel_t*, int);
typedef void (*drawskycol_t)(int, int, int);
typedef void (*drawspan_t)(int, int, int, int, fixed_t, fixed_t, fixed_t, fixed_t, inpixel_t*, int, int);
typedef void (*drawspancolor_t)(int, int, int, int);

extern drawcol_t drawcol;
extern drawcol_t drawcolflipped;
extern drawcol_t drawcolnpo2;
extern drawcol_t drawcollow;
extern drawspan_t drawspan;
extern drawspancolor_t drawspancolor;

#ifdef MDSKY
extern drawskycol_t drawskycol;
#endif
extern drawcol_t draw32xskycol;

#ifdef HIGH_DETAIL_SPRITES
extern drawcol_t drawspritecol;
#endif

/* to get a global angle from cartesian coordinates, the coordinates are */
/* flipped until they are in the first octant of the coordinate system, then */
/* the y (<=x) is scaled and divided by x to get a tangent (slope) value */
/* which is looked up in the tantoangle[] table.  The +1 size is to handle */
/* the case when x==y without additional checking. */
#define	SLOPERANGE	2048
#define	SLOPEBITS	11
#define	DBITS		(FRACBITS-SLOPEBITS)

#ifdef MARS
extern angle_t* const tantoangle;
#else
extern const angle_t tantoangle[SLOPERANGE + 1];
#endif

extern  fixed_t *yslopetab;
extern	fixed_t *yslope/*[SCREENHEIGHT]*/;
extern	uint16_t *distscale/*[SCREENWIDTH]*/;

#define OPENMARK 0xff00
#ifdef MARS
#define MARKEDOPEN(x) ((int8_t)((x)>>8) == -1)
#else
#define MARKEDOPEN(x) ((x) == OPENMARK)
#endif

#define EFFECTS_DISTORTION_ENABLED			0x01
#define EFFECTS_COPPER_ENABLED				0x02
#define EFFECTS_COPPER_REFRESH				0x04
#define EFFECTS_COPPER_BRIGHTNESS_CHANGE	0x20
#define EFFECTS_COPPER_INDEX_CHANGE			0x40
#define EFFECTS_COPPER_SKY_IN_VIEW			0x80

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern uint8_t	sky_in_view;
extern uint8_t	effects_flags;
extern uint8_t	copper_table_selection;
extern int8_t	copper_table_brightness;

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern short distortion_filter_index;

#ifdef MARS
__attribute__((aligned(4)))
#endif
extern unsigned int distortion_line_bit_shift[8];	// Last index unused; only for making the compiler happy.

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern short copper_color_index;

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern short copper_vertical_offset;

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern short copper_vertical_rate;

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern unsigned short copper_neutral_color[2];

#ifdef MARS
__attribute__((aligned(2)))
#endif
extern unsigned short copper_table_height;

#ifdef MARS
__attribute__((aligned(4)))
#endif
extern unsigned short *copper_source_table[2];

#ifdef MARS
__attribute__((aligned(4)))
#endif
extern unsigned short *copper_buffer;

extern uint8_t *skystretch/*[SCREENWIDTH/2]*/;

#ifdef MARS
__attribute__((aligned(16)))
#endif
extern pixel_t* viewportbuffer;

/* The xtoviewangleangle[] table maps a screen pixel to the lowest viewangle */
/* that maps back to x ranges from clipangle to -clipangle */
extern	uint16_t		*xtoviewangle/*[SCREENWIDTH+1]*/;

#ifdef MARS
extern	const fixed_t		finetangent_[FINEANGLES/4];
fixed_t finetangent(angle_t angle) ATTR_DATA_CACHE_ALIGN ATTR_OPTIMIZE_EXTREME;
#else
extern	const fixed_t		finetangent_[FINEANGLES/2];
#define finetangent(x)		finetangent_[x]
#endif

extern	VINT			*validcount;
extern	VINT			framecount;

#ifndef MARS
extern	int		phasetime[9];
#endif


typedef enum 
{
	og_none,
	og_title,
	og_about
	//TODO: Add HUD, title card, and other types of overlay graphics?
} overlaygraphics_t;

extern overlaygraphics_t overlay_graphics;



/* */
/* R_data.c */
/* */
//extern	texture_t	*skytexturep;
extern	uint8_t		*skytexturep;

extern	VINT		numtextures;
extern	texture_t	*textures;
extern 	boolean 	texmips;

#ifdef USE_DECALS
extern 	VINT 		numdecals;
extern 	texdecal_t  *decals;
#endif

extern	uint8_t			*flattranslation;		/* for global animation */
extern	uint8_t			*texturetranslation;	/* for global animation */
extern	flattex_t		*flatpixels;
typedef struct
{
	uint8_t width;
	uint8_t height;
} flatsize_t;
const flatsize_t *GetFlatSize(int index);

extern	VINT		firstflat, numflats;

//extern	VINT		firstsprite, endsprite;
boolean IsSpriteLump(int lump);

extern int8_t* dc_colormaps;
extern int8_t* dc_colormaps2;

extern uint8_t* dc_playpals, *dc_cshift_playpals;

extern void R_FadePalette(const uint8_t *in, int idx, uint8_t *out);

#define PALETTE_SHIFT_CONVENTIONAL_FADE_TO_WHITE	0x01
#define PALETTE_SHIFT_CONVENTIONAL_FADE_TO_BLACK	0x06
#define PALETTE_SHIFT_CLASSIC_FADE_TO_BLACK			0x81

void R_FadeMDPaletteFromBlack(int i);

#ifdef MARS
#define R_CheckPixels(lumpnum) (void *)(W_POINTLUMPNUM(lumpnum))

// auto-detect presence of jagobj_t header
void *R_SkipJagObjHeader(void *data, int size, int width, int height);
#endif

void R_InitTextures(void);
void R_InitFlats(void);
int	R_FlatNumForName(const char* name);
int	R_CheckTextureNumForName(const char* name);
void	R_InitMathTables(void);
void	R_InitSpriteDefs(const char** namelist);
void R_InitColormap();
#ifdef USE_DECALS
boolean R_CompositeColumn(int colnum, int numdecals, texdecal_t *decals, inpixel_t *src, inpixel_t *dst, int height, int miplevel) ATTR_DATA_CACHE_ALIGN;
#endif

/*
==============================================================================

					TEXTURE CACHING

==============================================================================
*/
typedef struct
{
	int reqcount_le;
	int reqfreed;

	int zonesize;
	void* zone;
} r_texcache_t;

typedef struct
{
	uint16_t pixels;
	VINT lifecount;
	void** userp;
	void *userpold;
} texcacheblock_t;

extern r_texcache_t r_texcache;

#define CACHE_FRAMES_DEFAULT 15

void R_InitTexCache(r_texcache_t* c);
void R_InitTexCacheZone(r_texcache_t* c, int zonesize);
void R_AddToTexCache(r_texcache_t* c, int id, int pixels, void **userp);
void R_ClearTexCache(r_texcache_t* c);
boolean R_InTexCache(r_texcache_t* c, void *p) ATTR_DATA_CACHE_ALIGN;
boolean R_TouchIfInTexCache(r_texcache_t* c, void *p);
void R_PostTexCacheFrame(r_texcache_t* c);

/*
==============================================================================

					COMMAND QUE STRUCTURES

==============================================================================
*/

#define	AC_ADDFLOOR			1
#define	AC_ADDCEILING		2
#define	AC_TOPTEXTURE		4
#define	AC_BOTTOMTEXTURE	8
#define	AC_NEWCEILING		16
#define	AC_NEWFLOOR			32
#define	AC_TOPSIL			64
#define	AC_BOTTOMSIL		128
#define	AC_SOLIDSIL			256
#define	AC_ADDSKY			512
#define	AC_DRAWN			1024
#define	AC_MIDTEXTURE		2048
#define	AC_ADDFLOORSKY		4096
#define AC_FOFSIDE          8192
#define AC_FOFBOTTOM        16384
#define AC_FOFTOP           32768

typedef union visplane_key_u
{
	struct {
		uint8_t flat;
		uint8_t light;
		uint16_t offs;
	} parts;
	uint32_t compare;
} visplane_key_t;

typedef struct
{
/* */
/* filled in by early prep */
/* */
	/* !!! THE FOLLOWING SECTION MUST BE LARGE ENOUGH */
	/* !!! TO ACCOMODATE VISSPRITE_T STRUCTURE, GETS */
	/* !!! OVERWRITTEN AFTER PHASE 7 - BEGIN */
	fixed_t		uzstart;	/* u = ustep*(x-start) * iscale(x) */
	fixed_t 	uoffset;    /* u at x = start */
	fixed_t		uzstep;		/* u is linear in x */

	int			t_topheight;
	int			t_bottomheight;
	int			t_texturemid;

	int			b_bottomheight;
	int			b_texturemid;
	int			b_topheight;

	int         fof_texturemid;

	/* !!! THE SECTION ABOVE MUST BE LARGE ENOUGH */
	/* !!! TO ACCOMODATE VISSPRITE_T STRUCTURE, GETS */
	/* !!! OVERWRITTEN AFTER PHASE 7 - END */

	int 		m_texturemid;

	VINT 	m_texturenum;
#if MIPLEVELS > 1
	VINT     newmiplevels; // 0 is lower, 1 is upper
#endif
	VINT     fof_texturenum; // wall texture for FOF
	int16_t  fof_sideThickness;
	VINT     t_texturenum;
	VINT     b_texturenum;

	VINT     floorpicnum;
	VINT     ceilpicnum;

	short     seglightlevel;
	// An extra 16 bits available here!

#ifdef FLOOR_OVER_FLOOR
	fixed_t backfofHeight; // backsector FOF
	visplane_key_t backfofInfo; // backsector FOF
	fixed_t frontfofHeight;
	visplane_key_t frontfofInfo;
#endif

	fixed_t			scalestep;		/* polar angle to start at phase1, then scalestep after phase2 */
	fixed_t	scalefrac;

	uint16_t	actionbits;
	uint16_t	floor_offs;

/* */
/* filled in by bsp */
/* */
	VINT			start;
	VINT			stop;					/* inclusive x coordinates */

	fixed_t			floorheight;
	fixed_t			ceilingheight;
	fixed_t         floornewheight;
	fixed_t         ceilingnewheight;

	union
	{
		seg_t			*seg;
		mapvertex_t		v1;
	};

	union
	{
		mapvertex_t		v2;
	};

	uint16_t 		*clipbounds;
} viswall_t;

#define UPPER8(x) ((uint8_t)((uint16_t)x >> 8))
#define LOWER8(x) ((uint8_t)((uint16_t)x & 0xff))
#define SETUPPER8(x, y) {\
x &= 0x00ff; \
x |= (((uint16_t)(y)) << 8); \
}
#define SETLOWER8(x, y) {\
x &= 0xff00; \
x |= (((uint16_t)(y)) & 0xff); \
}
#define UPPER16(x) ((uint16_t)((uint32_t)x >> 16))
#define LOWER16(x) ((uint16_t)((uint32_t)x & 0xffff))
#define SETUPPER16(x, y) {\
x &= 0x0000ffff; \
x |= (((uint32_t)(y)) << 16); \
}
#define SETLOWER16(x, y) {\
x &= 0xffff0000; \
x |= (((uint32_t)(y)) & 0xffff); \
}

#define	MAXWALLCMDS		160

/* A vissprite_t is a thing that will be drawn during a refresh */
typedef struct vissprite_s
{
	VINT		x1, x2;			/* clipped to screen edges column range */
	fixed_t		startfrac;		/* horizontal position of x1 */
	fixed_t		xscale;
	fixed_t		xiscale;		/* negative if flipped */
	fixed_t		yscale;
	fixed_t		texturemid;
	uint16_t 	patchnum;		// upper byte indicates high detail draw
	uint16_t	colormap;
	short		gx,gy;	/* global coordinates */
	VINT        heightsec;
	VINT		patchheight;
//	void 		*colormaps;
#ifndef MARS
	pixel_t		*pixels;		/* data patch header references */
#endif
} vissprite_t;

#define	MAXVISSPRITES	MAXWALLCMDS

#define	MAXOPENINGS		SCREENWIDTH*20

#define	MAXVISSSEC		128

#define VPFLAGS_ISFOF      1
#define VPFLAGS_DIDSEG     2

typedef struct visplane_s
{
	fixed_t		height;
	VINT		minx, maxx;
	visplane_key_t key;
	
	VINT        flags;
	struct visplane_s	*next;
	unsigned short		*open/*[SCREENWIDTH+2]*/;		/* top<<8 | bottom */ /* leave pads for [minx-1]/[maxx+1] */
} visplane_t;

#define	MAXVISPLANES	32

#define NUM_VISPLANES_BUCKETS 32

void R_MarkOpenPlane(visplane_t* pl, int lo, int hi)
ATTR_DATA_CACHE_ALIGN
;

void R_MarkOpenPlaneFOF(visplane_t* pl)
ATTR_DATA_CACHE_ALIGN
;

visplane_t *R_FindPlaneFOF(fixed_t height, uint32_t compare,
	int start, int stop)
ATTR_DATA_CACHE_ALIGN
;
visplane_t *R_FindPlane(fixed_t height, uint32_t compare,
	int start, int stop)
ATTR_DATA_CACHE_ALIGN
;

void R_InitClipBounds(uint32_t *clipbounds)
ATTR_DATA_CACHE_ALIGN
;

#define MAX_COLUMN_LENGTH 128
#if MIPLEVELS > 1
#define COLUMN_CACHE_SIZE MAX_COLUMN_LENGTH * 2
#else
#define COLUMN_CACHE_SIZE MAX_COLUMN_LENGTH
#endif

typedef struct
#ifdef MARS
__attribute__((aligned(16)))
#endif
{
	fixed_t		viewx, viewy, viewz;
	angle_t		viewangle,aimingangle;
	sector_t 	*viewsector;
	subsector_t *viewsubsector;
	sector_t    *heightsec;
	sector_t    *fofsec;
	fixed_t		viewcos, viewsin;
	int32_t		rcpcenterx;	/* 2^32 / centerX, for dividing by centerX with a multiply */
	player_t	*viewplayer;
	boolean     underwater;
	VINT        viewx_t;
	VINT        viewy_t;
	VINT		lightlevel;
	VINT		displayplayer;
	VINT		fixedcolormap;
	VINT 		viewisubsector;

	/* */
	/* walls */
	/* */
	viswall_t * volatile viswalls/*[MAXWALLCMDS] __attribute__((aligned(16)))*/;
	viswall_t * volatile lastwallcmd;
	int * volatile viswallextras; // Just a place to hold a pointer for gsortedvisplanes

	/* */
	/* sprites */
	/* */
#ifdef MARS
	__attribute__((aligned(16)))
#endif
	viswall_t	* volatile vissprites/*[MAXVISSPRITES]*/;
	viswall_t   * volatile vispsprite_p, * volatile vissprite_p;
	volatile int sprscreenhalf; /* sprite draw split point, set by R_SortSprites */
	viswall_t	* volatile vispsprites/*[NUMPSPRITES]*/;

	/* sorted sprite keys, [0] = count; in the work buffer, because */
	/* the secondary CPU keeps drawing sprites after R_RenderPlayerView */
	/* returns. Shares memory with sortedvisplanes. */
	int * volatile gsortedsprites;

	/* */
	/* subsectors */
	/* */
	volatile VINT		*vissectors/*[MAXVISSSEC]*/, *lastvissector;

	/* per-frame {cos, sin} of each column's view angle, times distscale, */
	/* >> PLANECOLSHIFT to fit 16 bits */
	int16_t	*planecols/*[SCREENWIDTH*2]*/;

	/* */
	/* planes */
	/* */
#ifdef MARS
	__attribute__((aligned(16)))
#endif
	visplane_t		* volatile visplanes/*[MAXVISPLANES]*/, * volatile lastvisplane;
	int * volatile gsortedvisplanes;
	visplane_t * volatile * visplanes_hash;

	/* */
	/* openings / misc refresh memory */
	/* */
	unsigned short	* volatile segclip, * volatile lastsegclip;

	uint8_t *columncache[2]; // composite column cache for both CPUs

#ifdef MARS
	__attribute__((aligned(16)))
#endif
	volatile VINT *pvissector;
	volatile mobj_t *psecthing;
} viewdef_t;

extern	viewdef_t	vd;

#endif		/* __R_LOCAL__ */
