/*
  CALICO

  Renderer phase 3 - Sprite prep
*/

#include "doomdef.h"
#include "p_local.h"
#include "mars.h"

static atomic_flag spr_lock = ATOMIC_FLAG_INIT;

static void R_PrepMobj(mobj_t* thing) ATTR_DATA_CACHE_ALIGN;
static void R_PrepRing(ringmobj_t* thing, VINT isector, const int scenery) ATTR_DATA_CACHE_ALIGN;
void R_SpritePrep(void) ATTR_DATA_CACHE_ALIGN __attribute__((noinline));
static void R_SortSprites(void) ATTR_DATA_CACHE_ALIGN __attribute__((noinline));

#define R_LockSpr() do { while (atomic_flag_test_and_set(&spr_lock)); } while(0)
#define R_UnlockSpr() do { atomic_flag_clear(&spr_lock); } while(0)

//
// Project vissprite for potentially visible actor
//
static void R_PrepMobj(mobj_t *thing)
{
   fixed_t tr_x, tr_y;
   fixed_t tx, tz, x1, x2;
   fixed_t xscale;
   spritedef_t   *sprdef;
   spriteframe_t *sprframe;
   angle_t      ang;
   patch_t      *patch;
   vissprite_t  *vis;
   VINT          lump;
   VINT        flip;
   const VINT doubleWide = (thing->flags2 & MF2_NARROWGFX) ? 2 : 1; // Sprites have half the horizontal resolution (like scenery)
   const sector_t *sec = SS_SECTOR(thing->isubsector);

   // Quick way to remove some draw-through
   if (thing->isubsector == vd.viewisubsector && sec->fofsec >= 0)
   {
      const sector_t *fofsec = I_TO_SEC(sec->fofsec);

      if ((vd.viewz > fofsec->floorheight && thing->z < fofsec->floorheight)
         || (vd.viewz < fofsec->ceilingheight && thing->z >= fofsec->ceilingheight))
         return;
   }

   // transform origin relative to viewpoint
   tr_x = thing->x - vd.viewx;
   tr_y = thing->y - vd.viewy;

   tz = FixedMul(tr_x, vd.viewcos) + FixedMul(tr_y, vd.viewsin);

   // thing is behind view plane?
   if(tz < MINZ || tz > 2048*FRACUNIT) // Cull draw distance
      return;

   tx = -(FixedMul(tr_y, vd.viewcos) - FixedMul(tr_x, vd.viewsin));

   // too far off the side?
   if(tx > (tz << 2) || tx < -(tz<<2))
      return;

   sprdef = &sprites[states[thing->state].sprite];

   const uint16_t frame = states[thing->state].frame;

   // check frame for validity
//   if ((frame & FF_FRAMEMASK) >= sprdef->numframes)
//       return;

   sprframe = &spriteframes[sprdef->firstframe + (frame & FF_FRAMEMASK)];

   lump = sprframe->lump;
   if (lump == -1)
      return;
   
   if(!(lump & SL_SINGLESIDED))
   {
      VINT *sprlump = &spritelumps[sprframe->lump];

      // select proper rotation depending on player's view point
      ang  = R_PointToAngle2(vd.viewx, vd.viewy, thing->x, thing->y);
      lump = sprlump[(ang - thing->angle + (unsigned int)(ANG45 / 2)*9) >> 29];
   }
   // else // sprite has a single view for all rotations

   flip = (frame & FF_FLIPPED) ? -1 : 1;
   if (lump & SL_FLIPPED)
      flip = -1;

   lump &= SL_LUMPMASK;

   if (lump >= numlumps)
   {
#ifndef SHOW_DISCLAIMER
      // Carmack had a frame validity check in here, so it must be important.
      CONS_Printf("R_PrepMobj: %d, %d, %d, %d\n %d, %d, %d, %d\n%d", thing->type, thing->state, lump, flip,
         sprframe->lump, frame, thing->angle, ang,
         sprdef->firstframe);
#endif

      return;
   }

   if (thing->flags2 & MF2_FORWARDOFFSET)
      tz -= 1024; // Make sure this sprite is drawn on top of sprites with the same distance to the camera

   patch = W_POINTLUMPNUM(lump);
   xscale = FixedDiv(PROJECTION, tz);

   // calculate edges of the shape
   const fixed_t offset = (BIGSHORT(patch->leftoffset)*doubleWide) << FRACBITS;
   if (flip < 0)
      tx -= ((BIGSHORT(patch->width)*doubleWide) << FRACBITS) - offset;
   else
      tx -= offset;

   x1 = (centerXViewportFrac + FixedMul(tx, xscale)) >> FRACBITS;

   // off the right side?
   if (x1 > viewportWidth)
       return;

   tx += (fixed_t)((BIGSHORT(patch->width)*doubleWide) << FRACBITS);

   x2 = ((centerXViewportFrac + FixedMul(tx, xscale)) >> FRACBITS) - 1;

   // off the left side
   if (x2 < 0)
       return;

   // killough 4/9/98: clip things which are out of view due to height
//   tz = FixedMul(gzt, xscale);
//   if (tz > centerYFrac)
//       return;

//   tz = FixedMul(texmid, xscale);
//   if (tz < viewportHeight - centerYFrac)
//       return;

   // killough 3/27/98: exclude things totally separated
   // from the viewer, by either water or fake ceilings
   // killough 4/11/98: improve sprite clipping for underwater/fake ceilings
   const VINT heightsec = sec->heightsec;
   if (heightsec >= 0 && vd.heightsec)   // only clip things which are in special sectors
   {
      const fixed_t localgzt = thing->z + ((fixed_t)BIGSHORT(patch->topoffset) << FRACBITS);
      const fixed_t thingHeight = I_TO_SEC(heightsec)->ceilingheight;

      if ((vd.underwater) != (localgzt < thingHeight))
         return;
   }

   R_LockSpr();
   Mars_ClearCacheLine(&vd.vissprite_p);
   vis = (vissprite_t *)vd.vissprite_p;

   // get a new vissprite
   if(vd.vissprite_p >= vd.vispsprites)
   {
      R_UnlockSpr();
      return; // too many visible sprites already, leave room for psprites
   }
   vd.vissprite_p++;
   R_UnlockSpr();

   const fixed_t texmid = (thing->z - vd.viewz) + ((fixed_t)BIGSHORT(patch->topoffset) << FRACBITS);

   vis->patchnum = lump;
#ifndef MARS
   vis->pixels   = R_CheckPixels(lump + 1);
#endif
   vis->x1       = x1 < 0 ? 0 : x1;
   vis->x2       = x2 >= viewportWidth ? viewportWidth - 1 : x2;
   vis->gx       = thing->x >> FRACBITS;
   vis->gy       = thing->y >> FRACBITS;
   vis->xscale   = xscale;
   vis->yscale   = FixedMul(xscale, stretch);
   vis->patchheight = BIGSHORT(patch->height);
   vis->texturemid = texmid;
   vis->startfrac = 0;
   vis->heightsec = heightsec;

   // Minimize branching for flip
   vis->xiscale = FixedDiv(FRACUNIT, xscale) * flip;

   if (thing->flags2 & MF2_NARROWGFX)
      vis->xiscale >>= 1;

   if(flip < 0)
      vis->startfrac = ((fixed_t)BIGSHORT(patch->width) << FRACBITS) - 1;
   else
      vis->startfrac = 0;

   if (vis->x1 > x1)
      vis->startfrac += vis->xiscale*(vis->x1 - x1);

   if (vd.fixedcolormap)
       vis->colormap = vd.fixedcolormap;
   else
   {
      if ((thing->type == MT_FACESTABBER || thing->type == MT_EGGMOBILE_MECH || thing->type == MT_EGGMOBILE2_MECH || thing->type == MT_EGGMOBILE4) && (thing->flags2 & MF2_FRET) && (gametic & 1))
         vis->colormap = BOSSFLASHCOLORMAP;
      else
      {
         if (frame & FF_FULLBRIGHT)
            vis->colormap = 255;
         else
            vis->colormap = sec->lightlevel;

         vis->colormap = HWLIGHT(vis->colormap);
      }
   }

   // Draw these in high detail
   if (thing->type <= MT_SIGN)
      vis->patchnum |= 32768;
   
   if (thing->player && players[thing->player-1].pflags & PF_VERTICALFLIP)
      vis->patchnum |= 16384;

//   vis->colormaps = dc_colormaps;
}

static void R_PrepRing(ringmobj_t *thing, VINT isector, const int scenery)
{
   fixed_t tr_x, tr_y;
   fixed_t tx, tz, x1, x2;
   fixed_t xscale;
   spritedef_t   *sprdef;
   spriteframe_t *sprframe;
   patch_t      *patch;
   vissprite_t  *vis;
   VINT          lump;
   int      flip;
   int    doubleWide = scenery ? 2 : 1;
   int16_t x, y, zoff;

   if (!scenery)
   {
      // transform origin relative to viewpoint
      x = thing->x;
      y = thing->y;
      zoff = thing->z;
   }
   else
   {
      const scenerymobj_t *scenerymobj = (const scenerymobj_t*)thing;

      // transform origin relative to viewpoint
      x = scenerymobj->x & ~3;
      y = scenerymobj->y & ~3;
      zoff = (((scenerymobj->x & 3) << 2) | (scenerymobj->y & 3));
   }

   tr_x = (x<<FRACBITS) - vd.viewx;
   tr_y = (y<<FRACBITS) - vd.viewy;
   tz = FixedMul(tr_x, vd.viewcos) + FixedMul(tr_y, vd.viewsin);

   // thing is behind view plane?
   if(tz < MINZ || (tz > (2048-(512*scenery))*FRACUNIT)) // Cull draw distance
      return;

   tx = -(FixedMul(tr_y, vd.viewcos) - FixedMul(tr_x, vd.viewsin));

   // too far off the side?
   if(tx > (tz << 2) || tx < -(tz<<2))
      return;

   const state_t *state = &states[ringmobjstates[thing->type]];
   const VINT thingframe = state->frame;

   // We can assume a lot of things here!
   sprdef = &sprites[state->sprite];

   sprframe = &spriteframes[sprdef->firstframe + (thingframe & FF_FRAMEMASK)];

   lump = sprframe->lump;
   if (lump == -1)
      return;
   
   // sprite has a single view for all rotations
   flip = (thingframe & FF_FLIPPED) ? -1 : 1;
   if(!(lump & SL_SINGLESIDED))
   {
      VINT *sprlump = &spritelumps[sprframe->lump];
      
      // select proper rotation depending on player's view point
      angle_t ang  = R_PointToAngle2(vd.viewx, vd.viewy, x << FRACBITS, y << FRACBITS);
      lump = sprlump[(ang - (thing->pad << ANGLETOFINESHIFT) + (unsigned int)(ANG45 / 2)*9) >> 29];

      if (lump & SL_FLIPPED)
         flip = -1;
   }
//   else // sprite has a single view for all rotations

   lump &= SL_LUMPMASK;

   patch = W_POINTLUMPNUM(lump);
   xscale = FixedDiv(PROJECTION, tz);

   // calculate edges of the shape
#ifdef NARROW_SCENERY
   if (flip < 0)
      tx -= ((fixed_t)(BIGSHORT(patch->width)*doubleWide)-(fixed_t)(BIGSHORT(patch->leftoffset)*doubleWide)) << FRACBITS;
   else
      tx -= ((fixed_t)BIGSHORT(patch->leftoffset)*doubleWide) << FRACBITS;
#else
   const fixed_t offset = BIGSHORT(patch->leftoffset) << (FRACBITS);
   if (flip < 0)
      tx -= ((BIGSHORT(patch->width) << (FRACBITS)) - offset);
   else
      tx -= offset;
#endif

   x1 = (centerXViewportFrac + FixedMul(tx, xscale)) >> FRACBITS;

   // off the right side?
   if (x1 > viewportWidth)
       return;

#ifdef NARROW_SCENERY
   tx += ((fixed_t)((BIGSHORT(patch->width)*doubleWide))) << FRACBITS;
#else
   tx += ((fixed_t)BIGSHORT(patch->width) << FRACBITS);
#endif

   x2 = ((centerXViewportFrac + FixedMul(tx, xscale)) >> FRACBITS) - 1;

   // off the left side
   if (x2 < 0)
       return;

   // killough 4/9/98: clip things which are out of view due to height
//   tz = FixedMul(gzt, xscale);
//   if (tz > centerYFrac)
//       return;

//   tz = FixedMul(texmid, xscale);
//   if (tz < viewportHeight - centerYFrac)
//       return;

   // killough 3/27/98: exclude things totally separated
   // from the viewer, by either water or fake ceilings
   // killough 4/11/98: improve sprite clipping for underwater/fake ceilings
   const sector_t *sec = I_TO_SEC(isector);
   const VINT heightsec = sec->heightsec;
   const fixed_t thingz = scenery ? (thing->type < MT_STALAGMITE0 || thing->type > MT_STALAGMITE7 ? (sec->floorheight + (zoff << (FRACBITS+5))) : sec->ceilingheight - mobjinfo[thing->type].height) : zoff << FRACBITS;

   const fixed_t localgzt = thingz + ((fixed_t)BIGSHORT(patch->topoffset) << FRACBITS);
   if (heightsec >= 0 && vd.heightsec)   // only clip things which are in special sectors
   {
      const fixed_t thingHeight = I_TO_SEC(heightsec)->ceilingheight;

      if ((vd.underwater) != (localgzt < thingHeight))
         return;
   }

   if (thingz > sec->ceilingheight || localgzt < sec->floorheight)
      return;

   R_LockSpr();
   Mars_ClearCacheLine(&vd.vissprite_p);
   vis = (vissprite_t *)vd.vissprite_p;

   // get a new vissprite
   if(vd.vissprite_p >= vd.vispsprites)
   {
      R_UnlockSpr();
      return; // too many visible sprites already, leave room for psprites
   }
   vd.vissprite_p++;
   R_UnlockSpr();

   const fixed_t texmid = (thingz - vd.viewz) + ((fixed_t)BIGSHORT(patch->topoffset) << FRACBITS);

   vis->patchnum = lump;
#ifndef MARS
   vis->pixels   = R_CheckPixels(lump + 1);
#endif
   vis->x1       = x1 < 0 ? 0 : x1;
   vis->x2       = x2 >= viewportWidth ? viewportWidth - 1 : x2;
   vis->gx       = x;
   vis->gy       = y;
   vis->xscale   = xscale;
   vis->yscale   = FixedMul(xscale, stretch);
   vis->patchheight = BIGSHORT(patch->height);
   vis->texturemid = texmid;
   vis->startfrac = 0;
   vis->heightsec = heightsec;

   vis->xiscale = FixedDiv(FRACUNIT, xscale) * flip;
#ifdef NARROW_SCENERY
   if (scenery)
      vis->xiscale >>= 1;
#endif

   if(flip < 0)
      vis->startfrac = ((fixed_t)BIGSHORT(patch->width) << FRACBITS) - 1;
   else
      vis->startfrac = 0;

   if (vis->x1 > x1)
      vis->startfrac += vis->xiscale*(vis->x1 - x1);

   if (vd.fixedcolormap)
       vis->colormap = vd.fixedcolormap;
   else
   {
      if (thingframe & FF_FULLBRIGHT)
         vis->colormap = HWLIGHT(255);
      else
         vis->colormap = HWLIGHT(sec->lightlevel);
   }
}

//
// Process actors in all visible subsectors
//
void R_SpritePrep(void)
{
   volatile VINT * volatile pse = vd.vissectors;

   while (1)
   {
      volatile mobj_t *thing;

      R_LockSpr();
#ifdef MARS      
      Mars_ClearCacheLine(&vd.pvissector); // this also takes care of psecthing because of the alignment
#endif

      pse = vd.pvissector;
      if (vd.psecthing == NULL) {
         pse = ++vd.pvissector;
         if (pse >= vd.lastvissector) {
            R_UnlockSpr();

#ifdef MARS
            // each of the 2 CPUs bumps pvissector twice past the end: once
            // above and once more here when it's done. The one that gets
            // lastvissector+3 finishes last (incl. psprites) and sorts.
            R_LockSpr();
            Mars_ClearCacheLine(&vd.pvissector);
            pse = ++vd.pvissector;
            R_UnlockSpr();

            if (pse == vd.lastvissector + 3)
               R_SortSprites();
#else
            R_SortSprites();
#endif            
            break;
         }
         vd.psecthing = SPTR_TO_LPTR(sector_thinglist[*pse]);
      }

      R_UnlockSpr();

      while(1) // walk sector thing list
      {
         volatile mobj_t *next;

         R_LockSpr();

   #ifdef MARS
         Mars_ClearCacheLine(&vd.pvissector); // this also takes care of psecthing because of the alignment
   #endif
         if (vd.psecthing == NULL) {
            R_UnlockSpr();
            break;
         }

         thing = vd.psecthing;
         next = SPTR_TO_LPTR(thing->snext);
         vd.psecthing = next;

         R_UnlockSpr();

         if (thing->flags & MF_RINGMOBJ)
            R_PrepRing((ringmobj_t*)thing, *pse, !!(thing->flags & MF_NOBLOCKMAP)); // Devolve the MF_BLOCKMAP flag into a 1 or 0
         else if (!(thing->flags2 & MF2_DONTDRAW))
            R_PrepMobj((mobj_t*)thing);
      }
   }
}

#ifdef MARS

void Mars_Sec_R_SpritePrep(void)
{
   R_SpritePrep();
}

#endif

//
// Sort the vissprites by distance and find the screen split point for
// drawing them on two CPUs. Called from R_SpritePrep by the CPU that
// finishes last, once all vissprites and psprites are ready.
//
static void R_SortSprites(void)
{
   int i, count;
   unsigned half;
   unsigned midcount;
   viswall_t *spr;
   int sortedsprites[MAXVISSPRITES+1];
   viswall_t *wc;

#ifdef MARS
   Mars_ClearCacheLine(&vd.vissprites); // this will also take care of vispsprite_p, vissprite_p & sprscreenhalf
#endif

   count = 0;
   half = 0;
   midcount = 0;

   // add the gun midpoint
   for (spr = vd.vispsprites; spr < vd.vispsprite_p; spr++) {
        vissprite_t *pspr = (vissprite_t *)spr;
        int pixcount = pspr->x2 + 1 - pspr->x1;
        midcount += pixcount;
        half += (pspr->x1 + (pixcount >> 1)) * pixcount;
   }

   // sort mobj sprites by distance (back to front)
   // find approximate average middle point for all
   // sprites - this will be used to split the draw 
   // load between the two CPUs on the 32X
   for (wc = vd.vissprites, i = 0; wc != vd.vissprite_p; wc++, i++)
   {
       vissprite_t* ds = (vissprite_t *)wc;

       // average mid point
       unsigned xscale = ds->xscale;
       int pixcount = ds->x2 + 1 - ds->x1;

       midcount += pixcount;
       half += (ds->x1 + (pixcount >> 1)) * pixcount;

       // composite sort key: distance + id
       sortedsprites[1+count++] = (xscale << 8) + i;
   }

   // add masked segs
   for (wc = vd.viswalls; wc < vd.lastwallcmd; wc++)
   {
      int pixcount = wc->stop - wc->start + 1;

      if (pixcount <= 0)
         continue;
      if (!(wc->actionbits & AC_MIDTEXTURE))
         continue;

      midcount += pixcount;
      half += (wc->start + (pixcount >> 1)) * pixcount;
   }

   // average the mid point
   if (midcount > 0)
   {
      half /= midcount;
      if (!half || (int)half > viewportWidth)
         half = viewportWidth / 2;
   }

   // sort in RAM, then copy to the work buffer, which is in VRAM
   sortedsprites[0] = count;
   D_isort(sortedsprites+1, count);
   for (i = 0; i < count+1; i++)
      vd.gsortedsprites[i] = sortedsprites[i];

   vd.sprscreenhalf = half;
}

// EOF
