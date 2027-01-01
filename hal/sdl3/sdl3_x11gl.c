/* See the header. */
#include <string.h>

#include <GL/gl.h>
#include <GL/glx.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include "sdl3_x11gl.h"

#define X11_FUNCTIONS(F) \
	F(Display *, XOpenDisplay, (const char *)) \
	F(int, XCloseDisplay, (Display *)) \
	F(int, XFree, (void *)) \
	F(int, XSync, (Display *, Bool)) \
	F(int, XStoreColors, (Display *, Colormap, XColor *, int)) \
	F(Status, XGetWindowAttributes, (Display *, Window, XWindowAttributes *)) \
	F(XVisualInfo *, XGetVisualInfo, (Display *, long, XVisualInfo *, int *))

#define GL_FUNCTIONS(F) \
	F(int, glXGetConfig, (Display *, XVisualInfo *, int, int *)) \
	F(GLXContext, glXCreateContext, (Display *, XVisualInfo *, GLXContext, Bool)) \
	F(void, glXDestroyContext, (Display *, GLXContext)) \
	F(Bool, glXMakeCurrent, (Display *, GLXDrawable, GLXContext)) \
	F(void, glClear, (GLbitfield)) \
	F(void, glClearIndex, (GLfloat)) \
	F(void, glDisable, (GLenum)) \
	F(void, glDrawBuffer, (GLenum)) \
	F(void, glDrawPixels, (GLsizei, GLsizei, GLenum, GLenum, const GLvoid *)) \
	F(void, glEnable, (GLenum)) \
	F(void, glFinish, (void)) \
	F(GLenum, glGetError, (void)) \
	F(void, glLoadIdentity, (void)) \
	F(void, glMatrixMode, (GLenum)) \
	F(void, glOrtho, (GLdouble, GLdouble, GLdouble, GLdouble, GLdouble, GLdouble)) \
	F(void, glPixelStorei, (GLenum, GLint)) \
	F(void, glPixelZoom, (GLfloat, GLfloat)) \
	F(void, glRasterPos2i, (GLint, GLint)) \
	F(void, glScissor, (GLint, GLint, GLsizei, GLsizei)) \
	F(void, glViewport, (GLint, GLint, GLsizei, GLsizei))

static struct {
#define F(type, name, arguments) type (*name) arguments;
	X11_FUNCTIONS(F)
	GL_FUNCTIONS(F)
#undef F
} Api;

static SDL_SharedObject *LibX11, *LibGL;
static Display *WindowDisplay;
static Colormap Colors;
static GLXContext Context;
static int WindowHeight;
static int Zoom;

static int Load(void)
{
	static int state;	/* 1 = loaded, -1 = failed */

	if (state) {
		return state > 0;
	}
	state = -1;
	LibX11 = SDL_LoadObject("libX11.so");
	LibGL = SDL_LoadObject("libGL.so");
	if (!LibX11 || !LibGL) {
		return 0;
	}
#define F(type, name, arguments) \
	if (!(Api.name = (type (*) arguments)SDL_LoadFunction(LibX11, #name))) return 0;
	X11_FUNCTIONS(F)
#undef F
#define F(type, name, arguments) \
	if (!(Api.name = (type (*) arguments)SDL_LoadFunction(LibGL, #name))) return 0;
	GL_FUNCTIONS(F)
#undef F
	state = 1;
	return 1;
}

static int Config(Display *display, XVisualInfo *visual, int attribute)
{
	int value = 0;

	return Api.glXGetConfig(display, visual, attribute, &value) == 0 ? value : 0;
}

static int Usable(Display *display, XVisualInfo *visual)
{
	return visual->class == PseudoColor && visual->depth == 8
		&& Config(display, visual, GLX_USE_GL)
		&& !Config(display, visual, GLX_RGBA)
		&& Config(display, visual, GLX_BUFFER_SIZE) == 8
		&& Config(display, visual, GLX_LEVEL) == 0;
}

void x11gl_choose_visual(void)
{
	Display *display;
	XVisualInfo wanted, *visuals;
	VisualID usual, best = 0;
	int i, count = 0;
	char text[32];

	if (SDL_GetHint(SDL_HINT_VIDEO_X11_VISUALID) || !Load()) {
		return;
	}
	display = Api.XOpenDisplay(NULL);
	if (!display) {
		return;
	}
	usual = DefaultVisual(display, DefaultScreen(display))->visualid;
	wanted.screen = DefaultScreen(display);
	visuals = Api.XGetVisualInfo(display, VisualScreenMask, &wanted, &count);
	for (i = 0; i < count; i++) {
		if (Usable(display, &visuals[i]) && (!best || visuals[i].visualid == usual)) {
			best = visuals[i].visualid;
		}
	}
	if (visuals) {
		Api.XFree(visuals);
	}
	Api.XCloseDisplay(display);
	/* Also if it is the one of the desktop: SDL prefers 24 bits even on a desktop with 8. */
	if (best) {
		SDL_snprintf(text, sizeof(text), "0x%lx", (unsigned long)best);
		SDL_SetHint(SDL_HINT_VIDEO_X11_VISUALID, text);
	}
}

int x11gl_open(SDL_Window *window)
{
	SDL_PropertiesID properties = SDL_GetWindowProperties(window);
	Display *display = (Display *)SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, NULL);
	Window id = (Window)SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
	XWindowAttributes attributes;
	XVisualInfo wanted, *visual;
	int count = 0;

	if (Context) {
		return 1;
	}
	if (!display || !id || !Load() || !Api.XGetWindowAttributes(display, id, &attributes)) {
		return 0;
	}
	wanted.visualid = attributes.visual->visualid;
	visual = Api.XGetVisualInfo(display, VisualIDMask, &wanted, &count);
	if (visual && count > 0 && Usable(display, visual)) {
		Context = Api.glXCreateContext(display, visual, NULL, True);
	}
	if (visual) {
		Api.XFree(visual);
	}
	if (!Context) {
		return 0;
	}
	if (!Api.glXMakeCurrent(display, id, Context)) {
		Api.glXDestroyContext(display, Context);
		Context = NULL;
		return 0;
	}
	WindowDisplay = display;
	Colors = attributes.colormap;

	Api.glDrawBuffer(GL_FRONT);
	Api.glDisable(GL_DITHER);
	Api.glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	Zoom = 0;
	return 1;
}

void x11gl_close(void)
{
	if (Context) {
		Api.glXMakeCurrent(WindowDisplay, None, NULL);
		Api.glXDestroyContext(WindowDisplay, Context);
		Context = NULL;
	}
}

void x11gl_set_palette(const SDL_Color *colors)
{
	XColor cells[256];
	int i;

	for (i = 0; i < 256; i++) {
		cells[i].pixel = (unsigned long)i;
		cells[i].red = (unsigned short)(colors[i].r * 0x101);
		cells[i].green = (unsigned short)(colors[i].g * 0x101);
		cells[i].blue = (unsigned short)(colors[i].b * 0x101);
		cells[i].flags = DoRed | DoGreen | DoBlue;
	}
	Api.XStoreColors(WindowDisplay, Colors, cells, 256);
	Api.XSync(WindowDisplay, False);
}

void x11gl_set_size(int width, int height)
{
	WindowHeight = height;
	Api.glViewport(0, 0, width, height);
	Api.glMatrixMode(GL_PROJECTION);
	Api.glLoadIdentity();
	Api.glOrtho(0, width, height, 0, -1, 1);
	Api.glMatrixMode(GL_MODELVIEW);
	Api.glLoadIdentity();
}

void x11gl_draw(const uint8_t *pixels, int pitch, int width, int height, int x, int y, int zoom)
{
	if (zoom != Zoom) {
		Zoom = zoom;
		Api.glPixelZoom((GLfloat)zoom, (GLfloat)-zoom);
	}
	Api.glPixelStorei(GL_UNPACK_ROW_LENGTH, pitch);
	Api.glRasterPos2i(x, y);
	Api.glDrawPixels(width, height, GL_COLOR_INDEX, GL_UNSIGNED_BYTE, pixels);
}

void x11gl_fill(int x, int y, int width, int height, int color)
{
	if (width <= 0 || height <= 0) {
		return;
	}
	Api.glEnable(GL_SCISSOR_TEST);
	Api.glScissor(x, WindowHeight - y - height, width, height);
	Api.glClearIndex((GLfloat)color);
	Api.glClear(GL_COLOR_BUFFER_BIT);
	Api.glDisable(GL_SCISSOR_TEST);
}

void x11gl_finish(void)
{
	Api.glFinish();
}
