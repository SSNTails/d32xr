/*
  CALICO

  Renderer phase 7 - Visplanes
*/

#include "r_local.h"
#ifdef MARS
#include "mars.h"
#endif

#define LIGHTCOEF (0x7ffffu << SLOPEBITS)
#define MIPSCALE (1<<24)

struct localplane_s;

typedef struct localplane_s
{
    visplane_t* pl;
    const int16_t *cols;
    fixed_t height;
    angle_t angle;
    fixed_t x, y;
    uint16_t xoff;
    uint16_t yoff;
    uint16_t flags;
    int16_t sizeShift;
#ifndef SIMPLELIGHT
    int lightmin;
#endif
    int lightmax;
#ifndef SIMPLELIGHT
    int lightsub, lightcoef;
#endif
    fixed_t basexscale, baseyscale;

#ifdef MARS
#ifdef FLATMIPS
    inpixel_t* ds_source[MIPLEVELS];
#else
    inpixel_t* ds_source[1];
#endif
#else
    pixel_t* ds_source[MIPLEVELS];
#endif
#if MIPLEVELS > 1 && FLATMIPS
    unsigned maxmip;
    int mipsize[MIPLEVELS];
#endif
    angle_t spinAngle;
    fixed_t spinBaseX, spinBaseY;
    fixed_t spinBaseXScale, spinBaseYScale;
    fixed_t spinCos, spinSin;
} localplane_t;

static void R_MapFlatPlane(localplane_t* lpl, int y, int x, int x2) ATTR_DATA_CACHE_ALIGN;
static void R_MapColorPlane(localplane_t* lpl, int y, int x, int x2) ATTR_DATA_CACHE_ALIGN;
static void R_PlaneLoop(localplane_t* lpl) ATTR_DATA_CACHE_ALIGN;
static void R_DrawPlanes2(int isFOF) ATTR_DATA_CACHE_ALIGN;

static int  R_TryLockPln(void) ATTR_DATA_CACHE_ALIGN;
static void R_LockPln(void) ATTR_DATA_CACHE_ALIGN;
static void R_UnlockPln(void) ATTR_DATA_CACHE_ALIGN;
static visplane_t* R_GetNextPlane(uint16_t *sortedvisplanes) ATTR_DATA_CACHE_ALIGN;

void R_DrawPlanes(void) __attribute__((noinline));

static char pl_lock = 0;
#ifdef MARS
#define pl_next MARS_SYS_COMM6
#else
static int pl_next = 0;
#endif



const int8_t wave_table[128] =
{
      0,   0,   1,   2,   3,   3,   4,   5,   5,   6,   7,   7,   8,   9,   9,  10,
     10,  11,  11,  12,  12,  13,  13,  14,  14,  14,  14,  15,  15,  15,  15,  15,
     15,  15,  15,  15,  15,  15,  14,  14,  14,  14,  13,  13,  12,  12,  11,  11,
     10,  10,   9,   9,   8,   7,   7,   6,   5,   5,   4,   3,   3,   2,   1,   0,
      0,  -1,  -2,  -3,  -4,  -4,  -5,  -6,  -6,  -7,  -8,  -8,  -9, -10, -10, -11,
    -11, -12, -12, -13, -13, -14, -14, -15, -15, -15, -15, -16, -16, -16, -16, -16,
    -16, -16, -16, -16, -16, -16, -15, -15, -15, -15, -14, -14, -13, -13, -12, -12,
    -11, -11, -10, -10,  -9,  -8,  -8,  -7,  -6,  -6,  -5,  -4,  -4,  -3,  -2,  -1
};

static unsigned R_SpinSpanLength(fixed_t frac, fixed_t step, uint32_t period, unsigned remaining)
{
    uint32_t remainder = (uint32_t)frac & (period - 1);
    uint32_t distance;
    uint32_t speed;
    uint32_t length;
    fixed_t ratio;

    if (step == 0)
        return remaining;

    speed = step > 0 ? (uint32_t)step : 0 - (uint32_t)step;
    if (speed >= period)
        return 1;

    if (step > 0)
    {
        distance = period - remainder;
        if (speed * remaining < distance)
            return remaining;
        ratio = FixedDiv((fixed_t)distance, (fixed_t)speed);
        length = ((uint32_t)ratio + FRACUNIT - 1) >> FRACBITS;
    }
    else
    {
        distance = remainder;
        if (remaining > 1 && speed * (remaining - 1) <= distance)
            return remaining;
        ratio = FixedDiv((fixed_t)distance, (fixed_t)speed);
        length = (uint32_t)ratio >> FRACBITS;
        if ((uint32_t)ratio & (FRACUNIT - 1))
            ++length;
        if (length == 0)
            length = 1;
    }

    if (length < 1)
        length = 1;
    if (length > remaining)
        length = remaining;

    return (unsigned)length;
}

static void R_DrawSpinningSpan(int y, int x, int x2, int light,
    fixed_t xfrac, fixed_t yfrac, fixed_t xstep, fixed_t ystep,
    fixed_t mapXfrac, fixed_t mapYfrac, fixed_t mapXstep, fixed_t mapYstep,
    localplane_t* lpl, inpixel_t* source, int mipsizeX, int mipsizeY, unsigned miplevel)
{
#ifdef FLATDRAW2X
    const uint32_t mapPeriod = 128 << FRACBITS;
#else
    const uint32_t mapPeriod = 256 << FRACBITS;
#endif
    const fixed_t mapCenter = (fixed_t)(mapPeriod >> 1);
    int remaining = x2 - x + 1;

    while (remaining > 0)
    {
        unsigned countX = R_SpinSpanLength(mapXfrac, mapXstep, mapPeriod, remaining);
        unsigned countY = R_SpinSpanLength(mapYfrac, mapYstep, mapPeriod, remaining);
        unsigned count = countX < countY ? countX : countY;
        fixed_t tileCenterX = (fixed_t)((uint32_t)mapXfrac & ~(mapPeriod - 1)) + mapCenter;
        fixed_t tileCenterY = (fixed_t)((uint32_t)mapYfrac & ~(mapPeriod - 1)) + mapCenter;
        fixed_t offsetX = -((fixed_t)lpl->xoff << FRACBITS);
        fixed_t offsetY = (fixed_t)lpl->yoff << FRACBITS;
        fixed_t translateX = tileCenterX - FixedMul(tileCenterX, lpl->spinCos)
            - FixedMul(tileCenterY, lpl->spinSin)
            + FixedMul(offsetX, lpl->spinCos) + FixedMul(offsetY, lpl->spinSin) - offsetX;
        fixed_t translateY = tileCenterY - FixedMul(tileCenterY, lpl->spinCos)
            + FixedMul(tileCenterX, lpl->spinSin)
            + FixedMul(offsetY, lpl->spinCos) - FixedMul(offsetX, lpl->spinSin) - offsetY;
        fixed_t translateYTexels = translateY * mipsizeY;

        if (lpl->sizeShift > 0)
            translateYTexels <<= lpl->sizeShift;
        else if (lpl->sizeShift < 0)
            translateYTexels >>= -lpl->sizeShift;

#if MIPLEVELS > 1 && FLATMIPS
        {
            unsigned m = miplevel;
            while (m-- > 0)
            {
                translateX >>= 1;
                translateYTexels >>= 2;
            }
        }
#endif

        drawspan(y, x, x + count - 1, light, xfrac + translateX, yfrac + translateYTexels,
            xstep, ystep, source, mipsizeX, mipsizeY);

        xfrac = (fixed_t)((uint32_t)xfrac + (uint32_t)xstep * count);
        yfrac = (fixed_t)((uint32_t)yfrac + (uint32_t)ystep * count);
        mapXfrac = (fixed_t)((uint32_t)mapXfrac + (uint32_t)mapXstep * count);
        mapYfrac = (fixed_t)((uint32_t)mapYfrac + (uint32_t)mapYstep * count);
        x += count;
        remaining -= count;
    }
}

//
// Render the horizontal spans determined by R_PlaneLoop
//
static void R_MapFlatPlane(localplane_t* lpl, int y, int x, int x2)
{
    fixed_t distance;
    fixed_t xfrac, yfrac, xstep, ystep;
#ifdef SIMPLELIGHT
    const int light = lpl->lightmax;
#else
    int light;
    unsigned scale;
#endif
    unsigned miplevel, mipsizeX, mipsizeY;

    distance = FixedMul(lpl->height, yslope[y]);

#if (MARS && !SIMPLELIGHT)
    volatile int32_t t;
    __asm volatile (
        "mov #-128, r0\n\t"
        "add r0, r0 /* r0 is now 0xFFFFFF00 */ \n\t"
        "mov #0, %0\n\t"
        "mov.l %2, @(16, r0) /* set high bits of the 64-bit dividend */ \n\t"
        "mov.l %1, @(0, r0) /* set 32-bit divisor */ \n\t"
        "mov #0, %0\n\t"
        "mov.l %0, @(20, r0) /* set low  bits of the 64-bit dividend, start divide */\n\t"
        : "=&r" (t) : "r" (distance), "r"(lpl->lightcoef) : "r0");
#endif

    xstep = FixedMul(distance, lpl->basexscale);
    ystep = FixedMul(distance, lpl->baseyscale);

    const int flatnum = lpl->pl->key.parts.flat;

#if MIPLEVELS > 1 && FLATMIPS
    miplevel = (unsigned)distance / MIPSCALE;
    if (miplevel > lpl->maxmip)
        miplevel = lpl->maxmip;
    mipsize = lpl->mipsize[miplevel];
    mipsizeX = mipsizeY = mipsize;
#else
    miplevel = 0;
    mipsizeX = flatpixels[flatnum].width;
    mipsizeY = flatpixels[flatnum].height;
#endif

    if (lpl->flags & FLF_SPIN)
    {
        fixed_t length = FixedMul(distance, distscale[x] << 1);
        angle_t angle = (lpl->angle + (xtoviewangle[x] << FRACBITS)) >> ANGLETOFINESHIFT;

        xfrac = FixedMul(finecosine(angle), length);
        xfrac = lpl->x + xfrac - (lpl->xoff << FRACBITS);
        yfrac = FixedMul(finesine(angle), length);
        yfrac = lpl->y - yfrac + (lpl->yoff << FRACBITS);
    }
    else if (lpl->flags & FLF_ROTATE)
    {
        xfrac = lpl->x - FixedMul(distance, lpl->cols[x*2+1] << PLANECOLSHIFT);
        yfrac = lpl->y - FixedMul(distance, lpl->cols[x*2+0] << PLANECOLSHIFT);
    }
    else
    {
        xfrac = lpl->x + FixedMul(distance, lpl->cols[x*2+0] << PLANECOLSHIFT);
        yfrac = lpl->y - FixedMul(distance, lpl->cols[x*2+1] << PLANECOLSHIFT);
    }
    yfrac *= mipsizeY;

    if (lpl->sizeShift > 0)
    {
        yfrac <<= lpl->sizeShift;
        ystep <<= lpl->sizeShift;
    }
    else if (lpl->sizeShift < 0)
    {
        yfrac >>= -lpl->sizeShift;
        ystep >>= -lpl->sizeShift;
    }

//    xfrac = FixedMul(xfrac, mipsizeX << FRACBITS);
//    yfrac = FixedMul(yfrac, mipsizeY << FRACBITS);

#if MIPLEVELS > 1 && FLATMIPS
    if (miplevel > 0) {
        unsigned m = miplevel;
        do {
            xfrac >>= 1, xstep >>= 1;
            yfrac >>= 2, ystep >>= 2;
        } while (--m);
    }
#endif

#ifndef SIMPLELIGHT
    if (lpl->lightcoef != 0)
    {
#ifdef MARS
        __asm volatile (
            "mov #-128, r0\n\t"
            "add r0, r0 /* r0 is now 0xFFFFFF00 */ \n\t"
            "mov.l @(20,r0), %0 /* get 32-bit quotient */ \n\t"
            : "=r" (scale) : : "r0");
#else
        scale = (lpl->lightcoef << SLOPEBITS) / distance;
#endif

        light = scale;
        light -= lpl->lightsub;
        if (light < lpl->lightmin)
            light = lpl->lightmin;
        else if (light > lpl->lightmax)
            light = lpl->lightmax;
        light >>= FRACBITS;

        // transform to hardware value
        light = HWLIGHT(light);
    }
    else
    {
        light = lpl->lightmax;
    }
#endif

    if (!(lpl->flags & FLF_SPIN))
    {
        if (lpl->flags & FLF_WAVY)
        {
            const int x_offset = 0;
            const int y_offset = 56;
            const int x_rate = leveltime << 1;
            const int y_rate = x_rate + leveltime;
            const int x_length = distance >> 15;
            const int y_length = distance >> 15;

            const int xfrac_inc = (wave_table[(x_offset + x_rate + x_length) & 127] << (FRACBITS-4));
            const int yfrac_inc = (wave_table[(y_offset + y_rate + y_length) & 127] << (FRACBITS-0));

            xfrac += xfrac_inc;
            yfrac += yfrac_inc;

            if (IsTitleScreen()) {
                // More dramatic for the title screen.
                xfrac += (xfrac_inc << 1);
                yfrac += (yfrac_inc << 1);
            }
        }

        drawspan(y, x, x2, light, xfrac, yfrac, xstep, ystep,
            lpl->ds_source[miplevel], mipsizeX, mipsizeY);
    }
    else
    {
        fixed_t length = FixedMul(distance, distscale[x] << 1);
        angle_t baseangle = (lpl->angle - lpl->spinAngle
            + (xtoviewangle[x] << FRACBITS)) >> ANGLETOFINESHIFT;
        fixed_t mapXfrac = lpl->spinBaseX + FixedMul(finecosine(baseangle), length);
        fixed_t mapYfrac = lpl->spinBaseY - FixedMul(finesine(baseangle), length);
        fixed_t mapXstep = FixedMul(distance, lpl->spinBaseXScale);
        fixed_t mapYstep = FixedMul(distance, lpl->spinBaseYScale);

        R_DrawSpinningSpan(y, x, x2, light, xfrac, yfrac, xstep, ystep,
            mapXfrac, mapYfrac, mapXstep, mapYstep,
            lpl, lpl->ds_source[miplevel], mipsizeX, mipsizeY, miplevel);
    }
}

//
// Render the horizontal spans determined by R_PlaneLoop for a single color
//
static void R_MapColorPlane(localplane_t* lpl, int y, int x, int x2)
{
    int remaining = x2 - x + 1;

    if (remaining <= 0)
        return; // nothing to draw (shouldn't happen)

    const int color_index = lpl->ds_source[0][0];

    drawspancolor(y, x, x2, color_index);
}

//
// Determine the horizontal spans of a single visplane
//
static void R_PlaneLoop(localplane_t *lpl)
{
    int pl_x, pl_stopx;
    uint16_t *pl_openptr;
    unsigned t1, t2, b1, b2, pl_oldtop, pl_oldbottom;
    int16_t spanstart[SCREENHEIGHT];
    visplane_t* pl = lpl->pl;
    void (*mapplane)(localplane_t*, int, int, int);

    pl_x       = pl->minx;
    pl_stopx   = pl->maxx + 1;

    // see if there is any open space
    if(pl_x >= pl_stopx)
        return; // nothing to map

    pl_openptr = &pl->open[pl_x];

//    if (pl->isFOF)
//        CONS_Printf("Top: %d, Bottom: %d", UPPER8(pl->open[pl_x]), LOWER8(pl->open[pl_x]));

    t1 = OPENMARK;
    b1 = t1 & 0xff;
    t1 >>= 8;
    t2 = *pl_openptr;

    if (lpl->flags & FLF_COLOR)
        mapplane = &R_MapColorPlane;
    else
        mapplane = &R_MapFlatPlane;
  
    do
    {
        int x2;

        b2 = t2 & 0xff;
        t2 >>= 8;

        pl_oldtop = t2;
        pl_oldbottom = b2;

        x2 = pl_x - 1;

        // top diffs
        while (t1 < t2 && t1 <= b1)
        {
            mapplane(lpl, t1, spanstart[t1], x2);
            ++t1;
        }

        // bottom diffs
        while (b1 > b2 && b1 >= t1)
        {
            mapplane(lpl, b1, spanstart[b1], x2);
            --b1;
        }

        if (pl_x == pl_stopx)
            break;

        while (t2 < t1 && t2 <= b2)
        {
            // top dif spanstarts
            spanstart[t2] = pl_x;
            ++t2;
        }

        while (b2 > b1 && b2 >= t2)
        {
            // bottom dif spanstarts
            spanstart[b2] = pl_x;
            --b2;
        }

        b1 = pl_oldbottom;
        t1 = pl_oldtop;
        t2 = ++pl_x < pl_stopx ? *++pl_openptr : OPENMARK;
    }
    while(1);
}

static int R_TryLockPln(void)
{
    int res;

    __asm volatile (\
       "tas.b %1\n\t" \
        "movt %0\n\t" \
        : "=&r" (res) \
        : "m" (pl_lock) \
    );

    return res != 0;
}

static void R_LockPln(void)
{
    while (!R_TryLockPln());
}

static void R_UnlockPln(void)
{
    pl_lock = 0;
}

static visplane_t *R_GetNextPlane(uint16_t *sortedvisplanes)
{
    int p;

    R_LockPln();

    p = pl_next;
    pl_next = p + 1;

    R_UnlockPln();

#ifdef MARS
    if (p + vd.visplanes + 1 >= vd.lastvisplane)
        return NULL;
    return vd.visplanes + sortedvisplanes[p*2+1];
#else
    visplane_t *pl = vd.visplanes + p + 1;
    return pl == vd.lastvisplane ? NULL : pl;
#endif
}

static void R_DrawPlanes2(int isFOF)
{
    angle_t angle;
    localplane_t lpl;
    visplane_t* pl;
    fixed_t basexscale, baseyscale;

#ifdef MARS
    Mars_ClearCacheLine(&vd.lastvisplane);
    Mars_ClearCacheLine(&vd.gsortedvisplanes);
    Mars_ClearCacheLines(vd.gsortedvisplanes, (MAXVISPLANES * sizeof(*vd.gsortedvisplanes) + 15) / 16);
    Mars_ClearCacheLines(vd.planecols, (SCREENWIDTH * 2 * sizeof(*vd.planecols)) / 16);
#endif

    if (vd.gsortedvisplanes == NULL)
        return;

    angle = vd.viewangle >> ANGLETOFINESHIFT;
    basexscale = FixedDiv(finesine(angle), centerXFrac);
    baseyscale = FixedDiv(finecosine(angle), centerXFrac);

    lpl.cols = vd.planecols;

    while ((pl = R_GetNextPlane((uint16_t *)vd.gsortedvisplanes)) != NULL)
    {
        int light;

        if (!isFOF && (pl->flags & VPFLAGS_ISFOF))
            continue;
        else if (isFOF && !(pl->flags & VPFLAGS_ISFOF))
            continue;
        
#ifdef MARS
        Mars_ClearCacheLines(pl, (sizeof(visplane_t) + 31) / 16);
#endif
        
        if (pl->minx > pl->maxx)
            continue;

        const int flatnum = pl->key.parts.flat;

        if (flatpixels[flatnum].flags & FLF_ROTATE)
        {
#ifdef FLATDRAW2X
            lpl.x = -(vd.viewy >> 1);
            lpl.y = -(vd.viewx >> 1);
#else
            lpl.x = -vd.viewy;
            lpl.y = -vd.viewx;
#endif
            lpl.angle = vd.viewangle + ANG90;
            lpl.basexscale = baseyscale;
            lpl.baseyscale = -basexscale;
            lpl.xoff = LOWER8(pl->key.parts.offs);
            lpl.yoff = UPPER8(pl->key.parts.offs);
        }
        else
        {
#ifdef FLATDRAW2X
            lpl.x = vd.viewx >> 1;
            lpl.y = -(vd.viewy >> 1);
#else
            lpl.x = vd.viewx;
            lpl.y = -vd.viewy;
#endif
            lpl.angle = vd.viewangle;
            lpl.basexscale = basexscale;
            lpl.baseyscale = baseyscale;
            lpl.xoff = UPPER8(pl->key.parts.offs);
            lpl.yoff = LOWER8(pl->key.parts.offs);
        }

        lpl.flags = flatpixels[flatnum].flags;
        lpl.sizeShift = flatpixels[flatnum].sizeShift;
        if (lpl.flags & FLF_SPIN)
        {
            angle_t spinangle = (angle_t)(leveltime << 26);
            angle = spinangle >> ANGLETOFINESHIFT;
            lpl.spinCos = finecosine(angle);
            lpl.spinSin = finesine(angle);
            lpl.spinAngle = spinangle;
            lpl.spinBaseX = lpl.x;
            lpl.spinBaseY = lpl.y;
            lpl.spinBaseXScale = lpl.basexscale;
            lpl.spinBaseYScale = lpl.baseyscale;

            if (spinangle)
            {
                fixed_t x = lpl.x;
                fixed_t y = lpl.y;

                lpl.x = FixedMul(x, lpl.spinCos) + FixedMul(y, lpl.spinSin);
                lpl.y = FixedMul(y, lpl.spinCos) - FixedMul(x, lpl.spinSin);
                lpl.angle += spinangle;
                angle = (lpl.angle - ANG90) >> ANGLETOFINESHIFT;
                lpl.basexscale = FixedDiv(finecosine(angle), centerXFrac);
                lpl.baseyscale = -FixedDiv(finesine(angle), centerXFrac);
            }
        }

#ifdef MARS
        lpl.baseyscale *= flatpixels[flatnum].height; // TODO: Is this correct?
#endif

        I_SetThreadLocalVar(DOOMTLS_COLORMAP, dc_colormaps);

        lpl.pl = pl;
        lpl.ds_source[0] = flatpixels[flatnum].data[0];

#if MIPLEVELS > 1 && FLATMIPS
        lpl.mipsize[0] = flatpixels[flatnum].size;
        lpl.maxmip = texmips ? MIPLEVELS-1 : 0;
        if (lpl.maxmip > 0)
        {
            int j;
            int mipsize = flatpixels[flatnum].size>>1;
            for (j = 1; j <= (int)lpl.maxmip; j++)
            {
                lpl.ds_source[j] = flatpixels[flatnum].data[j];
                lpl.mipsize[j] = mipsize;
                mipsize >>= 1;
            }
        }
#endif
#ifdef FLATDRAW2X
        lpl.height = (unsigned)D_abs(pl->height) >> 1;
#else
        lpl.height = (unsigned)D_abs(pl->height);
#endif

        if (vd.fixedcolormap)
        {
#ifndef SIMPLELIGHT
            lpl.lightcoef = 0;
            lpl.lightmin = 
#endif
            lpl.lightmax = vd.fixedcolormap;
        }
        else
        {
#ifdef SIMPLELIGHT
            light = pl->key.parts.light;
            lpl.lightmax = HWLIGHT(light);
#else
            light = pl->key.parts.light;
            lpl.lightmax = (light) & 0xff;

#ifdef MARS
            light = light - ((255 - light - light/2) * 2);
#else
            light = light - ((255 - light) * 2);
#endif
            if (light < MINLIGHT)
                light = MINLIGHT;
            if (light > lpl.lightmax)
                light = lpl.lightmax;
            lpl.lightmin = light;

            lpl.lightsub = 0;
            if (lpl.lightmax > lpl.lightmin)
            {
                unsigned temp;
                lpl.lightcoef = (lpl.lightmax - lpl.lightmin) << 8;
                temp = ((lpl.lightmax - lpl.lightmin) * 160) << FRACBITS;
                lpl.lightsub = temp / (800 - 160);
            }

            if (lpl.lightsub != 0)
            {
                lpl.lightmin <<= FRACBITS;
                lpl.lightmax <<= FRACBITS;
            }
            else
            {
                lpl.lightcoef = 0;
                lpl.lightmin = lpl.lightmax = HWLIGHT((unsigned)lpl.lightmax);
            }
#endif
        }

        R_PlaneLoop(&lpl);
    }
}

#ifdef MARS

static void Mars_R_SplitPlanes(void) ATTR_DATA_CACHE_ALIGN;
static void Mars_R_SortPlanes(void) ATTR_DATA_CACHE_ALIGN;

void Mars_Sec_R_DrawPlanes(int isFOF)
{
    R_DrawPlanes2(isFOF);
}

static void Mars_R_SplitPlanes(void)
{
    const int minlen = centerX;
    const int maxlen = centerX * 2;
    visplane_t *pl, *last = vd.lastvisplane;
    int numplanes;

    numplanes = vd.lastvisplane - vd.visplanes;
    if (numplanes >= MAXVISPLANES)
        return;

    for (pl = vd.visplanes + 1; pl < last; pl++)
    {
        int start, stop;
        visplane_t* newpl;
        int newstop;

        // see if there is any open space
        start = pl->minx, stop = pl->maxx;
        if (start > stop)
            continue; // nothing to map

        // split long visplane into two

        int span = stop - start + 1;
        if (span < maxlen)
            continue;

        pl->maxx = start;
        newstop = start + minlen;

        do {
            newstop = start + minlen;
            if (newstop > stop || numplanes == MAXVISPLANES - 1)
                newstop = stop;

            newpl = vd.lastvisplane++;
            newpl->open = pl->open;
            newpl->height = pl->height;
            newpl->key.compare = pl->key.compare;
            newpl->flags = pl->flags;
            newpl->minx = start + 1;
            newpl->maxx = newstop;

            numplanes++;
            if (numplanes >= MAXVISPLANES)
                return;

            start = newstop;
        } while (start < stop);
    }
}

// sort visplanes by flatnum so that texture data 
// has a better chance to stay in the CPU cache

static void Mars_R_SortPlanes(void)
{
    int i, numplanes;
    visplane_t* pl;
    __attribute__((aligned(16)))
    uint16_t *sortbuf = (uint16_t *)vd.gsortedvisplanes;

    i = 0;
    numplanes = 0;
    for (pl = vd.visplanes + 1; pl < vd.lastvisplane; pl++)
    {
        // composite sort key: 1b - sign bit, 1b - !isFOF, 6b - negated span length, 8b - flat
        unsigned key = (unsigned)(pl->maxx - pl->minx - 1) >> 5;
        if (key > 63) {
            key = 63;
        }
        // to minimize pipeline stalls, the larger planes must be drawn first, hence length negation
        key = (63 - key) << 8;
        key |= (pl->key.parts.flat);
        sortbuf[i + 0] = key;
        sortbuf[i + 1] = ++numplanes;
        i += 2;
    }

    D_isort(vd.gsortedvisplanes, numplanes);
}

static void R_PreDrawPlanes(void)
{
    int numplanes;

    Mars_ClearCacheLine(&vd.lastvisplane);
    Mars_ClearCacheLine(&vd.gsortedvisplanes);

    // check to see if we still need to fill the sorted planes list
    numplanes = vd.lastvisplane - vd.visplanes; // visplane 0 is a dummy plane
    if (numplanes > 1) 
    {
        Mars_ClearCacheLines(vd.visplanes, (numplanes * sizeof(visplane_t) + 31) / 16);

        if (vd.gsortedvisplanes == NULL)
        {
            vd.gsortedvisplanes = vd.viswallextras;

            Mars_R_SplitPlanes();

            Mars_R_SortPlanes();
        }
    }
}

void Mars_Sec_R_PreDrawPlanes(void)
{
    if (R_TryLockPln())
    {
        R_PreDrawPlanes();
        R_UnlockPln();
    }
}

#endif

//
// Render all visplanes
//
void R_DrawPlanes(void)
{
#ifdef MARS
    if (R_TryLockPln())
    {
        R_PreDrawPlanes();
        R_UnlockPln();
    }
    else
    {
        // the secondary CPU is already on it, take our hands off the bus
        Mars_R_SecWait();
    }

    Mars_R_BeginDrawPlanes();

    R_DrawPlanes2(0);

//    Mars_R_EndDrawPlanes();

    // Wait for secondary CPU here
    Mars_R_BeginDrawFOFPlanes();
    R_DrawPlanes2(1);
#else
    R_DrawPlanes2();
#endif
}

// EOF
