/*
  CALICO

  Renderer phase 2 - Wall prep
*/

#include "doomdef.h"
#include "r_local.h"
#include "mars.h"

// consecutive viswalls are often fragments of the same seg (long segs
// split in R_StoreWallRange, or segs cut into pieces by the solid seg
// clipper); everything that doesn't depend on the column range is then
// taken from the previous viswall. wc->seg doesn't survive R_WallLatePrep
// (it's unioned with v1i), so the caller keeps the last seg, with its
// distance and angle, which aren't stored in the viswall, in *prev
typedef struct
{
    seg_t       *seg;
    fixed_t      vsin, vcos;    // sin(c), cos(c), c = viewangle - wall angle
    fixed_t      distance;
} wallprev_t;


static void R_WallDirection(int ex, int ey, fixed_t *pcos, fixed_t *psin);
static void R_WallLatePrep(viswall_t* wc, wallprev_t *prev) ATTR_DATA_CACHE_ALIGN;
static void R_SegLoop(viswall_t* segl, unsigned short* clipbounds) ATTR_DATA_CACHE_ALIGN __attribute__((noinline));
void R_WallPrep(void) ATTR_DATA_CACHE_ALIGN __attribute__((noinline));

//
// Gets accurate distance of dx, dy
// Use P_AproxDistance whenever possible.
//
fixed_t R_PointToDist2(fixed_t dx, fixed_t dy)
{
    angle_t angle;
    fixed_t temp;

    dx = D_abs(dx);
	dy = D_abs(dy);

    if (dy > dx)
    {
        temp = dx;
        dx = dy;
        dy = temp;
    }

    angle = (tantoangle[(unsigned)FixedDiv(dy, dx) >> DBITS] + ANG90) >> ANGLETOFINESHIFT;

    // use as cosine
    return FixedDiv(dx, finesine(angle));
}

//
// The unit vector (cos(w), sin(w)) of the direction (ex, ey), in map units.
//
static void R_WallDirection(int ex, int ey, fixed_t *pcos, fixed_t *psin)
{
    // axis-aligned walls are exact
    if (ey == 0)
    {
        *pcos = ex > 0 ? FRACUNIT : -FRACUNIT;
        *psin = 0;
        return;
    }
    if (ex == 0)
    {
        *pcos = 0;
        *psin = ey > 0 ? FRACUNIT : -FRACUNIT;
        return;
    }

    angle_t w = R_PointToAngle2(0, 0, ex << FRACBITS, ey << FRACBITS) >> ANGLETOFINESHIFT;
    *pcos = finecosine(w);
    *psin = finesine(w);
}

static void R_WallLatePrep(viswall_t* wc, wallprev_t *prev)
{
    seg_t       *seg = wc->seg;
    fixed_t      scalefrac, scale2;
    fixed_t      invdist;
    fixed_t      vsin, vcos;
    fixed_t      scalestep;
    fixed_t      rw_distance, offset;
    fixed_t      cosw = 0, sinw = 0;
    const mapvertex_t *sv = NULL;
    const mapvertex_t *verts = vertexes;
    const boolean newseg = seg != prev->seg;

    // this is essentially R_StoreWallRange
    if (newseg)
    {
        fixed_t      rw_offset, dx, dy;
        int          nv1 = seg->v1;
        int          nv2 = seg->v2;
        const line_t *ldef = &lines[seg->linedef];
        const mapvertex_t *lv1 = &verts[ldef->v1], *lv2 = &verts[ldef->v2];

        R_WallDirection(lv2->x - lv1->x, lv2->y - lv1->y, &cosw, &sinw);
        sv = lv1;

        if (seg->sideoffset & 1)
        {
            // the back side's segs run the other way, from the linedef's v2
            cosw = -cosw, sinw = -sinw;
            sv = lv2;
        }

        // project the view->v1 vector onto the wall normal (distance) and
        // the wall direction (texture offset); axis-aligned walls are exact
        dx = (verts[nv1].x << FRACBITS) - vd.viewx;
        dy = (verts[nv1].y << FRACBITS) - vd.viewy;
        if (cosw == 0)
        {
            rw_distance = D_abs(dx);
            rw_offset = sinw > 0 ? -dy : dy;
        }
        else if (sinw == 0)
        {
            rw_distance = D_abs(dy);
            rw_offset = cosw > 0 ? -dx : dx;
        }
        else
        {
            fixed_t sinn = cosw;    // sin(w + 90)
            fixed_t cosn = -sinw;   // cos(w + 90)
            rw_distance = FixedMul(dx, cosn) + FixedMul(dy, sinn);
            if (rw_distance < 0)
                rw_distance = 0;
            rw_offset = FixedMul(dy, cosn) - FixedMul(dx, sinn);
        }

        // c = viewangle - w (was viewangle + 90 - normalangle)
        vsin = FixedMul(vd.viewsin, cosw) - FixedMul(vd.viewcos, sinw);
        vcos = FixedMul(vd.viewcos, cosw) + FixedMul(vd.viewsin, sinw);

        prev->seg = seg;
        prev->vsin = vsin;
        prev->vcos = vcos;
        prev->distance = rw_distance;
        offset = ((fixed_t)wc->uoffset << FRACBITS) + rw_offset;
        // this overwrites wc->seg (union with v1i), which isn't needed past here
        wc->v2 = verts[nv2];
        wc->v1 = verts[nv1];
    }
    else
    {
        // same seg as the previous viswall
        const viswall_t *prevwc = wc - 1;
        rw_distance = prev->distance;
        vsin = prev->vsin;
        vcos = prev->vcos;
        offset = prevwc->uoffset;
        // this overwrites wc->seg (union with v1i), which isn't needed past here
        wc->v2 = prevwc->v2;
        wc->v1 = prevwc->v1;
    }

#ifdef MARS_DONTUSE
    // invdist = FixedDiv(stretchX, rw_distance), started on the divider here
    // and collected after the sine lookups, which don't depend on it and
    // hide most of its 39-cycle latency. Nothing in between may use the divider.
    SH2_DIVU_DVSR = rw_distance;           // set 32-bit divisor
    SH2_DIVU_DVDNTH = stretchX >> FRACBITS;      // high long of 64-bit dividend
    SH2_DIVU_DVDNTL = stretchX << FRACBITS;      // low long, starts the divide
#else
    invdist = FixedDiv(stretchX, rw_distance);
#endif

    // Texture column = uoffset + u(x) * iscale(x), iscale(x) = 1 / scale(x)
    // On a flat wall, texture column / z is linear in screen x, like 1/z,
    // so u(x) = (column - uoffset) * scale(x) is linear too

    // With c = viewangle - wall angle (sin(c), cos(c) = vsin, vcos) and 
    //   a(x) = the angle of column x from the view direction, the old texture 
    // column was uoffset + rw_distance * cot(c + a) and
    //   scale(x) = invdist * sin(c + a) / cos(a). Dividing one by the other,
    // rw_distance cancels and
    //   u(x) = stretchX * cos(c + a) / cos(a) = stretchX * (cos(c) - sin(c) * tan(a))
    // With tan(a(x)) = (centerX - x) / centerX and stretchX = stretch * centerX:
    //   u(x) = stretchX * cos(c) + (x - centerX) * stretch * sin(c)

    // uzstep is the per-column step, uzstart is u at x = start
    wc->uzstep = FixedMul(stretch, vsin);
    wc->uzstart = (wc->start - centerX) * wc->uzstep + FixedMul(stretchX, vcos);

    if (newseg)
    {
        const mapvertex_t *v1 = &verts[seg->v1];
        // the dot product with the line's direction, which is normalized, gives 
        // the length of the segment:
        // dot(seg,dir) = length(seg) * length(dir) * cos(0) = length(seg)
        offset += (unsigned)(v1->x - sv->x) * (unsigned)cosw + (unsigned)(v1->y - sv->y) * (unsigned)sinw;
        offset += (fixed_t)(seg->sideoffset >> 1) << FRACBITS;
    }
    wc->uoffset = offset;

    wc->clipbounds = NULL;

    const int start = wc->start;
    const int stop = wc->stop;
    const int width = stop - start + 1;
    if (wc->actionbits & (AC_NEWFLOOR | AC_NEWCEILING | AC_TOPSIL | AC_BOTTOMSIL | AC_MIDTEXTURE | AC_FOFSIDE))
    {
        wc->clipbounds = vd.lastsegclip - start;
        vd.lastsegclip += width;
    }
    if ((wc->actionbits & AC_MIDTEXTURE) || (wc->actionbits & AC_FOFSIDE))
    {
        // lighting + column
        //D_memset(vd->lastsegclip, 255, sizeof(*vd->lastsegclip)*width);
        vd.lastsegclip += width;
    }

#ifdef MARS_DONTUSE
    invdist = SH2_DIVU_DVDNTL;             // get 32-bit quotient (stalls if not done)
#endif
    // the divide saturates when rw_distance is ~0 (standing on the line);
    // clamp so the scale (up to ~1.42 * invdist) can't overflow
    if ((unsigned)invdist > 0x50000000)
        invdist = 0x50000000;

    // scale(x) = stretchX * sin(c + a(x)) / (rw_distance * cos(a(x)))
    //          = invdist * (sin(c) + cos(c) * tan(a(x))),
    // with tan(a(x)) = (centerX - x) / centerX, which is linear in x:
    //   scalestep = -invdist * cos(c) / centerX
    //   scale(x) = invdist * sin(c) + (x - centerX) * scalestep
    // |tan(a(x))| <= 1, so (x - centerX) * scalestep can't overflow
#ifdef MARS_DONTUSE
        scalestep = -(int32_t)(((int64_t)FixedMul(invdist, vcos) * vd.rcpcenterx) >> 32);
#else
        scalestep = -IDiv(FixedMul(invdist, vcos), centerX);
#endif
    scalefrac = FixedMul(invdist, vsin) + (wc->start - centerX) * scalestep;
    scale2 = scalefrac + (wc->stop - wc->start) * scalestep;

    wc->scalefrac = scalefrac;
    wc->scalestep = scalestep;
    wc->scale2 = scale2;
}

//
// Main seg clipping loop
//
static void R_SegLoop(viswall_t* segl, unsigned short* clipbounds)
{
    const volatile int actionbits = segl->actionbits;

    fixed_t scalefrac = segl->scalefrac;
    volatile const fixed_t scalestep = segl->scalestep;

    int x, start = segl->start;
    const int stop = segl->stop;

//    const fixed_t ceilingheight = segl->ceilingheight;

    visplane_key_t floorKey = { .parts.flat = segl->floorpicnum & 0xff, .parts.light = segl->seglightlevel & 0xff, .parts.offs = segl->floor_offs };
    visplane_key_t ceilingKey = { .parts.flat = segl->ceilpicnum & 0xff, .parts.light = segl->seglightlevel & 0xff, .parts.offs = 0 };

    unsigned short *flooropen = (actionbits & AC_ADDFLOOR) ? vd.visplanes[0].open : NULL;
    unsigned short *ceilopen = (actionbits & AC_ADDCEILING) ? vd.visplanes[0].open : NULL;

    fixed_t floorheight = segl->floorheight;
    fixed_t ceilingheight = segl->ceilingheight;
    fixed_t floornewheight = segl->floornewheight;
    fixed_t ceilingnewheight = segl->ceilingnewheight;

    unsigned short *newclipbounds = segl->clipbounds;

    const int cyvh = (centerY << 16) | viewportHeight;

    for (x = start; x <= stop; x++)
    {
        int floorclipx, ceilingclipx;
        int low, high, top, bottom;
        int cy, vh;
        fixed_t scale2;

        scale2 = scalefrac;
        scalefrac += scalestep;
#ifdef MARS
        // keep GCC from turning the FixedMul()s below into 64-bit running sums
        // (strength reduction), which the SH-2 has to keep on the stack
        __asm volatile ("" : "+r" (scale2));
#endif

        //
        // get ceilingclipx and floorclipx from clipbounds
        //
        ceilingclipx = clipbounds[x];
        floorclipx = ceilingclipx & 0x00ff;
        ceilingclipx = ((unsigned)ceilingclipx & 0xff00) >> 8;

        cy = cyvh >> 16;
        vh = cyvh & 0xffff;

        if (newclipbounds)
        {
            const int newclip = actionbits & (AC_NEWFLOOR|AC_NEWCEILING);

            //
            // calc high and low
            //
            low = FixedMul(scale2, floornewheight)>>FRACBITS;
            low = cy - low;
            if (low < 0)
                low = 0;
            else if (low > floorclipx)
                low = floorclipx;

            high = FixedMul(scale2, ceilingnewheight)>>FRACBITS;
            high = cy - high;
            if (high > vh)
                high = vh;
            else if (high < ceilingclipx)
                high = ceilingclipx;

            newclipbounds[x] = (high << 8) | low;

            if (!(newclip & AC_NEWFLOOR))
                low = floorclipx;
            if (!(newclip & AC_NEWCEILING))
                high = ceilingclipx;
            // rewrite clipbounds
            clipbounds[x] = (high << 8) | low;
        }

        int newclip = actionbits & (AC_NEWFLOOR|AC_NEWCEILING);
        if (newclip)
        {
            if (!(newclip & AC_NEWFLOOR))
                low = floorclipx;
            if (!(newclip & AC_NEWCEILING))
                high = ceilingclipx;
            // rewrite clipbounds
            clipbounds[x] = (high << 8) | low;
        }

        //
        // floor
        //
        if (flooropen)
        {
            top = FixedMul(scale2, floorheight)>>FRACBITS;
            top = cy - top;
            if (top < ceilingclipx)
                top = ceilingclipx;
            bottom = floorclipx;

            if (top < bottom)
            {
                if (!MARKEDOPEN(flooropen[x]))
                {
                    visplane_t *floor = R_FindPlane(floorheight, floorKey.compare, x, stop);
                    flooropen = floor->open;
                }
                flooropen[x] = (top << 8) + (bottom-1);
            }
        }

        //
        // ceiling
        //
        if (ceilopen)
        {
            top = ceilingclipx;
            bottom = FixedMul(scale2, ceilingheight)>>FRACBITS;
            bottom = cy - bottom;
            if (bottom > floorclipx)
                bottom = floorclipx;

            if (top < bottom)
            {
                if (!MARKEDOPEN(ceilopen[x]))
                {
                    visplane_t *ceiling = R_FindPlane(ceilingheight, ceilingKey.compare, x, stop);
                    ceilopen = ceiling->open;
                }
                ceilopen[x] = (top << 8) + (bottom-1);
            }
        }

#ifdef FLOOR_OVER_FLOOR
//        if (actionbits & (AC_FOFBOTTOM|AC_FOFTOP|AC_FOFSIDE))
        {
            if (actionbits & AC_FOFSIDE)
            {
                boolean hasFrontFOF = (segl->actionbits & AC_FOFTOP) || (segl->actionbits & AC_FOFBOTTOM);
                const fixed_t fofplaneHeight = segl->backfofHeight;
                if (segl->backfofHeight > 0) // Bottom of FOF is visible
                {
                    // "ceilopen"
                    if (!hasFrontFOF && ceilingheight < fofplaneHeight)
                        top = FixedMul(scale2, ceilingheight)>>FRACBITS;
                    else if (hasFrontFOF && segl->frontfofHeight != fofplaneHeight)
                        top = FixedMul(scale2, segl->frontfofHeight)>>FRACBITS;
                    else
                        top = FixedMul(scale2, fofplaneHeight)>>FRACBITS;

                    top = cy - top;
                    if (top < ceilingclipx)
                        top = ceilingclipx;
                    bottom = floorclipx;

//                    if (top < bottom)
                    {
                        visplane_t *fofplane = R_FindPlaneFOF(fofplaneHeight, segl->backfofInfo.compare, x, stop);
                        unsigned short *fof_bottomopen = fofplane->open;

                        SETUPPER8(fof_bottomopen[x], top);
                    }
                }
                else if (segl->backfofHeight < 0) // Top of FOF is visible
                {
                    top = ceilingclipx;
                    
                    if (!hasFrontFOF && floorheight > fofplaneHeight)
                        bottom = FixedMul(scale2, floorheight)>>FRACBITS;
                    else if (hasFrontFOF && segl->frontfofHeight != fofplaneHeight)
                        bottom = FixedMul(scale2, segl->frontfofHeight)>>FRACBITS;
                    else
                        bottom = FixedMul(scale2, fofplaneHeight)>>FRACBITS;

                    bottom = cy - bottom;
                    if (bottom > floorclipx)
                        bottom = floorclipx;

                    if (top < bottom)
                    {
                        visplane_t *fofplane = R_FindPlaneFOF(fofplaneHeight, segl->backfofInfo.compare, x, stop);
                        unsigned short *fof_topopen = fofplane->open;

//                        SETUPPER8(fof_topopen[x], 0xff);

                        if (LOWER8(fof_topopen[x]) == 0)
                            SETLOWER8(fof_topopen[x], bottom-1);
                    }
                }
            }
            if (actionbits & AC_FOFBOTTOM) // Bottom of FOF is visible
            {
                const fixed_t fofplaneHeight = segl->frontfofHeight;

                // "ceilopen"
                top = ceilingclipx;
                bottom = FixedMul(scale2, fofplaneHeight)>>FRACBITS;
                bottom = cy - bottom;
                if (bottom > floorclipx)
                    bottom = floorclipx;

                if (top < bottom)
                {
                    visplane_t *fofplane = R_FindPlaneFOF(fofplaneHeight, segl->frontfofInfo.compare, x, stop);
                    unsigned short *fof_bottomopen = fofplane->open;

                    if (fof_bottomopen[x] == 0xff00)
                    {
                        SETUPPER8(fof_bottomopen[x], 0);
                        SETLOWER8(fof_bottomopen[x], bottom-1);
                    }
                    else if (UPPER8(fof_bottomopen[x]) == 0)
                        fof_bottomopen[x] = 0xff00;
                    
                    SETLOWER8(fof_bottomopen[x], bottom-1);

                    if (UPPER8(fof_bottomopen[x]) == 0xff)
                        SETUPPER8(fof_bottomopen[x], top);
                }
            }
            else if (actionbits & AC_FOFTOP) // Top of FOF is visible
            {
                const fixed_t fofplaneHeight = segl->frontfofHeight;

                // "flooropen"
                top = FixedMul(scale2, fofplaneHeight)>>FRACBITS;
                top = cy - top;
                if (top < ceilingclipx)
                    top = ceilingclipx;
                bottom = floorclipx;

                if (top < bottom)
                {
                    visplane_t *fofplane = R_FindPlaneFOF(fofplaneHeight, segl->frontfofInfo.compare, x, stop);
                    unsigned short *fof_topopen = fofplane->open;

                    SETUPPER8(fof_topopen[x], top);

                    if (LOWER8(fof_topopen[x]) == 0)
                        SETLOWER8(fof_topopen[x], bottom-1);
                }
            }
        }
#endif
    }
}

#ifdef MARS

void Mars_Sec_R_WallPrep(void)
{
    viswall_t *segl;
    viswall_t *first, *last, *verylast;
    uint32_t clipbounds_[SCREENWIDTH/2+1];
    uint16_t *clipbounds = (uint16_t *)clipbounds_;
    wallprev_t prev = { NULL, 0, 0 };
    volatile uint8_t *addedsegs = (volatile uint8_t *)&MARS_SYS_COMM6;
    volatile uint8_t *readysegs = addedsegs + 1;

    R_InitClipBounds(clipbounds_);

    first = last = vd.viswalls;
    verylast = NULL;

    for (segl = first; segl != verylast; )
    {
        int8_t nextsegs = *addedsegs;

        // check if master CPU finished exec'ing R_BSP()
        if (nextsegs == -2)
        {
            Mars_ClearCacheLine(&vd.lastwallcmd);
            verylast = vd.lastwallcmd;
            last = verylast;
        }
        else
        {
            last = first + (uint8_t)nextsegs;
        }

        for (; segl < last; segl++)
        {
//#ifdef MARS
//            Mars_ClearCacheLine(vd.viswallextras);
//#endif
            R_WallLatePrep(segl, &prev);

            R_SegLoop(segl, clipbounds);

            *readysegs = *readysegs + 1;
        }

        SH2_Delay64();
    }
}

#else

void R_WallPrep(void)
{
    viswall_t* segl;
    unsigned clipbounds_[SCREENWIDTH/2+1];
    unsigned short *clipbounds = (unsigned short *)clipbounds_;
    wallprev_t prev = { NULL, 0, 0 };

    R_InitClipBounds(clipbounds_);
    prevseg = NULL;

    for (segl = vd.viswalls; segl != vd.lastwallcmd; segl++)
    {
        fixed_t floornewheight = 0, ceilingnewheight = 0;

        R_WallLatePrep(segl, &prev);

        R_SegLoop(segl, clipbounds, floornewheight, ceilingnewheight);
    }
}

#endif

// EOF

