/* HAL video on SDL2: 8-bit frame buffer, expanded to 32 bits into a texture. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/video.h"
#include "../common/cursors.h"
#include "sdl2_internal.h"

static SDL_Window *Window;
static SDL_Renderer *Renderer;
static SDL_Texture *Texture;

static uint8_t *Pixels;
static int Width, Height;
static uint32_t Colors[256];		/* palette in the format of the texture */
static int ColorsStale;				/* the palette has changed since the last picture */

/* Browsers ignore larger cursors, display hardware cannot draw them. */
#ifdef __EMSCRIPTEN__
#define CURSOR_SCREEN_MAX 128
#else
#define CURSOR_SCREEN_MAX 256
#endif
static CursorImage Image;		/* what the game wants */
static int CursorVisible = 1;
static int CursorStale;			/* Cursor may be the wrong one for the image, the palette or the scale */
static SDL_Cursor *Cursor;

const char *hal_last_error(void)
{
	return SDL_GetError();
}

void hal_show_error(const char *title, const char *text)
{
	SDL_bool grabbed = Window ? SDL_GetWindowGrab(Window) : SDL_FALSE;

	fprintf(stderr, "%s: %s\n", title, text);
	/* Some window managers leave the focus and with it the mouse to the window of the game. */
	if (grabbed) {
		SDL_SetWindowGrab(Window, SDL_FALSE);
	}
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text, Window);
	if (grabbed) {
		SDL_SetWindowGrab(Window, SDL_TRUE);
	}
}

/*
** The largest scale up to the given one with which the window and its frame fit
** on the display.
*/
static int Fitting_Scale(int scale, const SDL_Rect *area, int frame_width, int frame_height)
{
	while (scale > 1 && (Width * scale + frame_width > area->w || Height * scale + frame_height > area->h)) {
		scale--;
	}
	return scale;
}

/* The size of the window frame is known only after the window was displayed. */
static void Fit_Frame(int wanted, int scale)
{
	SDL_Rect area;
	int top = 0, left = 0, bottom = 0, right = 0;
	int display = SDL_GetWindowDisplayIndex(Window);
	int fitting;

	if (wanted <= 1 || display < 0 || SDL_GetDisplayUsableBounds(display, &area) != 0) {
		return;
	}
	SDL_PumpEvents();
	SDL_GetWindowBordersSize(Window, &top, &left, &bottom, &right);

	fitting = Fitting_Scale(scale, &area, left + right, top + bottom);
	if (fitting != scale) {
		SDL_SetWindowSize(Window, Width * fitting, Height * fitting);
	}
	SDL_SetWindowPosition(Window,
		area.x + left + (area.w - left - right - Width * fitting) / 2,
		area.y + top + (area.h - top - bottom - Height * fitting) / 2);
	if (fitting != wanted) {
		fprintf(stderr, "Scale %d does not fit on the display, using %d\n", wanted, fitting);
	}
}

int hal_video_open(const char *title, int width, int height, int scale)
{
	SDL_Rect area;
	int wanted;

	if (Window) {
		return 1;
	}

	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
		return 0;
	}

	Pixels = (uint8_t *)calloc((size_t)width, (size_t)height);
	Width = width;
	Height = height;
	scale = SDL_max(scale, 1);
	wanted = scale;

	if (scale > 1 && SDL_GetDisplayUsableBounds(0, &area) == 0) {
		scale = Fitting_Scale(scale, &area, 0, 0);
	}
	Window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		width * scale, height * scale, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
	if (Window) {
		Renderer = SDL_CreateRenderer(Window, -1, SDL_RENDERER_PRESENTVSYNC);
	}
	if (Window && !Renderer) {
		Renderer = SDL_CreateRenderer(Window, -1, SDL_RENDERER_SOFTWARE);
	}
	if (Renderer) {
		SDL_RenderSetLogicalSize(Renderer, width, height);
		SDL_RenderSetIntegerScale(Renderer, SDL_TRUE);
		Texture = SDL_CreateTexture(Renderer, SDL_PIXELFORMAT_ARGB8888,
			SDL_TEXTUREACCESS_STREAMING, width, height);
	}
	if (!Pixels || !Texture) {
		hal_video_close();
		return 0;
	}

	/*
	** Some window systems show the window only once it has content. Without this
	** the game would wait forever for the focus.
	*/
	hal_video_present(NULL, 0);
	Fit_Frame(wanted, scale);
	return 1;
}

static void Destroy_Cursor(void *cursor)
{
	SDL_FreeCursor((SDL_Cursor *)cursor);
}

void hal_video_close(void)
{
	hal_cursor_forget(Destroy_Cursor);
	Cursor = NULL;
	if (Texture) {
		SDL_DestroyTexture(Texture);
		Texture = NULL;
	}
	if (Renderer) {
		SDL_DestroyRenderer(Renderer);
		Renderer = NULL;
	}
	if (Window) {
		SDL_DestroyWindow(Window);
		Window = NULL;
		SDL_QuitSubSystem(SDL_INIT_VIDEO);
	}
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

/* How many times larger than the frame buffer the picture is in the window. */
static int Picture_Scale(void)
{
	int output_width, output_height, window_width, window_height, scale;

	if (!Renderer || SDL_GetRendererOutputSize(Renderer, &output_width, &output_height) != 0 || output_width <= 0) {
		return 1;
	}
	scale = SDL_min(output_width / Width, output_height / Height);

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
	SDL_Color colors[256];
	int i, x, y;

	surface = SDL_CreateRGBSurface(0, Image.width * scale, Image.height * scale, 8, 0, 0, 0, 0);
	if (!surface) {
		return NULL;
	}
	for (y = 0; y < surface->h; y++) {
		uint8_t *line = (uint8_t *)surface->pixels + y * surface->pitch;
		for (x = 0; x < surface->w; x++) {
			line[x] = Image.pixels[y / scale * Image.width + x / scale];
		}
	}
	for (i = 0; i < 256; i++) {
		colors[i].r = (Uint8)(Colors[i] >> 16);
		colors[i].g = (Uint8)(Colors[i] >> 8);
		colors[i].b = (Uint8)Colors[i];
		colors[i].a = (Uint8)(i ? 255 : 0);
	}
	SDL_SetPaletteColors(surface->format->palette, colors, 0, 256);
	cursor = SDL_CreateColorCursor(surface, Image.hot_x * scale, Image.hot_y * scale);
	SDL_FreeSurface(surface);
	return cursor;
}

/* Once for each picture, as the game may change the pointer several times until then. */
void sdl2_video_update_cursor(void)
{
	CursorEntry *entry;

	if (!CursorStale || !CursorVisible || !Image.width || !Window) {
		return;
	}
	CursorStale = 0;
	entry = hal_cursor_find(&Image, Cursor_Scale(), Colors, Destroy_Cursor);
	if (!entry->cursor) {
		entry->cursor = Make_Cursor(entry->scale);
	}
	if (entry->cursor && entry->cursor != Cursor) {
		Cursor = (SDL_Cursor *)entry->cursor;
		SDL_SetCursor(Cursor);
	}
}

void hal_video_set_palette(const uint8_t *rgb)
{
	int i;

	for (i = 0; i < 256; i++, rgb += 3) {
		Colors[i] = 0xff000000u | (uint32_t)rgb[0] << 16 | (uint32_t)rgb[1] << 8 | rgb[2];
	}
	ColorsStale = 1;
	CursorStale = 1;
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
	if (SDL_LockTexture(Texture, &area, &target, &pitch) != 0) {
		return;
	}
	for (y = 0; y < area.h; y++) {
		const uint8_t *source = Pixels + (area.y + y) * Width + area.x;
		uint32_t *line = (uint32_t *)((uint8_t *)target + y * pitch);
		for (x = 0; x < area.w; x++) {
			line[x] = Colors[source[x]];
		}
	}
	SDL_UnlockTexture(Texture);
}

static void Display(void)
{
	SDL_RenderClear(Renderer);
	SDL_RenderCopy(Renderer, Texture, NULL, NULL);
	SDL_RenderPresent(Renderer);
}

void hal_video_present(const HalRect *changed, int count)
{
	HalRect all;
	int i;

	if (!Renderer) {
		return;
	}
	sdl2_video_update_cursor();
	if (!changed || ColorsStale) {
		all.x = 0;
		all.y = 0;
		all.w = Width;
		all.h = Height;
		changed = &all;
		count = 1;
	}
	for (i = 0; i < count; i++) {
		Upload(&changed[i]);
	}
	ColorsStale = 0;
	Display();
}

void sdl2_video_refresh(void)
{
	/* The window may have another size. */
	CursorStale = 1;
	sdl2_video_update_cursor();
	if (Renderer) {
		Display();
	}
}

void sdl2_video_clamp(int *x, int *y)
{
	if (*x < 0) *x = 0;
	if (*y < 0) *y = 0;
	if (Width && *x >= Width) *x = Width - 1;
	if (Height && *y >= Height) *y = Height - 1;
}

int hal_video_set_cursor(const uint8_t *pixels, int width, int height, int hot_x, int hot_y)
{
	if (!hal_cursor_image(&Image, pixels, width, height, hot_x, hot_y)) {
		return 0;
	}
	CursorStale = 1;
	return 1;
}

void hal_video_show_cursor(int show)
{
	CursorVisible = show;
	if (show) {
		CursorStale = 1;
		sdl2_video_update_cursor();
	}
	SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE);
}

void hal_video_grab_mouse(int grab)
{
	if (Window) {
		SDL_SetWindowGrab(Window, grab ? SDL_TRUE : SDL_FALSE);
	}
}
