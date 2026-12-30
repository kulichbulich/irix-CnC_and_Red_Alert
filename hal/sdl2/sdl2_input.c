/* HAL input on SDL2. SDL scancodes are USB HID usage numbers already. */
#include "hal/input.h"
#include "sdl2_internal.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

static unsigned Modifiers(SDL_Keymod mod)
{
	unsigned result = 0;

	if (mod & KMOD_SHIFT) result |= HAL_MOD_SHIFT;
	if (mod & KMOD_CTRL) result |= HAL_MOD_CTRL;
	if (mod & KMOD_ALT) result |= HAL_MOD_ALT;
	if (mod & KMOD_CAPS) result |= HAL_MOD_CAPS;
	if (mod & KMOD_NUM) result |= HAL_MOD_NUM;
	return result;
}

static int Button(int button)
{
	switch (button) {
		case SDL_BUTTON_LEFT: return HAL_BUTTON_LEFT;
		case SDL_BUTTON_MIDDLE: return HAL_BUTTON_MIDDLE;
		case SDL_BUTTON_RIGHT: return HAL_BUTTON_RIGHT;
		default: return 0;
	}
}

/*
** SDL reports the character of a key press in a separate event, which it queues
** right after the key event.
*/
static int Typed_Character(void)
{
	SDL_Event next;
	const unsigned char *text;

	if (SDL_PeepEvents(&next, 1, SDL_PEEKEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT) != 1 || next.type != SDL_TEXTINPUT) {
		return 0;
	}
	SDL_PeepEvents(&next, 1, SDL_GETEVENT, SDL_TEXTINPUT, SDL_TEXTINPUT);

	text = (const unsigned char *)next.text.text;
	if (text[0] < 0x80) {
		return text[0];
	}
	if ((text[0] == 0xc2 || text[0] == 0xc3) && (text[1] & 0xc0) == 0x80) {
		return (text[0] & 0x03) << 6 | (text[1] & 0x3f);
	}
	return 0;
}

/* Returns 0 if the event means nothing to the game. */
static int Translate(const SDL_Event *in, HalEvent *out)
{
	SDL_memset(out, 0, sizeof(*out));

	switch (in->type) {
		case SDL_KEYDOWN:
		case SDL_KEYUP:
			out->type = in->type == SDL_KEYDOWN ? HAL_EVENT_KEY_DOWN : HAL_EVENT_KEY_UP;
			out->key = in->key.keysym.scancode;
			out->modifiers = Modifiers((SDL_Keymod)in->key.keysym.mod);
			if (in->type == SDL_KEYDOWN) {
				out->character = Typed_Character();
			}
			return 1;

		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
			out->type = in->type == SDL_MOUSEBUTTONDOWN ? HAL_EVENT_MOUSE_DOWN : HAL_EVENT_MOUSE_UP;
			out->button = Button(in->button.button);
			out->x = in->button.x;
			out->y = in->button.y;
			sdl2_video_clamp(&out->x, &out->y);
			return out->button != 0;

		case SDL_MOUSEMOTION:
			out->type = HAL_EVENT_MOUSE_MOVE;
			out->x = in->motion.x;
			out->y = in->motion.y;
			sdl2_video_clamp(&out->x, &out->y);
			return 1;

		case SDL_WINDOWEVENT:
			switch (in->window.event) {
				case SDL_WINDOWEVENT_FOCUS_GAINED:
					out->type = HAL_EVENT_FOCUS_GAINED;
					return 1;
				case SDL_WINDOWEVENT_FOCUS_LOST:
					out->type = HAL_EVENT_FOCUS_LOST;
					return 1;
				case SDL_WINDOWEVENT_EXPOSED:
				case SDL_WINDOWEVENT_SIZE_CHANGED:
					sdl2_video_refresh();
					return 0;
				default:
					return 0;
			}

		case SDL_QUIT:
			out->type = HAL_EVENT_QUIT;
			return 1;

		default:
			return 0;
	}
}

int hal_poll_event(HalEvent *event)
{
	SDL_Event sdl_event;

#ifdef __EMSCRIPTEN__
	/* The browser delivers events only when it gets control. */
	emscripten_sleep(0);
#endif

	while (SDL_PollEvent(&sdl_event)) {
		if (Translate(&sdl_event, event)) {
			return 1;
		}
	}
	sdl2_video_update_cursor();

	event->type = HAL_EVENT_NONE;
	return 0;
}

void hal_post_quit(void)
{
	SDL_Event event;

	SDL_zero(event);
	event.type = SDL_QUIT;
	SDL_PushEvent(&event);
}

unsigned hal_key_modifiers(void)
{
	return Modifiers(SDL_GetModState());
}

int hal_key_down(int key)
{
	int count;
	const Uint8 *keys = SDL_GetKeyboardState(&count);

	return key >= 0 && key < count && keys[key];
}

unsigned hal_mouse_buttons(void)
{
	Uint32 state = SDL_GetMouseState(NULL, NULL);
	unsigned result = 0;

	if (state & SDL_BUTTON_LMASK) result |= HAL_BUTTON_LEFT;
	if (state & SDL_BUTTON_MMASK) result |= HAL_BUTTON_MIDDLE;
	if (state & SDL_BUTTON_RMASK) result |= HAL_BUTTON_RIGHT;
	return result;
}

int hal_key_to_char(int key)
{
	SDL_Keycode code = SDL_GetKeyFromScancode((SDL_Scancode)key);

	return code > 0 && code <= SDLK_z ? (int)code : 0;
}
