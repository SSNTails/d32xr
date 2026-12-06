/*
  Victor Luchits

  The MIT License (MIT)

  Copyright (c) 2021 Victor Luchits, Derek John Evans, id Software and ZeniMax Media

  Permission is hereby granted, free of charge, to any person obtaining a copy
  of this software and associated documentation files (the "Software"), to deal
  in the Software without restriction, including without limitation the rights
  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
  copies of the Software, and to permit persons to whom the Software is
  furnished to do so, subject to the following conditions:

  The above copyright notice and this permission notice shall be included in all
  copies or substantial portions of the Software.

  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
  SOFTWARE.
*/

#include "32x.h"
#include "doomdef.h"
#include "mars.h"
#include "r_local.h"
#include "lz.h"

/*
==============================================================================

						TEXTURE MAPPING CODE

==============================================================================
*/

#ifdef USE_C_DRAW

void I_DrawSpanLowC(int ds_y, int ds_x1, int ds_x2, int light, fixed_t ds_xfrac,
	fixed_t ds_yfrac, fixed_t ds_xstep, fixed_t ds_ystep, inpixel_t* ds_source, int dc_textwidth, int dc_texheight) ATTR_DATA_CACHE_ALIGN;

void I_DrawColumnLowC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight) ATTR_DATA_CACHE_ALIGN;
void I_DrawColumnNPo2LowC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight) ATTR_DATA_CACHE_ALIGN;


void I_DrawColumnC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight) ATTR_DATA_CACHE_ALIGN;
void I_DrawColumnNPo2C(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight) ATTR_DATA_CACHE_ALIGN;

/*
==================
=
= I_DrawColumn
=
= Source is the top of the column to scale
=
==================
*/

void I_DrawColumnLowC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight)
{
	unsigned	heightmask;
	pixel_t* dest;
	int16_t* dc_colormap;
	unsigned	frac;
	unsigned    count, n;
	int deststep;

#ifdef RANGECHECK
	if (dc_x >= viewportWidth || dc_yl < 0 || dc_yh >= viewportHeight)
		I_Error("R_DrawColumn: %i to %i at %i", dc_yl, dc_yh, dc_x);
#endif

	if (dc_yl > dc_yh)
		return;

	frac = frac_;
	heightmask = dc_texheight - 1;
	dest = viewportbuffer + dc_yl * 320 / 2 + dc_x;
	dc_colormap = (int16_t *)dc_colormaps + light;
	__asm volatile("mov %1,%0\n\t" : "=&r" (deststep) : "r"(320/2));

#define DO_PIXEL() do { \
		*dest = dc_colormap[dc_source[(frac >> FRACBITS) & heightmask]]; \
		dest += deststep; \
		frac += fracstep; \
	} while (0)

	count = dc_yh - dc_yl + 1;
	n = (count + 7) >> 3;

	switch (count & 7)
	{
	case 0: do { DO_PIXEL();
	case 7:      DO_PIXEL();
	case 6:      DO_PIXEL();
	case 5:      DO_PIXEL();
	case 4:      DO_PIXEL();
	case 3:      DO_PIXEL();
	case 2:      DO_PIXEL();
	case 1:      DO_PIXEL();
	} while (--n > 0);
	}

#undef DO_PIXEL
}

//
// CALICO: the Jag blitter could wrap around textures of arbitrary height, so
// we need to do the "tutti frutti" fix here. Carmack didn't bother fixing
// this for the NeXT "simulator" build of the game.
//
void I_DrawColumnNPo2LowC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight)
{
	unsigned	heightmask;
	pixel_t* dest;
	int16_t* dc_colormap;
	unsigned    count, n;
	unsigned 	frac;
	int deststep;

#ifdef RANGECHECK
	if (dc_x >= viewportWidth || dc_yl < 0 || dc_yh >= viewportHeight)
		I_Error("R_DrawColumn: %i to %i at %i", dc_yl, dc_yh, dc_x);
#endif

	if (dc_yl > dc_yh)
		return;

	heightmask = dc_texheight << FRACBITS;
	if (frac_ < 0)
		while ((frac_ += heightmask) < 0);
	else
	{
		while ((unsigned)frac_ >= heightmask)
			frac_ -= heightmask;
	}
	frac = frac_;

	dest = viewportbuffer + dc_yl * 320 / 2 + dc_x;
	dc_colormap = (int16_t *)dc_colormaps + light;
	__asm volatile("mov %1,%0\n\t" : "=&r" (deststep) : "r"(320/2));

	count = dc_yh - dc_yl + 1;
	n = (count + 7) >> 3;

#define DO_PIXEL() do { \
		*dest = dc_colormap[dc_source[frac >> FRACBITS]]; \
		dest += deststep; \
		if ((frac += fracstep) >= heightmask) \
			frac -= heightmask; \
	} while (0)

	switch (count & 7)
	{
	case 0: do { DO_PIXEL();
	case 7:      DO_PIXEL();
	case 6:      DO_PIXEL();
	case 5:      DO_PIXEL();
	case 4:      DO_PIXEL();
	case 3:      DO_PIXEL();
	case 2:      DO_PIXEL();
	case 1:      DO_PIXEL();
	} while (--n > 0);
	}

#undef DO_PIXEL
}

/*
================
=
= I_DrawSpan
=
================
*/
void I_DrawSpanLowC(int ds_y, int ds_x1, int ds_x2, int light, fixed_t ds_xfrac,
	fixed_t ds_yfrac, fixed_t ds_xstep, fixed_t ds_ystep, inpixel_t* ds_source, int dc_texwidth, int dc_texheight)
{
	unsigned xfrac, yfrac;
	pixel_t* dest;
	int		spot;
	unsigned count, n;
	int16_t* dc_colormap;
	unsigned xmask, ymask;

#ifdef RANGECHECK
	if (ds_x2 < ds_x1 || ds_x1<0 || ds_x2 >= viewportWidth || ds_y>viewportHeight)
		I_Error("R_DrawSpan: %i to %i at %i", ds_x1, ds_x2, ds_y);
#endif 

	count = ds_x2 - ds_x1 + 1;
	xfrac = ds_xfrac, yfrac = ds_yfrac;

	xmask = dc_texwidth - 1;
	ymask = (dc_texheight-1)*dc_texwidth;

	dest = viewportbuffer + ds_y * 320 / 2 + ds_x1;
	dc_colormap = (int16_t *)dc_colormaps + light;

#define DO_PIXEL() do { \
		spot = ((yfrac >> 16) & ymask) + ((xfrac >> 16) & xmask); \
		*dest++ = dc_colormap[ds_source[spot]]; \
		xfrac += ds_xstep, yfrac += ds_ystep; \
	} while(0)

	n = (count + 7) >> 3;
	switch (count & 7)
	{
	case 0: do { DO_PIXEL();
	case 7:      DO_PIXEL();
	case 6:      DO_PIXEL();
	case 5:      DO_PIXEL();
	case 4:      DO_PIXEL();
	case 3:      DO_PIXEL();
	case 2:      DO_PIXEL();
	case 1:      DO_PIXEL();
	} while (--n > 0);
	}

#undef DO_PIXEL
}

void I_DrawColumnC(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight)
{
	unsigned	heightmask;
	int8_t *dest;
	int8_t *dc_colormap;
	unsigned	frac;
	unsigned    count, n;
	int deststep;

#ifdef RANGECHECK
	if (dc_x >= viewportWidth || dc_yl < 0 || dc_yh >= viewportHeight)
		I_Error("R_DrawColumn: %i to %i at %i", dc_yl, dc_yh, dc_x);
#endif

	if (dc_yl > dc_yh)
		return;

	frac = frac_;
	heightmask = dc_texheight - 1;
	dest = (int8_t *)viewportbuffer + dc_yl * 320 + dc_x;
	dc_colormap = (int8_t *)(dc_colormaps + light);
	__asm volatile("mov %1,%0\n\t" : "=&r" (deststep) : "r"(320));

#define DO_PIXEL() do { \
		*dest = dc_colormap[(int8_t)dc_source[(frac >> FRACBITS) & heightmask]] & 0xff; \
		dest += deststep; \
		frac += fracstep; \
	} while (0)

	count = dc_yh - dc_yl + 1;
	n = (count + 7) >> 3;

	switch (count & 7)
	{
	case 0: do { DO_PIXEL();
	case 7:      DO_PIXEL();
	case 6:      DO_PIXEL();
	case 5:      DO_PIXEL();
	case 4:      DO_PIXEL();
	case 3:      DO_PIXEL();
	case 2:      DO_PIXEL();
	case 1:      DO_PIXEL();
	} while (--n > 0);
	}

#undef DO_PIXEL
}

void I_DrawColumnNPo2C(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight)
{
	unsigned	heightmask;
	int8_t *dest;
	int8_t *dc_colormap;
	unsigned    count, n;
	unsigned 	frac;
	int deststep;

#ifdef RANGECHECK
	if (dc_x >= viewportWidth || dc_yl < 0 || dc_yh >= viewportHeight)
		I_Error("R_DrawColumn: %i to %i at %i", dc_yl, dc_yh, dc_x);
#endif

	if (dc_yl > dc_yh)
		return;

	heightmask = dc_texheight << FRACBITS;
	if (frac_ < 0)
		while ((frac_ += heightmask) < 0);
	else
	{
		while ((unsigned)frac_ >= heightmask)
			frac_ -= heightmask;
	}
	frac = frac_;

	dest = (int8_t *)viewportbuffer + dc_yl * 320 + dc_x;
	dc_colormap = (int8_t *)(dc_colormaps + light);
	__asm volatile("mov %1,%0\n\t" : "=&r" (deststep) : "r"(320));

	count = dc_yh - dc_yl + 1;
	n = (count + 7) >> 3;

#define DO_PIXEL() do { \
		*dest = dc_colormap[(int8_t)dc_source[frac >> FRACBITS]] & 0xff; \
		dest += deststep; \
		if ((frac += fracstep) >= heightmask) \
			frac -= heightmask; \
	} while (0)

	switch (count & 7)
	{
	case 0: do { DO_PIXEL();
	case 7:      DO_PIXEL();
	case 6:      DO_PIXEL();
	case 5:      DO_PIXEL();
	case 4:      DO_PIXEL();
	case 3:      DO_PIXEL();
	case 2:      DO_PIXEL();
	case 1:      DO_PIXEL();
	} while (--n > 0);
	}

#undef DO_PIXEL
}

#endif

#ifdef POTATO_MODE
/*
================
=
= I_DrawSpanPotatoLow
=
================
*/
void I_DrawSpanPotatoLow(int ds_y, int ds_x1, int ds_x2, int light, fixed_t ds_xfrac,
	fixed_t ds_yfrac, fixed_t ds_xstep, fixed_t ds_ystep, inpixel_t* ds_source, int dc_texheight)
{
	pixel_t* dest, pix;
	unsigned count;
	short* dc_colormap;

#ifdef RANGECHECK
	if (ds_x2 < ds_x1 || ds_x1<0 || ds_x2 >= viewportWidth || ds_y>viewportHeight)
		I_Error("R_DrawSpan: %i to %i at %i", ds_x1, ds_x2, ds_y);
#endif

	if (ds_x2 < ds_x1)
		return;

	count = ds_x2 - ds_x1 + 1;

	dest = viewportbuffer + ds_y * 320 / 2 + ds_x1;
	dc_colormap = (int16_t *)dc_colormaps + light;
	pix = dc_colormap[(int8_t)ds_source[513]];

	do {
		*dest++ = pix;
	} while (--count > 0);
}
#endif

void I_DrawColumnNoDraw(int dc_x, int dc_yl, int dc_yh, int light, fixed_t frac_,
	fixed_t fracstep, inpixel_t* dc_source, int dc_texheight)
{

}

void I_DrawSpanNoDraw(int ds_y, int ds_x1, int ds_x2, int light, fixed_t ds_xfrac,
	fixed_t ds_yfrac, fixed_t ds_xstep, fixed_t ds_ystep, inpixel_t* ds_source, int dc_texwidth, int dc_texheight)
{

}

void I_DrawSpanColorNoDraw(int ds_y, int ds_x1, int ds_x2, int color_index)
{

}

void I_DrawSkyColumnNoDraw(int dc_x, int dc_yl, int dc_yh)
{

}

/*
=============
=
= DrawJagobjLump
=
=============
*/

void GetJagobjSize(int lumpnum, int* ow, int *oh)
{
	LZSTATE gfx_lz;

	uint8_t lz_buf[LZ_BUF_SIZE];

	byte* lump;
	jagobj_t* jo;

	if (lumpnum < 0)
		return;

	lump = W_POINTLUMPNUM(lumpnum);
	if (!(lumpinfo[lumpnum].name[0] & 0x80))
	{
		// uncompressed
		jo = (jagobj_t*)lump;
	}
	else // decompress
	{

		LzSetup(&gfx_lz, lump, lz_buf, LZ_BUF_SIZE);
		if (LzReadPartial(&gfx_lz, 16) != 16)
			return;

		jo = (jagobj_t*)gfx_lz.output;
	}

	if (ow) *ow = BIGSHORT(jo->width);
	if (oh) *oh = BIGSHORT(jo->height);
}

void DrawJagobjLump(int lumpnum, int x, int y, int* ow, int* oh)
{
	LZSTATE gfx_lz;
	uint8_t lz_buf[LZ_BUF_SIZE];
	byte* lump;
	jagobj_t* jo;
	int width, height;

	if (lumpnum < 0 || y < 0) // Drawing above the top of the screen is not supported.
		return;

	lump = W_POINTLUMPNUM(lumpnum);
	if (!(lumpinfo[lumpnum].name[0] & 0x80))
	{
		// uncompressed
		jo = (jagobj_t*)lump;
		if (ow) *ow = BIGSHORT(jo->width);
		if (oh) *oh = BIGSHORT(jo->height);
		DrawJagobj((void*)lump, x, y);
		return;
	}

	LzSetup(&gfx_lz, lump, lz_buf, LZ_BUF_SIZE);
	if (LzReadPartial(&gfx_lz, 16) != 16)
		return;

	jo = (jagobj_t*)gfx_lz.output;
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);

	if (ow) *ow = width;
	if (oh) *oh = height;

	if (x + width > 320)
		width = 320 - x;
	if (y + height > mars_framebuffer_height)
		height = mars_framebuffer_height - y;

	if (width < 1 || height < 1)
		return;
	{
		byte* dest;
		byte* source;
		byte* fb;
		pixel_t* ob;
		unsigned p;

		source = gfx_lz.output;
		p = 16;

		fb = (byte*)I_FrameBuffer();
		ob = I_OverwriteBuffer();

		dest = fb + y * 320 + x;
		for (; height; height--)
		{
			int i;

			LzReadPartial(&gfx_lz, width);

			i = 0;
			if (p + width > LZ_BUF_SIZE) {
				int rem = LZ_BUF_SIZE - p;
				for (; i < rem; i++)
					dest[i] = source[p++];
				p = 0;
			}

			if ((i & 1) == 0 && (width & 1) == 0 && (p & 1) == 0 && (x & 1) == 0)
			{
				int j = i;
				pixel_t* dest2 = ob + ((dest - fb + i) >> 1);
				pixel_t* source2 = (pixel_t*)&source[p];
				for (; i < width; i += 2)
					*dest2++ = *source2++;
				p += width - j;
			}
			else
			{
				for (; i < width; i++)
					dest[i] = source[p++];
			}

			dest += 320;
		}
	}
}

// NOTE: Using a colormap is slower because it must
// draw only one byte at a time, not two.
void DrawJagobjWithColormap(jagobj_t* jo, int x, int y, 
	int src_x, int src_y, int src_w, int src_h, pixel_t *fb, int colormap)
{
	int16_t *dc_colormap = (int16_t*)dc_colormaps + colormap;
	int		srcx, srcy;
	int		width, height, depth, flags, index;
	int		rowsize, inc;
	byte	*dest, *source;

	rowsize = BIGSHORT(jo->width);
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);
	depth = BIGSHORT(jo->depth);
	flags = BIGSHORT(jo->flags);
	index = BIGSHORT(jo->index);

	if (src_w > 0)
		width = src_w;
	else if (src_w < 0)
		width += src_w;

	if (src_h > 0)
		height = src_h;
	else if (src_h < 0)
		height += src_h;

	srcx = 0;
	srcy = 0;

	if (x < 0)
	{
		width += x;
		srcx = -x;
		x = 0;
	}
	srcx += src_x;

	if (y < 0)
	{
		srcy = -y;
		height += y;
		y = 0;
	}
	srcy += src_y;

	if (x + width > 320)
		width = 320 - x;
	if (y + height > mars_framebuffer_height)
		height = mars_framebuffer_height - y;
	inc = rowsize - width;

	if (width < 1 || height < 1)
		return;

	if (depth == 2)
	{
		inc >>= 1;
		srcx >>= 1;
		rowsize >>= 1;
		index = (index << 1) + (flags & 2 ? 1 : 0);
	}

	dest = (byte*)fb + y * 320 + x;
	source = jo->data + srcx + srcy * rowsize;

	if (depth == 2)
	{
		for (; height; height--)
		{
			int n = (width + 3) >> 2;
			switch (width & 3)
			{
			case 0: do { *dest++ = dc_colormap[index + (((*source >> 4) & 0xF) << 1)];
			case 3:      *dest++ = dc_colormap[index + (((*source >> 0) & 0xF) << 1)], source++;
			case 2:      *dest++ = dc_colormap[index + (((*source >> 4) & 0xF) << 1)];
			case 1:      *dest++ = dc_colormap[index + (((*source >> 0) & 0xF) << 1)], source++;
			} while (--n > 0);
			}
			source += inc;
			dest += 320 - width;
		}
		return;
	}

	for (; height; height--)
	{
		int n = (width + 3) >> 2;
		switch (width & 3)
		{
		case 0: do { *dest++ = dc_colormap[*source++];
		case 3:      *dest++ = dc_colormap[*source++];
		case 2:      *dest++ = dc_colormap[*source++];
		case 1:      *dest++ = dc_colormap[*source++];
		} while (--n > 0);
		}
		source += rowsize - width;
		dest += 320 - width;
	}
}

// NOTE: Using a colormap is slower because it must
// draw only one byte at a time, not two.
void DrawJagobjLumpWithColormap(int lumpnum, int x, int y, int* ow, int* oh, int colormap)
{
	int16_t *dc_colormap = (int16_t*)dc_colormaps + colormap;
	LZSTATE gfx_lz;
	uint8_t lz_buf[LZ_BUF_SIZE];
	byte* lump;
	jagobj_t* jo;
	int width, height;

	if (lumpnum < 0 || y < 0) // Drawing above the top of the screen is not supported.
		return;

	lump = W_POINTLUMPNUM(lumpnum);
	if (!(lumpinfo[lumpnum].name[0] & 0x80))
	{
		// uncompressed
		jo = (jagobj_t*)lump;
		if (ow) *ow = BIGSHORT(jo->width);
		if (oh) *oh = BIGSHORT(jo->height);
		DrawJagobjWithColormap((void*)lump, x, y, 0, 0, 0, 0, I_OverwriteBuffer(), colormap);
		return;
	}

	LzSetup(&gfx_lz, lump, lz_buf, LZ_BUF_SIZE);
	if (LzReadPartial(&gfx_lz, 16) != 16)
		return;

	jo = (jagobj_t*)gfx_lz.output;
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);

	if (ow) *ow = width;
	if (oh) *oh = height;

	if (x + width > 320)
		width = 320 - x;
	if (y + height > mars_framebuffer_height)
		height = mars_framebuffer_height - y;

	if (width < 1 || height < 1)
		return;
	{
		byte* dest;
		byte* source;
		byte* fb;
		unsigned p;

		source = gfx_lz.output;
		p = 16;

		fb = (byte*)I_FrameBuffer();

		dest = fb + y * 320 + x;
		for (; height; height--)
		{
			int i;

			LzReadPartial(&gfx_lz, width);

			i = 0;
			if (p + width > LZ_BUF_SIZE) {
				int rem = LZ_BUF_SIZE - p;
				for (; i < rem; i++)
					dest[i] = dc_colormap[source[p++]];
				p = 0;
			}

			for (; i < width; i++)
				dest[i] = dc_colormap[source[p++]];

			dest += 320;
		}
	}
}

/*
Draw the text banner on the left side of the screen. Used for the title card.
*/
void DrawScrollingBanner(short ltzz_lump, int x_pos, int y_shift)
{
	const jagobj_t *jo = (jagobj_t*)W_POINTLUMPNUM(ltzz_lump);
	pixel_t *fb = I_OverwriteBuffer();
	pixel_t *dest = fb;
	const pixel_t *source;
	const short height = jo->height;

	x_pos &= ~0x01;	// No odd positions allowed!
	short source_offset;
	if (y_shift >= 0) {
		source_offset = ((height - (y_shift % height)) << 4) - x_pos;
	}
	else {
		source_offset = ((-y_shift % height) << 4) - x_pos;
	}

	if ((viewportNum & 1) == VIEWPORT_H32) {
		source_offset += (VIEWPORT_OVERDRAW_AREA >> 1);
		dest += ((VIEWPORT_OVERDRAW_AREA >> 1) >> 1);
		x_pos -= (VIEWPORT_OVERDRAW_AREA >> 1);
	}

	for (int dest_row=0; dest_row < viewportHeight; dest_row++)
	{
		source_offset += 16;
		source_offset %= (height*16);

		source = (pixel_t *)(jo->data + source_offset);

		switch(x_pos) {
			case 0:
				*dest++ = *source++;
			case -2:
				*dest++ = *source++;
			case -4:
				*dest++ = *source++;
			case -6:
				*dest++ = *source++;
			case -8:
				*dest++ = *source++;
			case -10:
				*dest++ = *source++;
			case -12:
				*dest++ = *source++;
			case -14:
				*dest = *source;
		}

		dest += (320 - 16 - x_pos + 2) / 2;
	}
}

/*
Draw the chevrons on the left side of the screen. Used for the title card.
*/
void DrawScrollingChevrons(short chev_lump, int x_pos, int y_shift)
{
	const jagobj_t *jo = (jagobj_t*)W_POINTLUMPNUM(chev_lump);
	pixel_t *fb = I_OverwriteBuffer();
	pixel_t *dest = fb;
	const pixel_t *source;
	const short height = 32;

	x_pos &= ~0x01;	// No odd positions allowed!
	short source_offset;
	if (y_shift >= 0) {
		source_offset = ((height - (y_shift % height)) * 26);
	}
	else {
		source_offset = ((-y_shift % height) * 26);
	}

	if (x_pos <= 0) {
		source_offset -= x_pos;

		if ((viewportNum & 1) == VIEWPORT_H32) {
			source_offset += (VIEWPORT_OVERDRAW_AREA >> 1);
			dest += ((VIEWPORT_OVERDRAW_AREA >> 1) >> 1);
			x_pos -= (VIEWPORT_OVERDRAW_AREA >> 1);
		}
	}
	else if (x_pos > 0) {
		dest += (x_pos >> 1);
		x_pos = 0;
	}

	for (int dest_row=0; dest_row < viewportHeight; dest_row++)
	{
		source = (pixel_t *)(jo->data + source_offset);

		switch(x_pos) {
			case 0:
				*dest++ = *source++;
			case -2:
				*dest++ = *source++;
			case -4:
				*dest++ = *source++;
			case -6:
				*dest++ = *source++;
			case -8:
				*dest++ = *source++;
			case -10:
				*dest++ = *source++;
			case -12:
				*dest++ = *source++;
			case -14:
				*dest++ = *source++;
			case -16:
				*dest++ = *source++;
			case -18:
				*dest++ = *source++;
			case -20:
				*dest++ = *source++;
			case -22:
				*dest++ = *source++;
			case -24:
				*dest = *source;
		}

		dest += (320 - 26 - x_pos + 2) / 2;

		source_offset += 26;
		source_offset %= (height*26);
	}
}

/*
=============
=
= DrawTiledLetterbox
=
=============
*/
/*
void DrawTiledLetterbox2(int flat)
{
	if (debugmode == DEBUGMODE_NODRAW)
		return;
	if (flat <= 0)
		return;

	int			yt;
	const flatsize_t *flatSize = GetFlatSize(flat - firstflat);
	const int	w = (1 << flatSize->width), top_h = 21, bottom_h = 21-10;
	const int	hw = w / 2;
	const int xtiles = (320 + w - 1) / w;
	pixel_t* bdest;
	const pixel_t* bsrc;

	// Draw the top letterbox.
	bsrc = (const pixel_t*)W_POINTLUMPNUM(flat);
	bdest = I_FrameBuffer();
	const pixel_t* source = bsrc + ((32-21)*hw);
	const short two_black_pixels = (COLOR_BLACK<<8)|COLOR_BLACK;

	for (yt = 0; yt < top_h; yt++)
	{
		for (int xt = 0; xt < xtiles; xt++)
		{
			for (int x = 0; x < hw; x++)
				*bdest++ = source[x];
		}

		source += hw;
	}
	
	for (int xt = 0; xt < 320/2; xt++)
		*bdest++ = two_black_pixels;


	// Draw the bottom letterbox.
	bdest += ((320*180)/2);
	source = bsrc;

	for (yt = 0; yt < bottom_h; yt++)
	{
		for (int xt = 0; xt < xtiles; xt++)
		{
			for (int x = 0; x < hw; x++)
				*bdest++ = source[x];
		}

		source += hw;
	}
}

void DrawTiledLetterbox(void)
{
	I_ClearFrameBuffer();	// Needed for PAL and for stages without border flats.

	if (gamemapinfo.borderFlat > 0) {
		DrawTiledLetterbox2(gamemapinfo.borderFlat);
	}
}
*/

void ClearViewportOverdraw(void)
{
	pixel_t *framebuffer = I_OverwriteBuffer();

	// For levels, the last 11 lines are free memory; don't overwrite!
	//const int lines_used = IsLevel() ? 224-11 : 224;
	const int lines_used = IsLevel() ? viewportHeight : 224;

#if (VIEWPORT_OVERDRAW_AREA & 0xF) == 0
	const int overdraw_width = VIEWPORT_OVERDRAW_AREA >> 4;
	for (int y=0; y < lines_used; y++) {
		for (int x=0; x < overdraw_width; x++) {
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
		}

		framebuffer += ((SCREENWIDTH >> 1) - (((VIEWPORT_OVERDRAW_AREA + 2) >> 1) & 0x1FE));

		for (int x=0; x < overdraw_width; x++) {
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
		}
	}
#elif (VIEWPORT_OVERDRAW_AREA & 0x7) == 0
	const int overdraw_width = VIEWPORT_OVERDRAW_AREA >> 3;
	for (int y=0; y < lines_used; y++) {
		for (int x=0; x < overdraw_width; x++) {
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
		}

		framebuffer += ((SCREENWIDTH >> 1) - (((VIEWPORT_OVERDRAW_AREA + 2) >> 1) & 0x1FE));

		for (int x=0; x < overdraw_width; x++) {
			*framebuffer++ = 0x1F1F;
			*framebuffer++ = 0x1F1F;
		}
	}
#endif
}

/*
=============
=
= DrawTiledBackground
=
=============
*/

void DrawTiledBackground2(int flat)
{
	int			y, yt;
	const flatsize_t *flatSize = GetFlatSize(flat - firstflat);
	const int	w = 1 << flatSize->width;
	const int 	h = 1 << flatSize->height;
	const int	hw = w / 2;
	const int xtiles = (320 + w - 1) / w;
	const int ytiles = (224 + h - 1) / h;
	pixel_t* bdest;
	const pixel_t* bsrc;

	if (debugmode == DEBUGMODE_NODRAW)
		return;
	if (flat <= 0)
		return;

	bsrc = (const pixel_t*)W_POINTLUMPNUM(flat);
	bdest = I_FrameBuffer();

	y = 0;
	for (yt = 0; yt < ytiles; yt++)
	{
		int y1;
		const pixel_t* source = bsrc;

		for (y1 = 0; y1 < w; y1++)
		{
			int xt;

			for (xt = 0; xt < xtiles; xt++) {
				int x;
				for (x = 0; x < hw; x++)
					*bdest++ = source[x];
			}

			y++;
			source += hw;
			if (y == mars_framebuffer_height)
				return;
		}
	}
}

/*
void DrawTiledBackground(void)
{
	if (gameinfo.borderFlat <= 0)
	{
		I_ClearFrameBuffer();
		return;
	}
	DrawTiledBackground2(gameinfo.borderFlat);
}
*/

void EraseBlock(int x, int y, int width, int height)
{
}

void DrawScaledJagobj(jagobj_t* jo, int x, int y, 
	fixed_t ratio_w, fixed_t ratio_h, pixel_t *fb)
{
	int		srcx, srcy;
	int		width, height;//, flags, index;
	fixed_t	total_scaled_w, total_scaled_h;
	int		rowsize;
	fixed_t	inc_x, inc_y;
	uint8_t	*dest, *source;

	rowsize = BIGSHORT(jo->width);
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);
//	flags = BIGSHORT(jo->flags);
//	index = BIGSHORT(jo->index);

	/*
	if (src_w > 0)
		width = src_w;
	else if (src_w < 0)
		width += src_w;

	if (src_h > 0)
		height = src_h;
	else if (src_h < 0)
		height += src_h;
	*/

	srcx = 0;
	srcy = 0;

	if (x < 0)
	{
		width += x;
		srcx = -x;
		x = 0;
	}
	//srcx += src_x;

	if (y < 0)
	{
		srcy = -y;
		height += y;
		y = 0;
	}
	//srcy += src_y;

	if (x + width > 320)
		width = 320 - x;
	if (y + height > mars_framebuffer_height)
		height = mars_framebuffer_height - y;

	if (width < 1 || height < 1)
		return;

	total_scaled_w = FixedMul((width << 16), ratio_w) >> 17;
	total_scaled_h = FixedMul((height << 16), ratio_h) >> 16;

	ratio_w = FixedDiv(FRACUNIT, ratio_w);
	ratio_h = FixedDiv(FRACUNIT, ratio_h);

	inc_x = 0;
	inc_y = 0;

	dest = (byte*)fb + y * 320 + x;
	source = jo->data + srcx + srcy * rowsize;

	//if ((x & 1) == 0 && (width & 1) == 0 && (rowsize & 1) == 0)
	{
		pixel_t* dest2 = (pixel_t*)dest;

		uint8_t* source2 = source;
		uint8_t* source3 = source;

		for (; total_scaled_h; total_scaled_h--)
		{
			for (int n = total_scaled_w; n > 0; n--)
			{
				pixel_t word = (*source2) << 8;

				inc_x += ratio_w;
				source2 += (inc_x >> 16);
				inc_x &= 0xFFFF;

				word |= (*source2);
				*dest2++ = word;

				inc_x += ratio_w;
				source2 += (inc_x >> 16);
				inc_x &= 0xFFFF;
			}

			dest2 += (160 - total_scaled_w);

			inc_y += ratio_h;
			source3 += (width * (inc_y >> 16));
			source2 = source3;
			inc_y &= 0xFFFF;

			inc_x = 0;
		}

		return;
	}
}

void DrawScaledJagobj_15bpp(jagobj_t* jo, int x, int y, 
	fixed_t ratio_w, fixed_t ratio_h, boolean masked, pixel_t *fb)
{
	int		srcx, srcy;
	int		width, height;
	int		clipped_x, clipped_y;
	fixed_t	total_scaled_w, total_scaled_h;
	fixed_t	inc_x, inc_y;
	uint16_t	*dest, *source;

	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);

	srcx = 0;
	srcy = 0;
	clipped_x = 0;
	clipped_y = 0;

	if (width < 1 || height < 1)
		return;

	if (x < 0) {
		clipped_x = -x;
		x = 0;
	}
	total_scaled_w = FixedMul((width << 16), ratio_w) >> 16;
	total_scaled_w -= clipped_x;

	if (x + total_scaled_w > 320) {
		total_scaled_w = 320 - x;
	}
	if (total_scaled_w <= 0) {
		return;
	}

	if (y < 0) {
		clipped_y = -y;
		y = 0;
	}
	total_scaled_h = FixedMul((height << 16), ratio_h) >> 16;
	total_scaled_h -= clipped_y;

	if (y + total_scaled_h > 204) {
		total_scaled_h = 204 - y;
	}
	if (total_scaled_h <= 0) {
		return;
	}

	ratio_w = FixedDiv(FRACUNIT, ratio_w);
	ratio_h = FixedDiv(FRACUNIT, ratio_h);

	inc_x = FixedMul((int64_t)clipped_x * FRACUNIT, ratio_w);
	srcx = (inc_x >> 16) << 1;
	inc_x &= 0xFFFF;
	inc_y = FixedMul((int64_t)clipped_y * FRACUNIT, ratio_h);
	srcy = inc_y >> 16;
	inc_y &= 0xFFFF;

	dest = (uint16_t*)((byte*)fb + (y * (320<<1)) + (x<<1));
	source = (uint16_t*)(jo->data + srcx + ((srcy * width) << 1));

	pixel_t* dest2 = (pixel_t*)dest;

	uint16_t* source2 = source;
	uint16_t* source3 = source;

	if (masked) {
		for (; total_scaled_h; total_scaled_h--)
		{
			for (int n = total_scaled_w; n > 0; n--)
			{
				// Don't draw pixels not marked high-priority.
				if (*source2 & 0x8000) {
					*dest2 = *source2;
				}
				dest2++;

				inc_x += ratio_w;
				source2 += (inc_x >> 16);
				inc_x &= 0xFFFF;
			}

			dest2 += (320 - total_scaled_w);

			inc_y += ratio_h;
			source3 += ((width) * (inc_y >> 16));
			source2 = source3;
			inc_y &= 0xFFFF;

			inc_x = 0;
		}
	}
	else {
		for (; total_scaled_h; total_scaled_h--)
		{
			for (int n = total_scaled_w; n > 0; n--)
			{
				*dest2++ = *source2;

				inc_x += ratio_w;
				source2 += (inc_x >> 16);
				inc_x &= 0xFFFF;
			}

			dest2 += (320 - total_scaled_w);

			inc_y += ratio_h;
			source3 += ((width) * (inc_y >> 16));
			source2 = source3;
			inc_y &= 0xFFFF;

			inc_x = 0;
		}
	}
}

void DrawScaledJagobj_15bppWithOrigin(jagobj_t* jo, int x, int y,
	int origin_x, int origin_y, fixed_t ratio_w, fixed_t ratio_h,
	boolean masked, pixel_t *fb)
{
	x -= FixedMul(origin_x * FRACUNIT, ratio_w) >> 16;
	y -= FixedMul(origin_y * FRACUNIT, ratio_h) >> 16;
	DrawScaledJagobj_15bpp(jo, x, y, ratio_w, ratio_h,
		masked, fb);
}

static inline uint16_t Blend15bppComponent(uint16_t source, uint16_t dest,
	unsigned blend_shift)
{
	return (source + ((dest << blend_shift) - dest)) >> blend_shift;
}

void DitheredVerticalShadow_15bpp(pixel_t *fb, int y, int height, boolean even, boolean odd) {
	uint16_t *dest = (uint16_t*)((byte*)fb + (y * (320 << 1)));

	if (even && odd) {
		// All pixels
		const int pixel_count = (height * 320);
		for (int n=0; n < pixel_count; n++) {
			uint16_t dest_pixel = *dest;
			uint16_t blue = Blend15bppComponent(0, (dest_pixel >> 10) & 0x1F, 1);
			uint16_t green = Blend15bppComponent(0, (dest_pixel >> 5) & 0x1F, 1);
			uint16_t red = Blend15bppComponent(0, dest_pixel & 0x1F, 1);
			*dest++ = 0x8000 | (blue << 10) | (green << 5) | red;
		}
	}
	else {
		int alternate = 1;
		if (odd) {
			// Start on odd pixels
			dest++;
			alternate = -1;
		}
		for (int y=0; y < height; y++) {
			for (int x=0; x < 160; x++) {
				uint16_t dest_pixel = *dest;
				uint16_t blue = Blend15bppComponent(0, (dest_pixel >> 10) & 0x1F, 1);
				uint16_t green = Blend15bppComponent(0, (dest_pixel >> 5) & 0x1F, 1);
				uint16_t red = Blend15bppComponent(0, dest_pixel & 0x1F, 1);
				*dest = 0x8000 | (blue << 10) | (green << 5) | red;
				dest += 2;
			}
			dest += alternate;
			alternate = -alternate;
		}
	}
}

void DrawJagobj_15bppBlendNomask(jagobj_t* jo, int x, int y,
	unsigned blend_shift, pixel_t *fb)
{
	int width, height;
	int srcx = 0, srcy = 0;
	int draw_width, draw_height;
	uint16_t *dest, *source;

	if (blend_shift > 5)
		blend_shift = 5;

	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);

	if (width < 1 || height < 1)
		return;

	if (x < 0) {
		srcx = -x;
		x = 0;
	}
	draw_width = width - srcx;
	if (x + draw_width > 320)
		draw_width = 320 - x;
	if (draw_width <= 0)
		return;

	if (y < 0) {
		srcy = -y;
		y = 0;
	}
	draw_height = height - srcy;
	if (y + draw_height > 204)
		draw_height = 204 - y;
	if (draw_height <= 0)
		return;

	dest = (uint16_t*)((byte*)fb + (y * (320 << 1)) + (x << 1));
	source = (uint16_t*)(jo->data + ((srcy * width + srcx) << 1));

	for (int row = 0; row < draw_height; row++) {
		for (int col = 0; col < draw_width; col++) {
			uint16_t source_pixel = source[col];
			uint16_t dest_pixel = dest[col];
			uint16_t blue = Blend15bppComponent((source_pixel >> 10) & 0x1F,
				(dest_pixel >> 10) & 0x1F, blend_shift);
			uint16_t green = Blend15bppComponent((source_pixel >> 5) & 0x1F,
				(dest_pixel >> 5) & 0x1F, blend_shift);
			uint16_t red = Blend15bppComponent(source_pixel & 0x1F,
				dest_pixel & 0x1F, blend_shift);
			dest[col] = (source_pixel & 0x8000) | (blue << 10) |
				(green << 5) | red;
		}
		source += width;
		dest += 320;
	}
}

static void DrawScaledJagobj_15bppBlendClipped(jagobj_t* jo, int x, int y,
	fixed_t ratio_w, fixed_t ratio_h, unsigned blend_shift,
	boolean masked, int clip_x, int clip_y, int clip_width, int clip_height,
	pixel_t *fb)
{
	int srcx, srcy;
	int width, height;
	int clipped_x, clipped_y;
	int clip_right, clip_bottom;
	fixed_t total_scaled_w, total_scaled_h;
	fixed_t inc_x, inc_y;
	uint16_t *dest, *source;

	if (clip_width <= 0 || clip_height <= 0)
		return;

	int64_t right = (int64_t)clip_x + clip_width;
	int64_t bottom = (int64_t)clip_y + clip_height;
	if (right <= 0 || bottom <= 0 || clip_x >= 320 || clip_y >= 204)
		return;

	if (clip_x < 0)
		clip_x = 0;
	if (clip_y < 0)
		clip_y = 0;
	clip_right = right > 320 ? 320 : (int)right;
	clip_bottom = bottom > 204 ? 204 : (int)bottom;

	if (blend_shift > 5)
		blend_shift = 5;

	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);

	srcx = 0;
	srcy = 0;
	clipped_x = 0;
	clipped_y = 0;

	if (width < 1 || height < 1)
		return;

	if (x < clip_x) {
		clipped_x = clip_x - x;
		x = clip_x;
	}
	total_scaled_w = FixedMul((width << 16), ratio_w) >> 16;
	total_scaled_w -= clipped_x;

	if (x + total_scaled_w > clip_right)
		total_scaled_w = clip_right - x;
	if (total_scaled_w <= 0)
		return;

	if (y < clip_y) {
		clipped_y = clip_y - y;
		y = clip_y;
	}
	total_scaled_h = FixedMul((height << 16), ratio_h) >> 16;
	total_scaled_h -= clipped_y;

	if (y + total_scaled_h > clip_bottom)
		total_scaled_h = clip_bottom - y;
	if (total_scaled_h <= 0)
		return;

	ratio_w = FixedDiv(FRACUNIT, ratio_w);
	ratio_h = FixedDiv(FRACUNIT, ratio_h);

	inc_x = FixedMul((int64_t)clipped_x * FRACUNIT, ratio_w);
	srcx = (inc_x >> 16) << 1;
	inc_x &= 0xFFFF;
	inc_y = FixedMul((int64_t)clipped_y * FRACUNIT, ratio_h);
	srcy = inc_y >> 16;
	inc_y &= 0xFFFF;

	dest = (uint16_t*)((byte*)fb + (y * (320 << 1)) + (x << 1));
	source = (uint16_t*)(jo->data + srcx + ((srcy * width) << 1));

	uint16_t *dest2 = dest;
	uint16_t *source2 = source;
	uint16_t *source3 = source;

	for (; total_scaled_h; total_scaled_h--) {
		for (int n = total_scaled_w; n > 0; n--) {
			uint16_t source_pixel = *source2;
			if (!masked || (source_pixel & 0x8000)) {
				uint16_t dest_pixel = *dest2;
				uint16_t blue = Blend15bppComponent((source_pixel >> 10) & 0x1F,
					(dest_pixel >> 10) & 0x1F, blend_shift);
				uint16_t green = Blend15bppComponent((source_pixel >> 5) & 0x1F,
					(dest_pixel >> 5) & 0x1F, blend_shift);
				uint16_t red = Blend15bppComponent(source_pixel & 0x1F,
					dest_pixel & 0x1F, blend_shift);
				*dest2 = (source_pixel & 0x8000) | (blue << 10) |
					(green << 5) | red;
			}
			dest2++;

			inc_x += ratio_w;
			source2 += (inc_x >> 16);
			inc_x &= 0xFFFF;
		}

		dest2 += (320 - total_scaled_w);

		inc_y += ratio_h;
		source3 += width * (inc_y >> 16);
		source2 = source3;
		inc_y &= 0xFFFF;

		inc_x = 0;
	}
}

void DrawScaledJagobj_15bppBlend(jagobj_t* jo, int x, int y,
	fixed_t ratio_w, fixed_t ratio_h, unsigned blend_shift,
	boolean masked, pixel_t *fb)
{
	DrawScaledJagobj_15bppBlendClipped(jo, x, y, ratio_w, ratio_h,
		blend_shift, masked, 0, 0, 320, 204, fb);
}

void DrawScaledJagobj_15bppBlendWithOrigin(jagobj_t* jo, int x, int y,
	int origin_x, int origin_y, fixed_t ratio_w, fixed_t ratio_h,
	unsigned blend_shift, boolean masked, pixel_t *fb)
{
	x -= FixedMul(origin_x * FRACUNIT, ratio_w) >> 16;
	y -= FixedMul(origin_y * FRACUNIT, ratio_h) >> 16;
	DrawScaledJagobj_15bppBlend(jo, x, y, ratio_w, ratio_h,
		blend_shift, masked, fb);
}

void DrawScaledJagobj_15bppBlendWithOriginAndClipRect(jagobj_t* jo,
	int x, int y, int origin_x, int origin_y, fixed_t ratio_w,
	fixed_t ratio_h, unsigned blend_shift, boolean masked,
	int clip_x, int clip_y, int clip_width, int clip_height, pixel_t *fb)
{
	x -= FixedMul(origin_x * FRACUNIT, ratio_w) >> 16;
	y -= FixedMul(origin_y * FRACUNIT, ratio_h) >> 16;
	DrawScaledJagobj_15bppBlendClipped(jo, x, y, ratio_w, ratio_h,
		blend_shift, masked, clip_x, clip_y, clip_width, clip_height, fb);
}

//#define ROTATION_DEBUG
void DrawRotatedJagobj_15bpp(jagobj_t* jo, int dest_x, int dest_y, angle_t angle_deg,
							boolean center_origin, boolean masked, pixel_t *fb) {
	int width = jo->width;
	int height = jo->height;

#ifdef ROTATION_DEBUG
	width = 24;
	height = 32;
#endif

	pixel_t *src = (pixel_t *)jo->data;

    fixed_t sin_a;
    fixed_t cos_a;
    //fixed_t tan_a;

	if (angle_deg > (ANG270>>19)) {
		cos_a = finecosine((angle_t)(ANG180>>18)-angle_deg);
		sin_a = finesine((angle_t)(ANG180>>18)-angle_deg);
		//tan_a = finetangent((angle_t)(ANG180>>18)-angle_deg);
	}
	else if (angle_deg > (ANG180>>19)) {
		sin_a = finecosine((angle_t)(ANG270>>19)-angle_deg);
		cos_a = finesine((angle_t)(ANG270>>19)-angle_deg);
		//tan_a = finetangent(angle_deg-(angle_t)(ANG180>>19));
	}
	else if (angle_deg > (ANG90>>19)) {
		cos_a = finecosine((angle_t)(ANG180>>19)-angle_deg);
		sin_a = finesine((angle_t)(ANG180>>19)-angle_deg);
		//tan_a = finetangent(angle_deg);
	}
	else {
		cos_a = finecosine(angle_deg);
		sin_a = finesine(angle_deg);
		//tan_a = (65536 - finetangent(angle_deg)) + 65536;
	}

    const fixed_t x_center = (fixed_t)(width << 15);
    const fixed_t y_center = (fixed_t)(height << 15);

    const fixed_t adj_w = (width * cos_a);
    const fixed_t opp_w = (width * sin_a);
    const fixed_t adj_h = (height * cos_a);
    const fixed_t opp_h = (height * sin_a);

    const fixed_t canvas_width = (adj_w + opp_h);
    const fixed_t canvas_height = (adj_h + opp_w);

    const fixed_t canvas_x_center = (canvas_width >> 1);
    const fixed_t canvas_y_center = (canvas_height >> 1);

    const fixed_t opening_width = adj_w - opp_h;
    const fixed_t opening_height = adj_h - opp_w;

	const fixed_t horizontal_breakpoint = ((canvas_width - opening_width) >> 1);
    const fixed_t vertical_breakpoint = ((canvas_height - opening_height) >> 1);

	if (center_origin) {
		dest_x -= ((canvas_width >> 1) >> 16);
		dest_y -= ((canvas_height >> 1) >> 16);
	}
	else {
		if (angle_deg > (ANG270>>19)) {
			dest_x -= (horizontal_breakpoint >> 16);
		}
		else if (angle_deg > (ANG180>>19)) {
			dest_x -= (canvas_width >> 16);
			dest_y -= ((vertical_breakpoint + opening_height) >> 16);
		}
		else if (angle_deg > (ANG90>>19)) {
			dest_x -= ((horizontal_breakpoint + opening_width) >> 16);
			dest_y -= (canvas_height >> 16);
		}
		else {
			dest_y -= (vertical_breakpoint >> 16);
		}
	}

#ifdef ROTATION_DEBUG
	int *dram_debug = (int*)(I_FrameBuffer() + ((0x20000 - 512 - 4096) >> 1)); // Last 4KB of DRAM

	int first = 1;

	dram_debug[0x00] = width;
	dram_debug[0x01] = height;
	dram_debug[0x02] = angle_deg;

	dram_debug[0x04] = sin_a;
	dram_debug[0x05] = cos_a;
	//dram_debug[0x06] = tan_a;

	dram_debug[0x08] = x_center;
	dram_debug[0x09] = y_center;

	dram_debug[0x0C] = adj_w;
	dram_debug[0x0D] = opp_w;
	dram_debug[0x0E] = adj_h;
	dram_debug[0x0F] = opp_h;

	dram_debug[0x10] = canvas_width;
	dram_debug[0x11] = canvas_height;

	dram_debug[0x14] = canvas_x_center;
	dram_debug[0x15] = canvas_y_center;

	dram_debug[0x18] = opening_width;
	dram_debug[0x19] = opening_height;

	dram_debug[0x1C] = vertical_breakpoint;
#endif

	//const fixed_t tan_a_recip = FixedDiv(FRACUNIT, tan_a);
    for (int y = 0; y < (canvas_height>>16); y++) {
		int start_x;
		//int start_y;
		if ((y<<16) >= vertical_breakpoint) {
			start_x = (FixedMul(((y<<16) - vertical_breakpoint), sin_a) + (FRACUNIT>>1)) >> 16;
			//start_y = (FixedMul(((y<<16) - vertical_breakpoint), tan_a) + (FRACUNIT>>1)) >> 16;
		}
		else {
			start_x = (FixedMul((vertical_breakpoint - (y<<16)), cos_a) + (FRACUNIT>>1)) >> 16;
			//start_y = (FixedMul((vertical_breakpoint - (y<<16)), tan_a_recip) + (FRACUNIT>>1)) >> 16;
		}

		// When walking one coordinate, it affects the other coordinate. Calculate this bias here.
		fixed_t src_x_bias = FixedMul(((y<<16) - canvas_y_center), sin_a) - x_center;
		fixed_t src_y_bias = FixedMul(((y<<16) - canvas_y_center), cos_a) + y_center;

        for (int x = start_x; (x<<16) < canvas_width; x++) {
            fixed_t src_x = FixedMul(((x<<16) - canvas_x_center), cos_a) - src_x_bias; // + 0.5;
            fixed_t src_y = FixedMul(((x<<16) - canvas_x_center), sin_a) + src_y_bias; // 0+0.5; 90; 180+0.5; 270

#ifdef ROTATION_DEBUG
			if (first) {
				first = 0;
				dram_debug[0x20] = start_x;
				//dram_debug[0x21] = start_y;
				dram_debug[0x24] = src_x_bias;
				dram_debug[0x25] = src_y_bias;
				dram_debug[0x26] = src_x;
				dram_debug[0x27] = src_y;
				dram_debug[0x28] = x;
				dram_debug[0x29] = y;

				dram_debug[0x40] = x;
				dram_debug[0x41] = canvas_x_center;
				dram_debug[0x42] = cos_a;
				dram_debug[0x43] = src_x_bias;

				dram_debug[0x44] = (x << 16);
				dram_debug[0x45] = (x << 16) - canvas_x_center;
				dram_debug[0x46] = FixedMul(((x<<16) - canvas_x_center), cos_a);
				dram_debug[0x47] = FixedMul(((x<<16) - canvas_x_center), cos_a) - src_x_bias;

				dram_debug[0x50] = x;
				dram_debug[0x51] = canvas_x_center;
				dram_debug[0x52] = sin_a;
				dram_debug[0x53] = src_y_bias;

				dram_debug[0x54] = (x << 16);
				dram_debug[0x55] = (x << 16) - canvas_x_center;
				dram_debug[0x56] = FixedMul(((x<<16) - canvas_x_center), sin_a);
				dram_debug[0x57] = FixedMul(((x<<16) - canvas_x_center), sin_a) + src_y_bias;
			}
#endif

            int ix = (int)(src_x >> 16);
            int iy = (int)(src_y >> 16);

			if (ix < 0) {	//TODO: TESTING! REMOVE ME!
#ifdef ROTATION_DEBUG
				fb[((y + dest_y) * 320) + (x + dest_x)] = 0x801F; // fill with red
#endif
			}
            else if (ix >= 0 && ix < width && iy >= 0 && iy < height) {
				if (angle_deg > (ANG270>>19)) {
					int source_pixel = src[((height-1)-iy) * width + ix];
					//int source_pixel = 0x83E0;
					if (!masked || (source_pixel & 0x8000)) {
						fb[(((int)((canvas_height>>16)-y) + dest_y) * 320) + (x + dest_x)] = source_pixel;
					}
				}
				else if (angle_deg > (ANG180>>19)) {
					int source_pixel = src[((height-1)-iy) * width + ((width-1)-ix)];
					//int source_pixel = 0x83E0;
					if (!masked || (source_pixel & 0x8000)) {
						fb[((y + dest_y) * 320) + (x + dest_x)] = source_pixel;
					}
				}
				else if (angle_deg > (ANG90>>19)) {
					int source_pixel = src[iy * width + ((width-1)-ix)];
					//int source_pixel = 0x83E0;
					if (!masked || (source_pixel & 0x8000)) {
						fb[(((int)((canvas_height>>16)-y) + dest_y) * 320) + (x + dest_x)] = source_pixel;
					}
				}
				else {
					int source_pixel = src[iy * width + ix];
					//int source_pixel = 0x83E0;
					if (!masked || (source_pixel & 0x8000)) {
						fb[((y + dest_y) * 320) + (x + dest_x)] = source_pixel;
					}
				}
            }
#ifdef ROTATION_DEBUG
            else {	//TODO: TESTING! REMOVE ME!
                fb[((y + dest_y) * 320) + (x + dest_x)] = 0xFFFF; // fill with white
			}
#endif

#ifdef ROTATION_DEBUG
			//x--; //TODO: TESTING! REMOVE ME!
#endif
        }
#ifdef ROTATION_DEBUG
		//y--; //TODO: TESTING! REMOVE ME!
#endif
    }
}

void DrawMaskedGraphicLumpWithColormap(int lumpnum, int x, int y, int colormap)
{
	LZSTATE gfx_lz;
	uint8_t lz_buf[LZ_BUF_SIZE];
	byte* lump;

	lump = W_POINTLUMPNUM(lumpnum);
	if (!(lumpinfo[lumpnum].name[0] & 0x80))
	{
		// uncompressed
		DrawMaskedGraphic3(lump, x, y, 0, colormap);
		return;
	}

	LzSetup(&gfx_lz, lump, lz_buf, LZ_BUF_SIZE);
	if (LzReadPartial(&gfx_lz, 16) != 16)
		return;

	DrawMaskedGraphic3((byte *)gfx_lz.output, x, y, 0, colormap);
}

void DrawMaskedGraphicLump(int lumpnum, int x, int y) {
	DrawMaskedGraphicLumpWithColormap(lumpnum, x, y, 0);
}

void DrawMaskedGraphicWithColormap(byte *data, int x, int y, int colormap) {
	DrawMaskedGraphic3(data, x, y, 0, colormap);
}

void DrawMaskedGraphic(byte *data, int x, int y) {
	DrawMaskedGraphic3(data, x, y, 0, 0);
}

void DrawMaskedGraphic2(byte *data, int x, int y, int src_y) {
	DrawMaskedGraphic3(data, x, y, src_y, 0);
}

void DrawMaskedGraphic3(byte *data, int x, int y, int src_y, int colormap)
{
	pixel_t *dest = I_OverwriteBuffer() + y * 160 + (x>>1);

	pixel_t *pixels = (pixel_t *)data;
	uint16_t count_word = *pixels++;

	if (src_y > 0) {
		pixel_t *target_dest = dest + (src_y * 160);
		while (target_dest > dest) {
			// Continue reading data until the src_y position is found.
			dest += (count_word >> 8);
			uint8_t draw_count = count_word;
			dest += draw_count;
			pixels += draw_count;
			count_word = *pixels++;
		}
	}

	while (count_word == 0xFF00) {
		// Continue reading until the first non-transparent pixels are detected.
		dest += (count_word >> 8);
		count_word = *pixels++;
	}

	if (colormap > 0)
	{
		//TODO: This block for using a colormap when drawing could be optimized slightly.
		int16_t *dc_colormap = (int16_t*)dc_colormaps + colormap;
		byte *dest_bytes = (byte *)dest;
		byte *src_bytes = (byte *)pixels;
		do {
			// Draw the graphic to the frame buffer.
			dest_bytes += (count_word >> 8) << 1;
			uint8_t draw_count = count_word << 1;
			int n = (draw_count + 3) >> 2;
			switch (draw_count & 3)
			{
			case 0: do { *dest_bytes++ = dc_colormap[*src_bytes++];
			case 3:      *dest_bytes++ = dc_colormap[*src_bytes++];
			case 2:      *dest_bytes++ = dc_colormap[*src_bytes++];
			case 1:      *dest_bytes++ = dc_colormap[*src_bytes++];
			} while (--n > 0);
			}

			count_word = *src_bytes++;
			count_word <<= 8;
			count_word |= *src_bytes++;
		} while (count_word > 255);
	}
	else
	{
		do {
			// Draw the graphic to the frame buffer.
			dest += (count_word >> 8);
			uint8_t draw_count = count_word;
			int n = (draw_count + 3) >> 2;
			switch (draw_count & 3)
			{
			case 0: do { *dest++ = *pixels++;
			case 3:      *dest++ = *pixels++;
			case 2:      *dest++ = *pixels++;
			case 1:      *dest++ = *pixels++;
			} while (--n > 0);
			}

			count_word = *pixels++;
		} while (count_word > 255);
	}
}

void DrawJagobj3(jagobj_t* jo, int x, int y, 
	int src_x, int src_y, int src_w, int src_h,
	const int canvas_width, pixel_t *fb)
{
	int		srcx, srcy;
	int		width, height, depth, flags, index, hw;
	int		rowsize, inc;
	byte	*dest, *source;

	rowsize = BIGSHORT(jo->width);
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);
	depth = BIGSHORT(jo->depth);
	flags = BIGSHORT(jo->flags);
	index = BIGSHORT(jo->index);

	if (src_w > 0)
		width = src_w;
	else if (src_w < 0)
		width += src_w;

	if (src_h > 0)
		height = src_h;
	else if (src_h < 0)
		height += src_h;

	srcx = 0;
	srcy = 0;

	if (x < 0)
	{
		width += x;
		srcx = -x;
		x = 0;
	}
	srcx += src_x;

	if (y < 0)
	{
		srcy = -y;
		height += y;
		y = 0;
	}
	srcy += src_y;

	if (x + width > canvas_width)
		width = canvas_width - x;
	if (y + height > mars_framebuffer_height)
		height = mars_framebuffer_height - y;
	inc = rowsize - width;

	if (width < 1 || height < 1)
		return;

	hw = width >> 1;

	if (depth == 2)
	{
		inc >>= 1;
		srcx >>= 1;
		rowsize >>= 1;
		index = (index << 1) + (flags & 2 ? 1 : 0);
	}

	dest = (byte*)fb + y * canvas_width + x;
	source = jo->data + srcx + srcy * rowsize;

	if (depth == 2)
	{
		if (((intptr_t)dest & 1) == 0 && hw >= 1)
		{
			pixel_t* dest2 = (pixel_t *)dest, *source2 = (pixel_t*)source;
			index = ((unsigned)index << 8) | index;
			int canvas_inc = (canvas_width >> 1) - hw;

			inc >>= 1;
			for (; height; height--)
			{
				int n = (hw + 3) >> 2;
				switch (hw & 3)
				{
				case 0: do { *dest2++ = index + (((((*source2 >> 12)      ) << 8) | ((*source2 >> 8) & 0xF)) << 1);
				case 3:      *dest2++ = index + (((((*source2 >>  4) & 0xF) << 8) | ((*source2 >> 0) & 0xF)) << 1), source2++;
				case 2:      *dest2++ = index + (((((*source2 >> 12)      ) << 8) | ((*source2 >> 8) & 0xF)) << 1);
				case 1:      *dest2++ = index + (((((*source2 >>  4) & 0xF) << 8) | ((*source2 >> 0) & 0xF)) << 1), source2++;
				} while (--n > 0);
				}
				source2 += inc;
				dest2 += canvas_inc;
			}

			return;
		}

		for (; height; height--)
		{
			int n = (width + 3) >> 2;
			switch (width & 3)
			{
			case 0: do { *dest++ = index + (((*source >> 4) & 0xF) << 1);
			case 3:      *dest++ = index + (((*source >> 0) & 0xF) << 1), source++;
			case 2:      *dest++ = index + (((*source >> 4) & 0xF) << 1);
			case 1:      *dest++ = index + (((*source >> 0) & 0xF) << 1), source++;
			} while (--n > 0);
			}
			source += inc;
			dest += canvas_width - width;
		}
		return;
	}

	if ((x & 1) == 0 && (width & 1) == 0 && (rowsize & 1) == 0)
	{
		pixel_t* dest2 = (pixel_t*)dest, * source2 = (pixel_t*)source;
		int canvas_inc = (canvas_width >> 1) - hw;

		inc >>= 1;
		for (; height; height--)
		{
			int n = (hw + 3) >> 2;
			switch (hw & 3)
			{
			case 0: do { *dest2++ = *source2++;
			case 3:      *dest2++ = *source2++;
			case 2:      *dest2++ = *source2++;
			case 1:      *dest2++ = *source2++;
			} while (--n > 0);
			}
			source2 += inc;
			dest2 += canvas_inc;
		}

		return;
	}

	for (; height; height--)
	{
		int n = (width + 3) >> 2;
		switch (width & 3)
		{
		case 0: do { *dest++ = *source++;
		case 3:      *dest++ = *source++;
		case 2:      *dest++ = *source++;
		case 1:      *dest++ = *source++;
		} while (--n > 0);
		}
		source += rowsize - width;
		dest += canvas_width - width;
	}
}

void DrawJagobj(jagobj_t* jo, int x, int y)
{
	DrawJagobj3(jo, x, y, 0, 0, 0, 0, 320, I_OverwriteBuffer());
}

void DrawJagobj2(jagobj_t* jo, int x, int y, int canvas_width)
{
	DrawJagobj3(jo, x, y, 0, 0, 0, 0, canvas_width, I_OverwriteBuffer());
}

void DrawJagobj3_15bpp(jagobj_t* jo, int x, int y, 
	int src_x, int src_y, int src_w, int src_h,
	const int canvas_width, boolean masked, pixel_t *fb)
{
	int		srcx, srcy;
	int		width, height, depth, flags, index;
	int		total_w, total_h;
	int		rowsize, inc;
	uint16_t	*dest, *source;

	rowsize = BIGSHORT(jo->width);
	width = BIGSHORT(jo->width);
	height = BIGSHORT(jo->height);
	depth = BIGSHORT(jo->depth);
	flags = BIGSHORT(jo->flags);
	index = BIGSHORT(jo->index);

	if (src_w > 0)
		width = src_w;
	else if (src_w < 0)
		width += src_w;

	if (src_h > 0)
		height = src_h;
	else if (src_h < 0)
		height += src_h;

	srcx = 0;
	srcy = 0;

	total_w = width;
	total_h = height;

	if (x < 0)
	{
		total_w += x;
		srcx = -x;
		x = 0;
	}
	srcx += src_x;

	if (y < 0)
	{
		srcy = -y;
		total_h += y;
		y = 0;
	}
	srcy += src_y;

	if (x + total_w > canvas_width)
		total_w = canvas_width - x;
	if (y + total_h > 204)
		total_h = 204 - y;
	inc = rowsize - total_w;

	if (total_w <= 0 || total_h <= 0) {
		return;
	}

//	hw = width >> 1;

	if (depth == 2)
	{
		inc >>= 1;
		srcx >>= 1;
		rowsize >>= 1;
		index = (index << 1) + (flags & 2 ? 1 : 0);
	}

	dest = (uint16_t*)((byte*)fb + ((y * canvas_width + x) << 1));
	source = (uint16_t*)(jo->data + ((srcx + srcy * rowsize) << 1));

	//if ((x & 1) == 0 && (width & 1) == 0 && (rowsize & 1) == 0)
	{
		pixel_t* dest2 = (pixel_t*)dest, * source2 = (pixel_t*)source;
		int canvas_inc = (canvas_width - total_w); //((canvas_width >> 1) - hw) << 1;

		if (masked) {
			for (; total_h; total_h--)
			{
				int n = ((total_w + 3) >> 2);
				switch (total_w & 3)
				{
				case 0: do {
					if (*source2 & 0x8000) {
						*dest2 = *source2;
					}
					dest2++;
					source2++;
				case 3:
					if (*source2 & 0x8000) {
						*dest2 = *source2;
					}
					dest2++;
					source2++;
				case 2:
					if (*source2 & 0x8000) {
						*dest2 = *source2;
					}
					dest2++;
					source2++;
				case 1:
					if (*source2 & 0x8000) {
						*dest2 = *source2;
					}
					dest2++;
					source2++;
				} while (--n > 0);
				}
				source2 += inc;
				dest2 += canvas_inc;
			}
		}
		else {
			for (; total_h; total_h--)
			{
				int n = ((total_w + 3) >> 2);
				switch (total_w & 3)
				{
				case 0: do { *dest2++ = *source2++;
				case 3:      *dest2++ = *source2++;
				case 2:      *dest2++ = *source2++;
				case 1:      *dest2++ = *source2++;
				} while (--n > 0);
				}
				source2 += inc;
				dest2 += canvas_inc;
			}
		}
	}
}

void DrawFillRect(int x, int y, int w, int h, int c)
{
	// Note: This function does not correctly handle odd widths.

	int i;

	if (x + w > 320)
		w = 320 - x;
	if (y + h > mars_framebuffer_height)
		h = mars_framebuffer_height - y;

	c = (c << 8) | c;
	int hw = w >> 1;

	pixel_t* dest = I_FrameBuffer() + y * 160 + (x>>1);
	for (i = 0; i < h; i++)
	{
		int n = (hw + 3) >> 2;
		pixel_t* dest2 = dest;

		switch (hw & 3)
		{
		case 0: do { *dest2++ = c;
		case 3:      *dest2++ = c;
		case 2:      *dest2++ = c;
		case 1:      *dest2++ = c;
		} while (--n > 0);
		}

		dest += 160;
	}
}


void DrawFillRect_15bpp(int x, int y, int w, int h, pixel_t c)
{
	int i;

	if (x + w > 320)
		w = 320 - x;
	if (y + h > mars_framebuffer_height)
		h = mars_framebuffer_height - y;

	int hw = w;

	pixel_t* dest = I_FrameBuffer() + y * 320 + x;
	for (i = 0; i < h; i++)
	{
		int n = (hw + 3) >> 2;
		pixel_t* dest2 = dest;

		switch (hw & 3)
		{
		case 0: do { *dest2++ = c;
		case 3:      *dest2++ = c;
		case 2:      *dest2++ = c;
		case 1:      *dest2++ = c;
		} while (--n > 0);
		}

		dest += 320;
	}
}


void DrawLine(int x, int y, int length, int c, boolean vertical)
{
	// Note: If drawing horizontal lines, this function does not correctly handle odd widths.

	if (vertical) {
		if (y + length > mars_framebuffer_height) {
			length = mars_framebuffer_height - y;
		}

		if (!(x & 1)) {
			// Offset is even.
			c <<= 8;
		}

		pixel_t* dest = I_OverwriteBuffer() + y * 160 + (x>>1);
		for (int i = 0; i < length; i++) {
			*dest = c;
			dest += 160;
		}
	}
	else { // horizontal
		if (x + length > 320) {
			length = 320 - x;
		}

		int hw = length >> 1;

		c = (c << 8) | c;

		pixel_t* dest = I_FrameBuffer() + y * 160 + (x>>1);

		int n = (hw + 3) >> 2;

		switch (hw & 3)
		{
			case 0: do { *dest++ = c;
			case 3:      *dest++ = c;
			case 2:      *dest++ = c;
			case 1:      *dest++ = c;
			} while (--n > 0);
		}
	}
}

const int8_t water_filter[128] =
{
	 0,  0,  0,  0,  0,  1,  1,  1,  1,  1,  2,  2,  2,  2,  2,  2,
	 2,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,
	 3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  3,  2,  2,
	 2,  2,  2,  2,  2,  1,  1,  1,  1,  1,  0,  0,  0,  0,  0,  0,
	-1, -1, -1, -1, -1, -2, -2, -2, -2, -2, -3, -3, -3, -3, -3, -3,
	-3, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4,
	-4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -3, -3,
	-3, -3, -3, -3, -3, -2, -2, -2, -2, -2, -1, -1, -1, -1, -1, -1,
};

void ApplyHorizontalDistortionFilter(int filter_offset)
{
	uint16_t *lines = Mars_FrameBufferLines();
	int screen_shift = ((~h40_sky) & h32_adjust);
	short pixel_offset = (512/2) + screen_shift;

	int viewportTop = (224 - viewportHeight) >> 1;
	int viewportBottom = 224 - viewportTop;

	for (int i=0; i < 7; i++) {
		distortion_line_bit_shift[i] = 0;
	}

	for (int i=0; i < 224; i++) {
		signed char line_shift_value;

		distortion_line_bit_shift[i>>5] <<= 1;

		if (i >= viewportTop && i < viewportBottom) {
			// Only shift lines within the viewport.
			line_shift_value = water_filter[(filter_offset + i) & 127];
			distortion_line_bit_shift[i>>5] |= (water_filter[(filter_offset + i - 3) & 127] & 1);
			//DLG: Why doesn't 'shift_value' work correctly with HINT pixel shifts?

			lines[i] = pixel_offset + (line_shift_value >> 1);
			pixel_offset += (320/2);
		}
		else {
			distortion_line_bit_shift[i>>5] |= screen_shift;
		}
	}

	effects_flags |= EFFECTS_DISTORTION_ENABLED;
}

void RemoveDistortionFilters()
{
	effects_flags &= (~EFFECTS_DISTORTION_ENABLED);

	uint16_t *lines = Mars_FrameBufferLines();
	int screen_shift = ((~h40_sky) & h32_adjust);
	short pixel_offset = (512/2) + screen_shift;

	int viewportTop = (224 - viewportHeight) >> 1;
	int viewportBottom = 224 - viewportTop;

	int thru_line = h40_sky ? 242 : 244;

	if (IsLevel()) {
		// Set line offsets for borders
		for (int i=0; i < viewportTop-1; i++) {
			// Plus 1 word for H32 due to issue caused by the screen shift register.
			//lines[i] = ((512 + (320 * (viewportHeight+1))) / 2) + screen_shift;	// Thru
			lines[i] = thru_line;
		}

		// Minus 1 word for H32 due to issue caused by the screen shift register.
		lines[viewportTop-1] = ((512 + (320 * viewportHeight)) / 2) - screen_shift;	// Black
		//lines[viewportTop-1] = 240;

		for (int i=viewportTop; i < viewportBottom; i++) {
			lines[i] = pixel_offset;
			pixel_offset += (320/2);
		}

		// Minus 1 word for H32 due to issue caused by the screen shift register.
		lines[viewportBottom] = ((512 + (320 * viewportHeight)) / 2) - screen_shift;	// Black
		//lines[viewportBottom] = 240;

		for (int i=viewportBottom+1; i < 224; i++) {
			// Plus 1 word for H32 due to issue caused by the screen shift register.
			//lines[i] = ((512 + (320 * (viewportHeight+1))) / 2) + screen_shift;	// Thru
			lines[i] = thru_line;
		}

		pixel_t *end_of_viewport = lines + ((512 + (320*viewportHeight)) / 2);
		for (int i=0; i < (320/2); i++) {
			*end_of_viewport++ = 0x1F1F;	// Black line
		}
	}
	else {
		for (int i=0; i < 224; i++) {
			lines[i] = pixel_offset;
			pixel_offset += (320/2);
		}
	}

	MARS_VDP_SCRSHFT = screen_shift;
}
