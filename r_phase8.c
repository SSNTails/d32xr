/*
  CALICO

  Renderer phase 8 - Sprites
*/

#include "r_local.h"
#ifdef MARS
#include "mars.h"
#endif

static boolean R_SegBehindPoint(viswall_t *viswall, int dx, int dy) ATTR_DATA_CACHE_ALIGN;
#ifdef FLOOR_OVER_FLOOR
void R_DrawBothMaskedSegRange(viswall_t *seg, int x, int stopx) ATTR_DATA_CACHE_ALIGN;
#endif
void R_DrawVisSprite(vissprite_t *vis, unsigned short *spropening, int sprscreenhalf) ATTR_DATA_CACHE_ALIGN;
static boolean R_ClipVisSprite(vissprite_t *vis, unsigned short *spropening, int sprscreenhalf, int16_t *walls) ATTR_DATA_CACHE_ALIGN;
static void R_DrawSortedSprites(int *sortedsprites, int sprscreenhalf) ATTR_DATA_CACHE_ALIGN;
void R_Sprites(void) ATTR_DATA_CACHE_ALIGN __attribute__((noinline));

// Seg with both AC_FOFSIDE and AC_MIDTEXTURE
void R_DrawBothMaskedSegRange(viswall_t *seg, int x, int stopx)
{
   if (x > stopx)
      return;

   const boolean hasFOF = (seg->actionbits & AC_FOFSIDE) && (seg->fof_texturenum != 0xff);
   const boolean hasMid = (seg->actionbits & AC_MIDTEXTURE);

   uint16_t *spropening = seg->clipbounds;
   uint16_t *maskedcol = seg->clipbounds + (seg->stop - seg->start + 1);

   const fixed_t fracstep = seg->scalestep;
   fixed_t scalefrac = seg->scalefrac + (x - seg->start) * fracstep;

   // FOF stuff
   const texture_t *fofTexture = &textures[seg->fof_texturenum];
   const int fofWidthMask = fofTexture->fullWidth - 1;
   const VINT fofThickness = seg->fof_sideThickness >> 1;
   inpixel_t *fofPatch = fofTexture->data[0];

   // Midtexture stuff
   const texture_t *midTexture = &textures[seg->m_texturenum];
   const patch_t *midPatch = W_POINTLUMPNUM(midTexture->lumpnum);
   const VINT midWidthMask = midTexture->fullWidth - 1;
   const boolean isSpriteLump = IsSpriteLump(midTexture->lumpnum);
   inpixel_t *midPixels = midTexture->data[0];

   I_SetThreadLocalVar(DOOMTLS_COLORMAP, dc_colormaps);

   do
   {
#ifdef WALLDRAW2X
      const fixed_t spryscale = scalefrac << 1;
#else
      const fixed_t spryscale = scalefrac;
#endif
      fixed_t scale = scalefrac;
      scalefrac += fracstep;

      int light = maskedcol[x];

      if (light == OPENMARK)
         continue;

      const uint16_t fofColnum = light & fofWidthMask;
      const uint16_t midColnum = light & midWidthMask;
#ifdef MARS
      int32_t t, divunit;
#endif
      light &= OPENMARK;
      maskedcol[x] = OPENMARK;

      int topclip     = (spropening[x] >> 8);
      int bottomclip  = (spropening[x] & 0xff) - 1;
      if (topclip > bottomclip)
         continue; // column is fully covered

#ifdef MARS
   __asm volatile (
         "mov #-128, %1\n\t"
         "add %1, %1 /* %1 is now 0xFFFFFF00 */ \n\t"
         "mov.l %2, @(0, %1) /* set 32-bit divisor */ \n\t"
         "mov #0, %0\n\t"
         "mov.l %0, @(16, %1) /* set high bits of the 64-bit dividend */ \n\t"
         "mov #-1, %0\n\t"
         "mov.l %0, @(20, %1) /* set low  bits of the 64-bit dividend, start divide */\n\t"
         : "=&r" (t), "=&r"(divunit) : "r" (scale));
#endif

      fixed_t iscale;

#ifdef MARS
#ifdef WALLDRAW2X
      __asm volatile (
         "mov #-128, %0\n\t"
         "add %0, %0 /* %0 is now 0xFFFFFF00 */ \n\t"
         "mov.l @(20, %0), %0 /* get 32-bit quotient */ \n\t"
         "shar %0\n\t"
         : "=&r" (iscale) : "r"(topclip), "r"(bottomclip));
#else
      __asm volatile (
         "mov #-128, %0\n\t"
         "add %0, %0 /* %0 is now 0xFFFFFF00 */ \n\t"
         "mov.l @(20, %0), %0 /* get 32-bit quotient */ \n\t"
         : "=&r" (iscale) : "r"(topclip), "r"(bottomclip));
#endif
#else
      iscale = 0xffffffffu / scale;
#endif

      // Draw the FOF side
      // column loop
      if (hasFOF)
      {
         fixed_t sprtop = centerYViewportFrac - FixedMul(seg->fof_texturemid, spryscale);

         int top = sprtop;
         int bottom = fofThickness * spryscale + top;
         int dataofs = fofColnum * fofTexture->fullHeight;
         fixed_t frac = 0;
         int temp = FRACUNIT - 1;

#ifdef MARS
         __asm volatile(
             "mov #-1, %0\n\t"
             "extu.w %0, %0\n\t"
             : "=&r"(temp));
#endif
         top += temp;
         top >>= FRACBITS;

         bottom -= 1;
         bottom >>= FRACBITS;

         // clip to bottom
         if (bottom > bottomclip)
            bottom = bottomclip;

         // clip to top
         if (topclip > top)
         {
            frac += (topclip - top) * iscale;
            top = topclip;
         }

         // calc count
         if (bottom >= top)
            drawcol(x, top, bottom, light, frac, iscale, fofPatch + dataofs, fofTexture->fullHeight);
      }

      if (hasMid)
      {
         fixed_t sprtop = centerYViewportFrac - FixedMul(seg->m_texturemid, spryscale);
         fixed_t fracbase = FixedMul(-sprtop, iscale);

         // Draw the midtexture
         if (isSpriteLump)
         {
            byte *columnptr = ((byte *)midPatch + BIGSHORT(midPatch->columnofs[midColnum]));

            // column loop
            // a post record has four bytes: topdelta length pixelofs*2
            for (; *columnptr != 0xff; columnptr += sizeof(column_t))
            {
               column_t *column = (column_t *)columnptr;
               int top = column->topdelta * spryscale + sprtop;
               int bottom = column->length * spryscale + top;
               byte *dataofsofs = columnptr + offsetof(column_t, dataofs);
               int dataofs = (dataofsofs[0] << 8) | dataofsofs[1];
               fixed_t frac = 0;
               int temp = FRACUNIT - 1;

   #ifdef MARS
               __asm volatile(
                  "mov #-1, %0\n\t"
                  "extu.w %0, %0\n\t"
                  : "=&r"(temp));
   #endif
               top += temp;
               top >>= FRACBITS;

               bottom -= 1;
               bottom >>= FRACBITS;

               // posts go from top to bottom: once a post starts below the
               // opening, so do all the posts that follow it
               if (top > bottomclip)
                  break;

               // clip to bottom
               if (bottom > bottomclip)
                  bottom = bottomclip;


               // clip to top
               if (topclip > top)
                  top = topclip;

               // nothing left of the post after clipping
               if (top <= bottom)
               {
                  // The texture position is measured from the top of the column, not
                  // from the post's first screen row, so that posts that touch are 
                  // drawn exactly like a single post
                  // fracbase + top * iscale is FixedMul((top << FRACBITS) - sprtop, iscale)
                  frac = fracbase + top * iscale - (column->topdelta << FRACBITS);
                  if (frac < 0)
                     frac = 0;

                  drawcol(x, top, bottom, light, frac, iscale, midPixels + BIGSHORT(dataofs), 128);
               }
            }
         }
         else
         {
            uint8_t *patch = midTexture->data[0];
            int top = sprtop;
            int bottom = midTexture->fullHeight * spryscale + top;
            int dataofs = midColnum * midTexture->fullHeight;
            fixed_t frac = 0;
            int temp = FRACUNIT - 1;

   #ifdef MARS
            __asm volatile(
               "mov #-1, %0\n\t"
               "extu.w %0, %0\n\t"
               : "=&r"(temp));
   #endif
            top += temp;
            top >>= FRACBITS;

            bottom -= 1;
            bottom >>= FRACBITS;

            // posts go from top to bottom: once a post starts below the
            // opening, so do all the posts that follow it
            if (top > bottomclip)
               break;

            // clip to bottom
            if (bottom > bottomclip)
               bottom = bottomclip;

            // clip to top
            if (topclip > top)
               top = topclip;

            // calc count
            // nothing left of the post after clipping
            if (top <= bottom)
            {
               // The texture position is measured from the top of the column, not
               // from the post's first screen row, so that posts that touch are 
               // drawn exactly like a single post
               // fracbase + top * iscale is FixedMul((top << FRACBITS) - sprtop, iscale)
               frac = fracbase + top * iscale;
               if (frac < 0)
                  frac = 0;

               drawcol(x, top, bottom, light, frac, iscale, patch + dataofs, midTexture->fullHeight);
            }
         }
      }
   } while (++x <= stopx);
}

void R_DrawVisSprite(vissprite_t *vis, unsigned short *spropening, int sprscreenhalf)
{
   patch_t *patch;
   fixed_t  iscale, xfrac, spryscale, sprtop, fracstep;
   int light, x, stopx;
   drawcol_t dcol;
#ifdef MARS
	inpixel_t 	*pixels;
#else
	pixel_t		*pixels;		/* data patch header references */
#endif
   const boolean verticalFlip = vis->patchnum & 16384;
   const boolean highres = vis->patchnum & 32768;

   patch     = W_POINTLUMPNUM(vis->patchnum & 0x1FFF);
#ifdef HIGH_DETAIL_SPRITES
   const int patchwidth = BIGSHORT(patch->width);
#endif
#ifdef MARS
   pixels    = W_POINTLUMPNUM((vis->patchnum & 0x1FFF)+1);
#else
   pixels    = vis->pixels;
#endif
   iscale    = FixedDiv(FRACUNIT, vis->yscale); // CALICO_FIXME: -1 in GAS... test w/o.
   xfrac     = vis->startfrac;
   spryscale = vis->yscale;

#ifdef HIGH_DETAIL_SPRITES
   if (verticalFlip) {
      dcol = drawcolflipped;
   }
   else if (lowResMode && highres) {
      dcol = drawspritecol;
   }
   else {
      dcol      = drawcol;
   }
#else
   dcol = verticalFlip ? drawcolflipped : drawcol;
#endif

   sprtop = FixedMul(vis->texturemid, spryscale);
   sprtop = centerYViewportFrac - sprtop;

   // blitter iinc
   light    = vis->colormap;
   x        = vis->x1;
   stopx    = vis->x2 + 1;
   fracstep = vis->xiscale;

   I_SetThreadLocalVar(DOOMTLS_COLORMAP, dc_colormaps);

#ifdef MARS
   if (sprscreenhalf > 0)
   {
      if (stopx > sprscreenhalf)
         stopx = sprscreenhalf;
   }
   else if (sprscreenhalf < 0)
   {
      sprscreenhalf =- sprscreenhalf;
      if (x < sprscreenhalf)
      {
         xfrac += (sprscreenhalf - x) * fracstep;
         x = sprscreenhalf;
      }
   }
#endif

#ifdef HIGH_DETAIL_SPRITES
   if (lowResMode && highres) {
      x <<= 1;
      stopx <<= 1;
      fracstep >>= 1;

      const fixed_t patchend = (fixed_t)patchwidth << FRACBITS;
      if (xfrac < 0 || xfrac >= patchend) {
         stopx = x;
      }
      else if (x < stopx) {
         long long lastfrac = (long long)xfrac
            + (long long)(stopx - x - 1) * fracstep;
         while (stopx > x && (lastfrac < 0 || lastfrac >= patchend)) {
            --stopx;
            lastfrac -= fracstep;
         }
      }
   }
#endif

   if (x >= stopx)
      return;

   if (verticalFlip)
   {
      do
      {
#ifdef HIGH_DETAIL_SPRITES
         int topclip;
         int bottomclip;

         if (lowResMode && highres) {
            topclip      = (spropening[x>>1] >> 8);
            bottomclip   = (spropening[x>>1] & 0xff) - 1;
         }
         else {
            topclip      = (spropening[x] >> 8);
            bottomclip   = (spropening[x] & 0xff) - 1;
         }
#else
         int topclip      = (spropening[x] >> 8);
         int bottomclip   = (spropening[x] & 0xff) - 1;
#endif

         // column is fully covered: don't touch the patch data at all
         if (topclip > bottomclip)
         {
            xfrac += fracstep;
            continue;
         }

         byte *columnptr  = ((byte *)patch + BIGSHORT(patch->columnofs[xfrac>>FRACBITS]));

         xfrac += fracstep;

         // column loop
         // a post record has four bytes: topdelta length pixelofs*2
         for(; *columnptr != 0xff; columnptr += sizeof(column_t))
         {
            column_t *column = (column_t *)columnptr;
            byte *dataofsofs = columnptr + offsetof(column_t, dataofs);
            int dataofs = (dataofsofs[0] << 8) | dataofsofs[1];
            const fixed_t postbottom =
               (vis->patchheight - column->topdelta) * spryscale + sprtop;
            const fixed_t postop = postbottom - column->length * spryscale;
            int drawtop = (postop + FRACUNIT - 1) >> FRACBITS;
            int drawbottom = (postbottom - 1) >> FRACBITS;
            fixed_t frac = 0;

            if (drawtop < topclip)
               drawtop = topclip;

            if (drawbottom > bottomclip) {
               frac = (drawbottom - bottomclip) * iscale;
               drawbottom = bottomclip;
            }

            if (drawtop > drawbottom)
               continue;

            const int drawlength = drawbottom - drawtop + 1;
            dcol(x, drawbottom, drawbottom + drawlength - 1, light, frac,
                 iscale, pixels + BIGSHORT(dataofs), 128);
         }
      } while (++x < stopx);
   }
   else
   {
      do
      {
#ifdef HIGH_DETAIL_SPRITES
         int topclip;
         int bottomclip;

         if (lowResMode && highres) {
            topclip      = (spropening[x>>1] >> 8);
            bottomclip   = (spropening[x>>1] & 0xff) - 1;
         }
         else {
            topclip      = (spropening[x] >> 8);
            bottomclip   = (spropening[x] & 0xff) - 1;
         }
#else
         int topclip      = (spropening[x] >> 8);
         int bottomclip   = (spropening[x] & 0xff) - 1;
#endif

         // column is fully covered: don't touch the patch data at all
         if (topclip > bottomclip)
         {
            xfrac += fracstep;
            continue;
         }

         byte *columnptr  = ((byte *)patch + BIGSHORT(patch->columnofs[xfrac>>FRACBITS]));

         xfrac += fracstep;

         // column loop
         // a post record has four bytes: topdelta length pixelofs*2
         for(; *columnptr != 0xff; columnptr += sizeof(column_t))
         {
            column_t *column = (column_t *)columnptr;
            int top    = column->topdelta * spryscale + sprtop;
            int bottom = column->length   * spryscale + top;
            byte *dataofsofs = columnptr + offsetof(column_t, dataofs);
            int dataofs = (dataofsofs[0] << 8) | dataofsofs[1];
            fixed_t frac;
            int temp = FRACUNIT-1;

#ifdef MARS
         __asm volatile (
                "mov #-1, %0\n\t"
                "extu.w %0, %0\n\t"
            : "=&r" (temp));
#endif
            top += temp;
            top >>= FRACBITS;

            bottom -= 1;
            bottom >>= FRACBITS;

            // clip to bottom
            if(bottom > bottomclip)
               bottom = bottomclip;

            frac = 0;

            // clip to top
            if(topclip > top)
            {
               frac += (topclip - top) * iscale;
               top = topclip;
            }

            // CALICO: invoke column drawer
            dcol(x, top, bottom, light, frac, iscale, pixels + BIGSHORT(dataofs), 128);
         }
      } while (++x < stopx);
   }
}

//
// Compare the vissprite to a viswall. Similar to R_PointOnSegSide, but less accurate.
//
static boolean R_SegBehindPoint(viswall_t *viswall, int dx, int dy)
{
   fixed_t x1, y1, sdx, sdy;
   mapvertex_t *v1 = &viswall->v1, *v2 = &viswall->v2;

   x1  = v1->x;
   y1  = v1->y;
   sdx = v2->x;
   sdy = v2->y;

   sdx -= x1;
   sdy -= y1;

   dx  -= x1;
   dy  -= y1;

   dx  *= sdy;
   sdx *=  dy;

   return (sdx < dx);
}

//
// Clip a sprite to the openings created by walls
//
static boolean R_ClipVisSprite(vissprite_t *vis, unsigned short *spropening, int sprscreenhalf, int16_t *walls)
{
   int     x;          // r15
   int     x1;         // FP+5
   int     x2;         // r22
   fixed_t scalefrac; // FP+3
   int     r1;         // FP+7
   int     r2;         // r18
   unsigned silhouette; // FP+4
   uint16_t *sil;     // FP+6
   uint16_t *opening;
   int top;        // r19
   int bottom;     // r20
   unsigned short openmark = OPENMARK;
   unsigned vph = (uint16_t)viewportHeight;
   viswall_t *ds;      // r17

   x1  = vis->x1;
   x2  = vis->x2;
   scalefrac = vis->yscale;

#ifdef MARS
   if (sprscreenhalf > 0)
   {
      if (x1 < 0)
         x1 = 0;
      if (x2 >= sprscreenhalf)
         x2 = sprscreenhalf - 1;
   }
   else if (sprscreenhalf < 0)
   {
      if (x1 < -sprscreenhalf)
         x1 = -sprscreenhalf;
      if (x2 >= viewportWidth)
         x2 = viewportWidth-1;
   }
#endif

   if (x1 > x2)
      return true;

   {
      unsigned short *p = spropening + x2 + 1;
      x = x2 - x1 + 1;
      do {
         *--p = vph;
      } while (--x);
   }

   do
   {
      fixed_t scale2;

      ds = vd.viswalls + *walls++;
      if(ds->start > x2 || ds->stop < x1)                          // does not intersect
         continue;

      r1 = ds->start < x1 ? x1 : ds->start;
      r2 = ds->stop  > x2 ? x2 : ds->stop;
      if (r1 > r2)
         continue;

      scale2 = ds->scalefrac + (ds->stop - ds->start) * ds->scalestep;

      if((ds->scalefrac < scalefrac && scale2 < scalefrac) ||
         ((ds->scalefrac <= scalefrac || scale2 <= scalefrac) && R_SegBehindPoint(ds, vis->gx, vis->gy))) {

         if (ds->actionbits & (AC_MIDTEXTURE | AC_FOFSIDE))
            R_DrawBothMaskedSegRange(ds, r1, r2);

         continue;
      }

      sil = ds->clipbounds + r1;
      opening = spropening + r1;
      x = r2 - r1 + 1;

      silhouette = (ds->actionbits & (AC_TOPSIL | AC_BOTTOMSIL | AC_SOLIDSIL));
      silhouette /= AC_TOPSIL;
      if(silhouette == 0)
         continue;

      if(silhouette < 3)
      {
         int8_t *popn = (int8_t *)opening;
         int8_t *psil = (int8_t *)sil;
         int mark = 0;

         if (silhouette == 2)
         {
            mark = (int8_t)vph;
            popn++, psil++;
         }

         do
         {
            if(*popn == mark)
               *popn = *psil;
            popn += 2, psil += 2;
         } while (--x);
      }
      else if (silhouette == 3)
      {
         int ivph = vph, omark = openmark;
         sil += x;
         opening += x;
         do
         {
            int clip = *--sil;
            top    = opening[-1];
            bottom = top & 0xff;
            top = top & omark;
            if(bottom == ivph)
               bottom = clip & 0xff;
            if(top == 0)
               top = clip & omark;
            *--opening = top | bottom;
         } while (--x);
      }
      else
      {
         if (r1 == x1 && r2 == x2)
            return false; // solid wall over the whole range: nothing of the sprite can show
         
         opening += x;
         do {
            --opening;
            *opening = openmark;
         } while (--x);
      }
   } while (*walls != -1);

   // killough 3/27/98:
   // Clip the sprite against deep water and/or fake ceilings.
   // killough 4/9/98: optimize by adding mh
   // killough 4/11/98: improve sprite clipping for underwater/fake ceilings

  if (vis->heightsec >= 0)  // only things in specially marked sectors
   {
      fixed_t h,mh;
      // Recalculate these lost values from phase3
      const fixed_t gzt = vis->texturemid + vd.viewz;
      const fixed_t gz = gzt - (vis->patchheight << FRACBITS);

      if ((mh = I_TO_SEC(vis->heightsec)->ceilingheight) > gz &&
          (h = centerYViewportFrac - FixedMul(mh-=vd.viewz, vis->yscale)) >= 0 &&
          (h >>= FRACBITS) < viewportHeight)
      {
         if (mh <= 0 || (vd.heightsec && !vd.underwater))
          {                          // clip bottom
            for (x=vis->x1 ; x<=vis->x2 ; x++)
            {
               const int bottomclip   = (spropening[x] & 0xff) - 1;
               if (bottomclip == viewportHeight || h < bottomclip)
                  spropening[x] = (spropening[x] & 0xff00) + h;
            }
         }
        else                        // clip top
          for (x=vis->x1 ; x<=vis->x2 ; x++)
            {
            const int topclip      = (spropening[x] >> 8);
               if (topclip == 0 || h > topclip)
                  spropening[x] = (spropening[x] & 0x00ff) + (h << 8);
            }
      }
   }
   // killough 3/27/98: end special clipping for deep water / fake ceilings

   return true;
}

static void R_DrawSortedSprites(int* sortedsprites, int sprscreenhalf)
{
   int i;
   int x1, x2;
   uint16_t spropening[SCREENWIDTH];
   int count = sortedsprites[0];
   int16_t walls[MAXWALLCMDS+1], *pwalls;
   viswall_t *ds;

#ifdef MARS
   if (sprscreenhalf > 0)
   {
      x1 = 0;
      x2 = sprscreenhalf - 1;
   } else
#else
   sprscreenhalf = 0;
#endif
   {
      x1 = -sprscreenhalf;
      x2 = viewportWidth - 1;
   }

   // compile the list of walls that clip sprites for this side part of the screen
   pwalls = walls;

   ds = vd.lastwallcmd;
   if (ds == vd.viswalls)
      return;
   do
   {
      --ds;

      if(ds->start > x2 || ds->stop < x1 ||                             // does not intersect
         !(ds->actionbits & (AC_TOPSIL | AC_BOTTOMSIL | AC_SOLIDSIL | AC_MIDTEXTURE | AC_FOFSIDE)))  // does not clip sprites
         continue;

      *pwalls++ = ds - vd.viswalls;
   } while (ds != vd.viswalls);

   if (pwalls == walls)
      return;
   *pwalls = -1;

   sortedsprites++;
   for (i = 0; i < count; i++)
   {
      vissprite_t* ds;

      ds = (vissprite_t *)(vd.vissprites + (sortedsprites[i] & 0x7f));

#ifdef HIGH_DETAIL_SPRITES
      if (ds->patchnum & 32878)
      {
         if (lowResMode && sprscreenhalf > 0) {
            sprscreenhalf += 1;

            if (R_ClipVisSprite(ds, spropening, sprscreenhalf, walls))
               R_DrawVisSprite(ds, spropening, sprscreenhalf);

            sprscreenhalf -= 1;
         }
         else
         {
            if (R_ClipVisSprite(ds, spropening, sprscreenhalf, walls))
               R_DrawVisSprite(ds, spropening, sprscreenhalf);
         }
      }
      else
#endif
      {
         if (R_ClipVisSprite(ds, spropening, sprscreenhalf, walls))
            R_DrawVisSprite(ds, spropening, sprscreenhalf);
      }
   }

   // draw masked segments
   pwalls = walls;
   do
   {
      int r1, r2;

      ds = vd.viswalls + *pwalls++;
      r1 = ds->start < x1 ? x1 : ds->start;
      r2 = ds->stop  > x2 ? x2 : ds->stop;

      if (ds->actionbits & (AC_MIDTEXTURE | AC_FOFSIDE))
         R_DrawBothMaskedSegRange(ds, r1, r2);

   } while (*pwalls != -1);
}

#ifdef MARS
void Mars_Sec_R_DrawSprites(int sprscreenhalf)
{
   Mars_ClearCacheLine(&vd.vissprites);
   Mars_ClearCacheLine(&vd.lastsprite_p);
   Mars_ClearCacheLine(&vd.vissprite_p);
   Mars_ClearCacheLine(&vd.gsortedsprites);

   // mobj sprites
    //Mars_ClearCacheLines(vd.gsortedsprites, ((lastsprite_p - vissprites + 1) * sizeof(*vd.gsortedsprites) + 31) / 16);

   R_DrawSortedSprites(vd.gsortedsprites, -sprscreenhalf);
}

#endif

//
// Render all sprites
//
void R_Sprites(void)
{
   int i = 0, count, sortedcount;
   unsigned half;
   unsigned midcount;
   int *sortedsprites = (void *)vd.vissectors;
   viswall_t *wc;

   Mars_ClearCacheLine(&vd.lastsprite_p);
   Mars_ClearCacheLine(&vd.vissprite_p);

   sortedcount = 0;
   count = vd.lastsprite_p - vd.vissprites;
   if (count > MAXVISSPRITES)
      count = MAXVISSPRITES;

   // sort mobj sprites by distance (back to front)
   // find approximate average middle point for all
   // sprites - this will be used to split the draw
   // load between the two CPUs on the 32X
   half = 0;
   midcount = 0;
   for (i = 0; i < count; i++)
   {
       vissprite_t* ds = (vissprite_t *)(vd.vissprites + i);
      if ((ds->patchnum & 0x3FFF) < 0)
         continue;
      if (ds->x1 > ds->x2)
         continue;

      // average mid point
      unsigned xscale = ds->xscale;
      unsigned pixcount = ds->x2 + 1 - ds->x1;

      midcount += pixcount;
      half += (ds->x1 + (pixcount >> 1)) * pixcount;

      // composite sort key: distance + id
       sortedsprites[1+sortedcount++] = (xscale << 7) + i;
   }

   // add masked segs
   for (wc = vd.viswalls; wc < vd.lastwallcmd; wc++)
   {
      unsigned pixcount = wc->stop - wc->start + 1;
      if (wc->start > wc->stop)
         continue;
      if (!((wc->actionbits & AC_MIDTEXTURE) || (wc->actionbits & AC_FOFSIDE)))
         continue;
      midcount += pixcount;
      half += (wc->start + (pixcount >> 1)) * pixcount;
   }

   // average the mid point
   if (midcount > 0)
   {
      half /= midcount;
      if (!half || half > (unsigned)viewportWidth)
         half = viewportWidth / 2;
   }

   // draw mobj sprites
   sortedsprites[0] = sortedcount;
   D_isort(sortedsprites+1, sortedcount);

#ifdef MARS
   Mars_R_SecWait();
   for (i = 0; i < sortedcount+1; i++)
      vd.gsortedsprites[i] = sortedsprites[i];
#endif

#ifdef MARS
   Mars_R_BeginDrawSprites(half);
#endif

   R_DrawSortedSprites(sortedsprites, half);

#ifdef MARS
   Mars_R_EndDrawSprites();
#endif
}

// EOF

