/*
** HAL video on SDL3.
**
** There are three ways to get the 8-bit frame buffer into the window:
**
** renderer  The frame is expanded to 32 bits into a texture, and the renderer
**           scales it to the window. The default.
** surface   The frame is copied into the surface of the window, in the format
**           of the window. On a display with 256 colours the pixels are copied
**           as they are and the palette goes into the colour map of the window.
**           It is the default on displays with 256 colours.
** gl        OpenGL in colour index mode, on X11 displays that have it, see
**           sdl3_x11gl.h. Only for IRIX, where the faster one of this and
**           "surface" is the default.
**
** The environment variable HAL_VIDEO=renderer|surface|gl selects one of them.
** The last two draw only the parts of the picture that have changed.
**
** HAL_FULLSCREEN selects the whole display instead of a window:
**
** 1         in the resolution of the desktop. The picture is as large as a
**           whole number of display pixels for each of its own allows, with black
**           around it. For displays that a window with the wanted scale and its
**           frame do not fit on, like 1280x1024 and -SCALE2.
** 640x480   or another size: in that resolution, or the nearest one that the
**           display has. Fewer pixels are faster to draw.
**
** HAL_CURSOR=system|game selects who draws the mouse pointer: the window system
** (the default), or this file, into the picture. The second is for systems
** whose pointers have only two colours, like X11 without the Xcursor library.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/video.h"
#include "../common/cursors.h"
#include "../common/rects.h"
#include "sdl3_internal.h"
#ifdef HAL_X11GL
#include "sdl3_x11gl.h"
#endif

/* The most rectangles that are drawn one by one. */
#define MAX_RECTS 512

static SDL_Window *Window;
static uint8_t *Pixels;
static int Width, Height;
static int Fullscreen;
static SDL_Color Palette[256];
static uint32_t Rgb[256];			/* the palette as 0xRRGGBB */
static uint32_t Colors[256];		/* the palette as pixels of the window surface */
static int ColorsStale;				/* the palette has changed since the last picture */

/* Renderer */
static SDL_Renderer *Renderer;
static SDL_Texture *Texture;
static SDL_Texture *PointerTexture;
static int PointerTextureStale;

/* Surface and OpenGL */
static int UseSurface;				/* one of these two */
#ifdef HAL_X11GL
static int UseGl;					/* this one is OpenGL */
static int ChooseGl;				/* measure which one is faster */
#endif
static int ViewScale = 2;			/* half pixels of the window for one pixel of the frame buffer */
static int ViewX, ViewY;			/* where the picture starts in the window */
static int VisibleWidth, VisibleHeight;	/* the part of the frame buffer that fits into the window */
static int ViewWidth, ViewHeight;	/* the size of the window the above was calculated for */
static SDL_PixelFormat TargetFormat;
static void *TargetPixels;

/* Browsers ignore larger cursors, display hardware cannot draw them. */
#ifdef __EMSCRIPTEN__
#define CURSOR_SCREEN_MAX 128
#else
#define CURSOR_SCREEN_MAX 256
#endif
static CursorImage Image;			/* what the game wants */
static int CursorVisible = 1;
static int CursorStale;				/* Cursor may be the wrong one for the image, the palette or the scale */
static SDL_Cursor *Cursor;

/* The pointer that this file draws */
static int OwnPointer;
static int PointerX, PointerY;		/* in the frame buffer */
static int PointerInside;			/* the mouse is over the window */
static int PointerDirty;			/* it has to be drawn again */
static HalRect PointerDrawn;		/* the part of the frame buffer that it covers in the window */

const char *hal_last_error(void)
{
	return SDL_GetError();
}

void hal_show_error(const char *title, const char *text)
{
	bool grabbed = Window && SDL_GetWindowMouseGrab(Window);

	fprintf(stderr, "%s: %s\n", title, text);
	/* Some window managers leave the focus and with it the mouse to the window of the game. */
	if (grabbed) {
		SDL_SetWindowMouseGrab(Window, false);
	}
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, Window);
	if (grabbed) {
		SDL_SetWindowMouseGrab(Window, true);
	}
}

static int Setting_Is(const char *name, const char *value)
{
	const char *text = SDL_getenv(name);

	return text && SDL_strcasecmp(text, value) == 0;
}

static int Want_Surface(void)
{
	if (Setting_Is("HAL_VIDEO", "surface") || Setting_Is("HAL_VIDEO", "gl")) {
		return 1;
	}
	if (Setting_Is("HAL_VIDEO", "renderer")) {
		return 0;
	}
#ifdef __sgi
	return 1;
#else
	/* On a display with 256 colours the renderer would reduce the picture to a fixed palette. */
	return SDL_ISPIXELFORMAT_INDEXED(SDL_GetWindowPixelFormat(Window));
#endif
}

/*
** The largest scale up to the given one with which the window and its frame fit
** on the display. The scales are in half pixels; one and a half is the only one
** that is not whole, and the renderer does not have it.
*/
static int Fitting_Scale(int scale, const SDL_Rect *area, int frame_width, int frame_height, int with_half)
{
	while (scale > 2 && (Width * scale / 2 + frame_width > area->w || Height * scale / 2 + frame_height > area->h)) {
		scale -= scale == 4 && with_half ? 1 : 2;
		scale = SDL_max(scale, 2);
	}
	return scale;
}

/*
** The size of the window frame is known only after the window was displayed.
** wanted is the scale that the user wants, created the one that the window has.
*/
static void Fit_Frame(int wanted, int created)
{
	SDL_Rect area;
	int top = 0, left = 0, bottom = 0, right = 0;
	SDL_DisplayID display = SDL_GetDisplayForWindow(Window);
	int width = 0, height = 0;
	int fitting;

	if (wanted <= 2 || !display || !SDL_GetDisplayUsableBounds(display, &area)) {
		return;
	}
	/* Wait for what the window manager has made of the window. */
	SDL_SyncWindow(Window);
	SDL_PumpEvents();
	SDL_GetWindowBordersSize(Window, &top, &left, &bottom, &right);
	SDL_GetWindowSize(Window, &width, &height);

	fitting = Fitting_Scale(wanted, &area, left + right, top + bottom, UseSurface);
	/*
	** Not every window manager tells the size of its frame (4Dwm of IRIX does
	** not), but it has made the window smaller if it did not fit.
	*/
	if (width < Width * created / 2 || height < Height * created / 2) {
		area.w = SDL_max(width, Width);
		area.h = SDL_max(height, Height);
		fitting = Fitting_Scale(fitting, &area, 0, 0, UseSurface);
		SDL_GetDisplayUsableBounds(display, &area);
	}
	if (width != Width * fitting / 2 || height != Height * fitting / 2) {
		SDL_SetWindowSize(Window, Width * fitting / 2, Height * fitting / 2);
	}
	SDL_SetWindowPosition(Window,
		area.x + left + (area.w - left - right - Width * fitting / 2) / 2,
		area.y + top + (area.h - top - bottom - Height * fitting / 2) / 2);
	if (fitting != wanted) {
		fprintf(stderr, "Scale %d does not fit on the display, using %s\n", wanted / 2,
			fitting == 3 ? "1.5" : fitting == 2 ? "1" : "a smaller one");
	}
}

/* ------------------------------------------------------------------------ */
/* The pointer of the window system */

/* How many units of the window one pixel of the frame buffer takes. */
static int Picture_Scale(void)
{
	int output_width = 0, output_height = 0, window_width = 0, window_height = 0, scale;

	if (!Window) {
		return 1;
	}
	if (Renderer) {
		if (!SDL_GetRenderOutputSize(Renderer, &output_width, &output_height) || output_width <= 0) {
			return 1;
		}
		scale = SDL_min(output_width / Width, output_height / Height);
	} else {
		if (!SDL_GetWindowSizeInPixels(Window, &output_width, &output_height) || output_width <= 0) {
			return 1;
		}
		scale = ViewScale / 2;
	}

	/* The size of a cursor is in units of the window, which can be more than one pixel. */
	SDL_GetWindowSize(Window, &window_width, &window_height);
	scale = scale * window_width / output_width;

	return SDL_max(scale, 1);
}

/* The system draws the cursor, so it does not get larger with the picture. */
static int Cursor_Scale(void)
{
	int limit = CURSOR_SCREEN_MAX / SDL_max(Image.width, Image.height);

	return SDL_min(Picture_Scale(), limit);
}

static SDL_Cursor *Make_Cursor(int scale)
{
	SDL_Surface *surface;
	SDL_Cursor *cursor;
	int x, y;

	surface = SDL_CreateSurface(Image.width * scale, Image.height * scale, SDL_PIXELFORMAT_ARGB8888);
	if (!surface) {
		return NULL;
	}
	for (y = 0; y < surface->h; y++) {
		uint32_t *line = (uint32_t *)((uint8_t *)surface->pixels + y * surface->pitch);
		for (x = 0; x < surface->w; x++) {
			int color = Image.pixels[y / scale * Image.width + x / scale];
			line[x] = color ? 0xff000000u | Rgb[color] : 0;
		}
	}
	cursor = SDL_CreateColorCursor(surface, Image.hot_x * scale, Image.hot_y * scale);
	SDL_DestroySurface(surface);
	return cursor;
}

static void Destroy_Cursor(void *cursor)
{
	SDL_DestroyCursor((SDL_Cursor *)cursor);
}

/*
** Give the pointer to the window system, once for each picture, as the game may
** change it several times until then.
*/
static void Update_Cursor(void)
{
	CursorEntry *entry;

	if (!CursorStale || !CursorVisible || OwnPointer || !Image.width || !Window) {
		return;
	}
	CursorStale = 0;
	entry = hal_cursor_find(&Image, Cursor_Scale(), Rgb, Destroy_Cursor);
	if (!entry->cursor) {
		entry->cursor = Make_Cursor(entry->scale);
	}
	if (entry->cursor && entry->cursor != Cursor) {
		Cursor = (SDL_Cursor *)entry->cursor;
		SDL_SetCursor(Cursor);
	}
}

/* ------------------------------------------------------------------------ */
/* Renderer */

static int Open_Renderer(void)
{
	Renderer = SDL_CreateRenderer(Window, NULL);
	if (!Renderer) {
		return 0;
	}
	SDL_SetRenderVSync(Renderer, 1);
	SDL_SetRenderLogicalPresentation(Renderer, Width, Height, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
	SDL_SetRenderDrawColor(Renderer, 0, 0, 0, 255);

	Texture = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, Width, Height);
	if (!Texture) {
		return 0;
	}
	SDL_SetTextureScaleMode(Texture, SDL_SCALEMODE_NEAREST);

	if (OwnPointer) {
		PointerTexture = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, CURSOR_MAX, CURSOR_MAX);
		if (PointerTexture) {
			SDL_SetTextureScaleMode(PointerTexture, SDL_SCALEMODE_NEAREST);
			SDL_SetTextureBlendMode(PointerTexture, SDL_BLENDMODE_BLEND);
			PointerTextureStale = 1;
		}
	}
	return 1;
}

static void Upload(const HalRect *rect)
{
	SDL_Rect area;
	void *target;
	int pitch, x, y;

	area.x = rect->x;
	area.y = rect->y;
	area.w = rect->w;
	area.h = rect->h;
	if (!SDL_LockTexture(Texture, &area, &target, &pitch)) {
		return;
	}
	for (y = 0; y < area.h; y++) {
		const uint8_t *source = Pixels + (area.y + y) * Width + area.x;
		uint32_t *line = (uint32_t *)((uint8_t *)target + y * pitch);
		for (x = 0; x < area.w; x++) {
			line[x] = Rgb[source[x]];
		}
	}
	SDL_UnlockTexture(Texture);
}

static int Pointer_Shown(void)
{
	return OwnPointer && CursorVisible && PointerInside && Image.width > 0;
}

static void Render_Pointer(void)
{
	SDL_FRect from, to;

	if (!PointerTexture || !Pointer_Shown()) {
		return;
	}
	if (PointerTextureStale) {
		static uint32_t image[CURSOR_MAX * CURSOR_MAX];
		SDL_Rect area;
		int i;

		for (i = 0; i < Image.width * Image.height; i++) {
			int color = Image.pixels[i];
			image[i] = color ? 0xff000000u | Rgb[color] : 0;
		}
		area.x = 0;
		area.y = 0;
		area.w = Image.width;
		area.h = Image.height;
		SDL_UpdateTexture(PointerTexture, &area, image, Image.width * (int)sizeof(uint32_t));
		PointerTextureStale = 0;
	}
	from.x = 0;
	from.y = 0;
	from.w = (float)Image.width;
	from.h = (float)Image.height;
	to.x = (float)(PointerX - Image.hot_x);
	to.y = (float)(PointerY - Image.hot_y);
	to.w = from.w;
	to.h = from.h;
	SDL_RenderTexture(Renderer, PointerTexture, &from, &to);
}

static void Present_Renderer(const HalRect *changed, int count)
{
	int i;

	for (i = 0; i < count; i++) {
		Upload(&changed[i]);
	}
	ColorsStale = 0;
	SDL_RenderClear(Renderer);
	SDL_RenderTexture(Renderer, Texture, NULL, NULL);
	Render_Pointer();
	SDL_RenderPresent(Renderer);
	PointerDirty = 0;
}

/* ------------------------------------------------------------------------ */
/* Surface and OpenGL */

/* The position in the window, relative to the picture. */
static int View(int position)
{
	return position * ViewScale / 2;
}

/*
** The picture is as large as fits into the window. Besides whole numbers one and
** a half is possible: every second line and column is there twice.
*/
static void Set_View(int width, int height)
{
	int scale = SDL_min(width / Width, height / Height) * 2;

	if (scale <= 2) {
		scale = width * 2 >= Width * 3 && height * 2 >= Height * 3 ? 3 : 2;
	}
	ViewWidth = width;
	ViewHeight = height;
	ViewScale = scale;
	ViewX = SDL_max((width - View(Width)) / 2, 0);
	ViewY = SDL_max((height - View(Height)) / 2, 0);
	VisibleWidth = SDL_min(Width, (width - ViewX) * 2 / scale & ~1);
	VisibleHeight = SDL_min(Height, (height - ViewY) * 2 / scale & ~1);
}

/* The four areas around the picture. */
static void Get_Borders(SDL_Rect borders[4])
{
	int right = ViewX + View(VisibleWidth);
	int bottom = ViewY + View(VisibleHeight);
	int i;

	for (i = 0; i < 4; i++) {
		borders[i].x = 0;
		borders[i].y = ViewY;
		borders[i].w = ViewWidth;
		borders[i].h = bottom - ViewY;
	}
	borders[0].y = 0;
	borders[0].h = ViewY;
	borders[1].y = bottom;
	borders[1].h = ViewHeight - bottom;
	borders[2].w = ViewX;
	borders[3].x = right;
	borders[3].w = ViewWidth - right;
}

static int Has_Borders(void)
{
	return View(VisibleWidth) != ViewWidth || View(VisibleHeight) != ViewHeight;
}

/* The surface of the window */

static int Usable_Format(SDL_PixelFormat format)
{
	int bytes = SDL_BYTESPERPIXEL(format);

	if (SDL_ISPIXELFORMAT_INDEXED(format)) {
		return format == SDL_PIXELFORMAT_INDEX8;
	}
	return bytes == 2 || bytes == 4;
}

static int Open_Surface(void)
{
	SDL_Surface *target = SDL_GetWindowSurface(Window);

	if (!target || !Usable_Format(target->format)) {
		SDL_DestroyWindowSurface(Window);
		return 0;
	}
	return 1;
}

static void Map_Colors(SDL_Surface *target)
{
	int i;

	if (target->format == SDL_PIXELFORMAT_INDEX8) {
		/* The video driver puts the palette of the window surface into the colour map. */
		SDL_Palette *palette = SDL_GetSurfacePalette(target);

		if (!palette) {
			palette = SDL_CreateSurfacePalette(target);
		}
		if (palette) {
			SDL_SetPaletteColors(palette, Palette, 0, 256);
		}
		for (i = 0; i < 256; i++) {
			Colors[i] = (uint32_t)i;
		}
	} else {
		for (i = 0; i < 256; i++) {
			Colors[i] = SDL_MapSurfaceRGB(target, Palette[i].r, Palette[i].g, Palette[i].b);
		}
	}
}

/*
** The surface of the window. *everything is set if all of the picture has to be
** drawn again. A new size of the window makes a new surface.
*/
static SDL_Surface *Target(int *everything)
{
	SDL_Surface *target = SDL_GetWindowSurface(Window);
	int fresh;

	*everything = 0;
	if (!target || !Usable_Format(target->format)) {
		return NULL;
	}
	fresh = target->w != ViewWidth || target->h != ViewHeight || target->format != TargetFormat || target->pixels != TargetPixels;
	if (fresh) {
		TargetFormat = target->format;
		TargetPixels = target->pixels;
		Set_View(target->w, target->h);
	}
	if (fresh || ColorsStale) {
		Map_Colors(target);
		if (Has_Borders()) {
			SDL_Rect borders[4];

			Get_Borders(borders);
			SDL_FillSurfaceRects(target, borders, 4, SDL_MapSurfaceRGB(target, 0, 0, 0));
			*everything = 1;
		}
		if (fresh || target->format != SDL_PIXELFORMAT_INDEX8) {
			*everything = 1;
		}
	}
	return target;
}

/* The same line with each pixel twice. */
static void Double_Row(uint8_t *out, const uint8_t *in, int count)
{
	int x = 0;

	/* Stores of 64 bits take the same time as those of a byte. */
	if (!(((uintptr_t)in & 3) | ((uintptr_t)out & 7))) {
		const uint32_t *from = (const uint32_t *)in;
		uint64_t *to = (uint64_t *)out;

		for (; x + 4 <= count; x += 4) {
			uint64_t pixels = *from++;

			pixels = (pixels | pixels << 16) & 0x0000ffff0000ffffULL;
			pixels = (pixels | pixels << 8) & 0x00ff00ff00ff00ffULL;
			*to++ = pixels | pixels << 8;
		}
	}
	for (; x < count; x++) {
		out[x * 2] = out[x * 2 + 1] = in[x];
	}
}

/* The same line with every second pixel twice. */
static void Expand_Row_Half(uint8_t *out, const uint8_t *in, int count)
{
	int x = 0;

#if HAL_BIG_ENDIAN
	if (!(((uintptr_t)in | (uintptr_t)out) & 3)) {
		const uint32_t *from = (const uint32_t *)in;
		uint32_t *to = (uint32_t *)out;

		/* abcd efgh -> abbc ddef fghh */
		for (; x + 8 <= count; x += 8, from += 2, to += 3) {
			uint32_t left = from[0], right = from[1];

			to[0] = (left & 0xffff0000) | (left >> 8 & 0xffff);
			to[1] = left << 24 | (left << 16 & 0xff0000) | right >> 16;
			to[2] = (right << 8 & 0xffffff00) | (right & 0xff);
		}
		out = (uint8_t *)to;
	}
#endif
	for (; x + 1 < count; x += 2, out += 3) {
		uint8_t left = in[x], right = in[x + 1];

		out[0] = left;
		out[1] = right;
		out[2] = right;
	}
}

/* Write count pixels of the frame buffer, scale half pixels wide. */
static void Expand_Row(uint8_t *out, const uint8_t *in, int count, int scale, int bytes)
{
	int x, k;

	if (bytes == 1) {
		if (scale == 2) {
			memcpy(out, in, (size_t)count);
		} else if (scale == 3) {
			Expand_Row_Half(out, in, count);
		} else if (scale == 4) {
			Double_Row(out, in, count);
		} else {
			for (x = 0; x < count; x++) {
				for (k = 0; k < scale / 2; k++) {
					*out++ = in[x];
				}
			}
		}
	} else if (bytes == 4) {
		uint32_t *pixel = (uint32_t *)out;

		if (scale == 2) {
			for (x = 0; x < count; x++) {
				pixel[x] = Colors[in[x]];
			}
		} else if (scale == 4) {
			for (x = 0; x < count; x++, pixel += 2) {
				pixel[0] = pixel[1] = Colors[in[x]];
			}
		} else {
			for (x = 0; x < count; x++) {
				uint32_t color = Colors[in[x]];
				for (k = 0; k < (scale + (x & 1)) / 2; k++) {
					*pixel++ = color;
				}
			}
		}
	} else {
		uint16_t *pixel = (uint16_t *)out;

		for (x = 0; x < count; x++) {
			uint16_t color = (uint16_t)Colors[in[x]];
			for (k = 0; k < (scale + (x & 1)) / 2; k++) {
				*pixel++ = color;
			}
		}
	}
}

/*
** Enlarge an area of 8-bit pixels. For one and a half times the size it must
** start at an even position in the picture and have an even size.
*/
static void Expand(uint8_t *out, int out_pitch, const uint8_t *in, int in_pitch, int width, int height, int bytes)
{
	size_t row_bytes = (size_t)(View(width) * bytes);
	int y, k;

	for (y = 0; y < height; y++) {
		const uint8_t *line = out;

		Expand_Row(out, in, width, ViewScale, bytes);
		in += in_pitch;
		out += out_pitch;
		for (k = (ViewScale + (y & 1)) / 2; k > 1; k--) {
			memcpy(out, line, row_bytes);
			out += out_pitch;
		}
	}
}

/* OpenGL */

#ifdef HAL_X11GL
/* The pixels are enlarged here only for the scale that the graphics cannot do. */
static void Draw_Gl(const uint8_t *in, int pitch, int x, int y, int width, int height)
{
	/* Not all of the picture at once, to stay in the second level cache. */
	static uint64_t strip[1024 * 3 / 2 * 192 / 8];
	int strip_pitch = View(width);
	int lines = SDL_min((int)sizeof(strip) / strip_pitch / 3, 64) * 2;

	x = ViewX + View(x);
	y = ViewY + View(y);
	if (ViewScale != 3) {
		x11gl_draw(in, pitch, width, height, x, y, ViewScale / 2);
		return;
	}
	for (; height > 0; height -= lines) {
		lines = SDL_min(lines, height);
		Expand((uint8_t *)strip, strip_pitch, in, pitch, width, lines, 1);
		x11gl_draw((const uint8_t *)strip, strip_pitch, strip_pitch, View(lines), x, y, 1);
		in += lines * pitch;
		y += View(lines);
	}
}

/* Returns whether all of the picture has to be drawn. */
static int Prepare_Gl(void)
{
	int width = 0, height = 0, everything = 0;

	SDL_GetWindowSizeInPixels(Window, &width, &height);
	if (width != ViewWidth || height != ViewHeight || TargetPixels) {
		TargetPixels = NULL;
		Set_View(width, height);
		x11gl_set_size(width, height);
		everything = 1;
	}
	if (ColorsStale) {
		x11gl_set_palette(Palette);
	}
	if ((ColorsStale || everything) && Has_Borders()) {
		SDL_Rect borders[4];
		int i, black = 0, best = 0x7fffffff;

		for (i = 0; i < 256; i++) {
			int brightness = Palette[i].r + Palette[i].g + Palette[i].b;

			if (brightness < best) {
				best = brightness;
				black = i;
			}
		}
		Get_Borders(borders);
		for (i = 0; i < 4; i++) {
			x11gl_fill(borders[i].x, borders[i].y, borders[i].w, borders[i].h, black);
		}
	}
	return everything;
}
#endif

/* Both */

static SDL_Surface *Surface;				/* locked for drawing */
static SDL_Rect Updates[MAX_RECTS + 2];		/* what was drawn to it */
static int UpdateCount;

/* Draw pixels to a place in the picture. */
static void Draw_Area(const uint8_t *in, int pitch, const HalRect *area)
{
	SDL_Rect *update;
	int bytes;

#ifdef HAL_X11GL
	if (UseGl) {
		Draw_Gl(in, pitch, area->x, area->y, area->w, area->h);
		return;
	}
#endif
	bytes = SDL_BYTESPERPIXEL(Surface->format);
	update = &Updates[UpdateCount++];
	update->x = ViewX + View(area->x);
	update->y = ViewY + View(area->y);
	update->w = View(area->w);
	update->h = View(area->h);
	Expand((uint8_t *)Surface->pixels + update->y * Surface->pitch + update->x * bytes, Surface->pitch,
		in, pitch, area->w, area->h, bytes);
}

/* Draw a part of the frame buffer. Tiles of 16x16 pixels have even positions. */
static void Draw_Rect(const HalRect *rect)
{
	HalRect area;

	area.x = rect->x & ~1;
	area.y = rect->y & ~1;
	area.w = SDL_min((rect->x + rect->w + 1) & ~1, VisibleWidth) - area.x;
	area.h = SDL_min((rect->y + rect->h + 1) & ~1, VisibleHeight) - area.y;
	if (area.w > 0 && area.h > 0) {
		Draw_Area(Pixels + area.y * Width + area.x, Width, &area);
	}
}

/* The part of the frame buffer that the pointer covers, if it can be seen. */
static HalRect Pointer_Area(void)
{
	HalRect result = {0, 0, 0, 0};
	int left = SDL_max(PointerX - Image.hot_x, 0) & ~1;
	int top = SDL_max(PointerY - Image.hot_y, 0) & ~1;
	int right = SDL_min((PointerX - Image.hot_x + Image.width + 1) & ~1, VisibleWidth);
	int bottom = SDL_min((PointerY - Image.hot_y + Image.height + 1) & ~1, VisibleHeight);

	if (Pointer_Shown() && right > left && bottom > top) {
		result.x = left;
		result.y = top;
		result.w = right - left;
		result.h = bottom - top;
	}
	return result;
}

static void Draw_Pointer(const HalRect *area)
{
	static uint8_t image[(CURSOR_MAX + 2) * (CURSOR_MAX + 2)];
	int x, y;

	for (y = 0; y < area->h; y++) {
		memcpy(image + y * area->w, Pixels + (area->y + y) * Width + area->x, (size_t)area->w);
	}
	for (y = 0; y < Image.height; y++) {
		int image_y = PointerY - Image.hot_y + y - area->y;

		for (x = 0; x < Image.width; x++) {
			int image_x = PointerX - Image.hot_x + x - area->x;
			uint8_t color = Image.pixels[y * Image.width + x];

			if (color && image_x >= 0 && image_x < area->w && image_y >= 0 && image_y < area->h) {
				image[image_y * area->w + image_x] = color;
			}
		}
	}
	Draw_Area(image, area->w, area);
}

static int Overlap(const HalRect *a, const HalRect *b)
{
	return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

/* Draw these parts of the frame buffer, and the pointer if it needs that. */
static void Draw_Changes(const HalRect *changed, int count)
{
	static HalRect rects[MAX_RECTS];
	HalRect all;
	int everything = 0;
	int pointer = PointerDirty;
	int overhead = 2000;
	int i;

	Surface = NULL;
	UpdateCount = 0;
#ifdef HAL_X11GL
	if (UseGl) {
		everything = Prepare_Gl();
		overhead = 15000 * 4 / (ViewScale * ViewScale);
	} else
#endif
	{
		Surface = Target(&everything);
		if (!Surface || (SDL_MUSTLOCK(Surface) && !SDL_LockSurface(Surface))) {
			return;
		}
	}

	all.x = 0;
	all.y = 0;
	all.w = VisibleWidth;
	all.h = VisibleHeight;
	if (everything || !changed || count > MAX_RECTS) {
		changed = &all;
		count = 1;
	} else {
		memcpy(rects, changed, (size_t)count * sizeof(*rects));
		count = hal_merge_rects(rects, count, overhead);
		changed = rects;
	}

	if (pointer && PointerDrawn.w) {
		Draw_Rect(&PointerDrawn);
	}
	for (i = 0; i < count; i++) {
		Draw_Rect(&changed[i]);
		if (PointerDrawn.w && Overlap(&changed[i], &PointerDrawn)) {
			pointer = 1;
		}
	}
	if (pointer || everything) {
		PointerDrawn = Pointer_Area();
		if (PointerDrawn.w) {
			Draw_Pointer(&PointerDrawn);
		}
	}
	PointerDirty = 0;

#ifdef HAL_X11GL
	if (UseGl) {
		ColorsStale = 0;
		x11gl_finish();
		return;
	}
#endif
	if (SDL_MUSTLOCK(Surface)) {
		SDL_UnlockSurface(Surface);
	}
	if (everything) {
		SDL_UpdateWindowSurface(Window);
	} else if (UpdateCount || ColorsStale) {
		/* This also stores a new palette. */
		SDL_UpdateWindowSurfaceRects(Window, Updates, UpdateCount);
	}
	ColorsStale = 0;
}

#ifdef HAL_X11GL
/* How long a full picture takes, in nanoseconds. */
static Uint64 Measure(int gl)
{
	Uint64 best = 0, start, time;
	int i;

	UseGl = gl;
	for (i = 0; i < 3; i++) {
		start = SDL_GetTicksNS();
		Draw_Changes(NULL, 0);
		time = SDL_GetTicksNS() - start;
		if (!best || time < best) {
			best = time;
		}
	}
	return best;
}

/* Again after each change of the size, as not all scales are fast with OpenGL. */
static void Choose_Gl(void)
{
	static int measured_width, measured_height;
	int width = 0, height = 0;

	SDL_GetWindowSizeInPixels(Window, &width, &height);
	if (!ChooseGl || (width == measured_width && height == measured_height)) {
		return;
	}
	measured_width = width;
	measured_height = height;
	UseGl = Measure(1) < Measure(0);
	if (UseGl) {
		SDL_DestroyWindowSurface(Window);
	}
	ViewWidth = 0;	/* draw everything */
}
#endif

static void Present_Surface(const HalRect *changed, int count)
{
#ifdef HAL_X11GL
	Choose_Gl();
#endif
	Draw_Changes(changed, count);
}

/* ------------------------------------------------------------------------ */

/* See the top of the file. Returns whether the window fills the display. */
static int Open_Fullscreen(void)
{
	const char *setting = SDL_getenv("HAL_FULLSCREEN");
	SDL_DisplayMode mode;
	int width = 0, height = 0;

	if (!setting || !*setting || SDL_strcmp(setting, "0") == 0) {
		return 0;
	}
	/*
	** With a window manager whose focus follows the mouse, the window loses the
	** focus if the mouse is outside of the smaller display.
	*/
	SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
	/* NULL is the mode of the desktop. */
	SDL_SetWindowFullscreenMode(Window, NULL);
	if (SDL_sscanf(setting, "%dx%d", &width, &height) == 2) {
		if (SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(Window), width, height, 0.0f, false, &mode)) {
			SDL_SetWindowFullscreenMode(Window, &mode);
		} else {
			fprintf(stderr, "The display has no resolution of %dx%d or more\n", width, height);
		}
	}
	SDL_SetWindowFullscreen(Window, true);
	SDL_SyncWindow(Window);
	SDL_GetWindowSize(Window, &width, &height);
	SDL_WarpMouseInWindow(Window, (float)(width / 2), (float)(height / 2));
	SDL_SetWindowMouseGrab(Window, true);
	return 1;
}

int hal_video_open(const char *title, int width, int height, int scale)
{
	SDL_Rect area;
	int wanted;

	if (Window) {
		return 1;
	}

#ifdef HAL_X11GL
	if (!Setting_Is("HAL_VIDEO", "renderer")) {
		x11gl_choose_visual();
	}
#endif
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
		return 0;
	}

	Pixels = (uint8_t *)calloc((size_t)width, (size_t)height);
	Width = width;
	Height = height;
	scale = SDL_max(scale, 1);
	wanted = scale;
	OwnPointer = Setting_Is("HAL_CURSOR", "game");
	PointerInside = 0;
	PointerDrawn.w = 0;
	TargetPixels = NULL;
	ViewWidth = 0;

	if (scale > 1 && SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area)) {
		scale = Fitting_Scale(scale * 2, &area, 0, 0, 0) / 2;
	}
	Window = SDL_CreateWindow(title, width * scale, height * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!Pixels || !Window) {
		hal_video_close();
		return 0;
	}
	SDL_SetWindowMinimumSize(Window, width, height);
	Fullscreen = Open_Fullscreen();

	/* A window has either a surface or a renderer. */
	UseSurface = Want_Surface() && Open_Surface();
	if (!UseSurface && !Open_Renderer()) {
		if (Renderer) {
			SDL_DestroyRenderer(Renderer);
			Renderer = NULL;
		}
		UseSurface = Open_Surface();
		if (!UseSurface) {
			hal_video_close();
			return 0;
		}
	}
#ifdef HAL_X11GL
	if (UseSurface && !Setting_Is("HAL_VIDEO", "surface") && x11gl_open(Window)) {
		ChooseGl = !Setting_Is("HAL_VIDEO", "gl");
		UseGl = 1;
		if (!ChooseGl) {
			SDL_DestroyWindowSurface(Window);
		}
	}
#endif

	if (OwnPointer) {
		SDL_HideCursor();
	}
	/* The characters of the keys come as text input. */
	SDL_StartTextInput(Window);

	/*
	** Some window systems show the window only once it has content. Without this
	** the game would wait forever for the focus.
	*/
	hal_video_present(NULL, 0);
	if (!Fullscreen) {
		Fit_Frame(wanted * 2, scale * 2);
	}
	return 1;
}

void hal_video_close(void)
{
	hal_cursor_forget(Destroy_Cursor);
	Cursor = NULL;
	if (PointerTexture) {
		SDL_DestroyTexture(PointerTexture);
		PointerTexture = NULL;
	}
	if (Texture) {
		SDL_DestroyTexture(Texture);
		Texture = NULL;
	}
	if (Renderer) {
		SDL_DestroyRenderer(Renderer);
		Renderer = NULL;
	}
#ifdef HAL_X11GL
	x11gl_close();
	UseGl = ChooseGl = 0;
#endif
	if (Window) {
		SDL_DestroyWindow(Window);
		Window = NULL;
		SDL_QuitSubSystem(SDL_INIT_VIDEO);
	}
	UseSurface = 0;
	free(Pixels);
	Pixels = NULL;
}

uint8_t *hal_video_framebuffer(int *pitch)
{
	if (pitch) {
		*pitch = Width;
	}
	return Pixels;
}

void hal_video_set_palette(const uint8_t *rgb)
{
	int i;

	for (i = 0; i < 256; i++, rgb += 3) {
		Palette[i].r = rgb[0];
		Palette[i].g = rgb[1];
		Palette[i].b = rgb[2];
		Palette[i].a = 255;
		Rgb[i] = (uint32_t)rgb[0] << 16 | (uint32_t)rgb[1] << 8 | rgb[2];
	}
	ColorsStale = 1;
	CursorStale = 1;
	PointerTextureStale = 1;
}

void hal_video_present(const HalRect *changed, int count)
{
	HalRect all;

	if (!Window) {
		return;
	}
	Update_Cursor();
	if (UseSurface) {
		Present_Surface(changed, count);
		return;
	}
	if (!changed || ColorsStale) {
		all.x = 0;
		all.y = 0;
		all.w = Width;
		all.h = Height;
		changed = &all;
		count = 1;
	}
	Present_Renderer(changed, count);
}

void sdl3_video_refresh(void)
{
	/* The window may have another size. */
	CursorStale = 1;
	if (UseSurface) {
		/* The window may have lost its content. */
		ViewWidth = 0;
		Present_Surface(NULL, 0);
	} else if (Window) {
		Present_Renderer(NULL, 0);
	}
}

void sdl3_video_map_mouse(float window_x, float window_y, int *x, int *y)
{
	float picture_x = window_x, picture_y = window_y;

	if (Renderer) {
		SDL_RenderCoordinatesFromWindow(Renderer, window_x, window_y, &picture_x, &picture_y);
	} else if (Window) {
		int window_width = 0, window_height = 0, pixel_width = 0, pixel_height = 0;

		SDL_GetWindowSize(Window, &window_width, &window_height);
		SDL_GetWindowSizeInPixels(Window, &pixel_width, &pixel_height);
		if (window_width > 0 && window_height > 0) {
			picture_x = (window_x * (float)pixel_width / (float)window_width - (float)ViewX) * 2 / (float)ViewScale;
			picture_y = (window_y * (float)pixel_height / (float)window_height - (float)ViewY) * 2 / (float)ViewScale;
		}
	}
	*x = (int)SDL_floorf(picture_x);
	*y = (int)SDL_floorf(picture_y);

	if (*x < 0) *x = 0;
	if (*y < 0) *y = 0;
	if (Width && *x >= Width) *x = Width - 1;
	if (Height && *y >= Height) *y = Height - 1;
}

void sdl3_video_pointer_moved(int x, int y)
{
	if (x != PointerX || y != PointerY || !PointerInside) {
		PointerX = x;
		PointerY = y;
		PointerInside = 1;
		PointerDirty = 1;
	}
}

void sdl3_video_pointer_inside(int inside)
{
	if (inside != PointerInside) {
		PointerInside = inside;
		PointerDirty = 1;
	}
}

void sdl3_video_pointer_update(void)
{
	Update_Cursor();
	if (!OwnPointer || !PointerDirty || !Window) {
		return;
	}
	if (UseSurface) {
		Present_Surface(&PointerDrawn, 0);
	} else {
		Present_Renderer(NULL, 0);
	}
}

int hal_video_set_cursor(const uint8_t *pixels, int width, int height, int hot_x, int hot_y)
{
	if (!hal_cursor_image(&Image, pixels, width, height, hot_x, hot_y)) {
		return 0;
	}
	CursorStale = 1;
	PointerTextureStale = 1;
	PointerDirty = 1;
	return 1;
}

void hal_video_show_cursor(int show)
{
	if (OwnPointer) {
		if (show != CursorVisible) {
			CursorVisible = show;
			PointerDirty = 1;
		}
		return;
	}
	CursorVisible = show;
	if (show) {
		CursorStale = 1;
		Update_Cursor();
		SDL_ShowCursor();
	} else {
		SDL_HideCursor();
	}
}

void hal_video_grab_mouse(int grab)
{
	if (Window) {
		SDL_SetWindowMouseGrab(Window, grab || Fullscreen);
	}
}
