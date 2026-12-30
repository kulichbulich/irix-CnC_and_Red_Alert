/* HAL input on SDL3. SDL scancodes are USB HID usage numbers already. */
#include "hal/input.h"
#include "sdl3_internal.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

static unsigned Modifiers(SDL_Keymod mod)
{
	unsigned result = 0;

	if (mod & SDL_KMOD_SHIFT) result |= HAL_MOD_SHIFT;
	if (mod & SDL_KMOD_CTRL) result |= HAL_MOD_CTRL;
	if (mod & SDL_KMOD_ALT) result |= HAL_MOD_ALT;
	if (mod & SDL_KMOD_CAPS) result |= HAL_MOD_CAPS;
	if (mod & SDL_KMOD_NUM) result |= HAL_MOD_NUM;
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

	if (SDL_PeepEvents(&next, 1, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) != 1 || next.type != SDL_EVENT_TEXT_INPUT) {
		return 0;
	}
	/* The text of the event stays valid until events are fetched the next time. */
	SDL_PeepEvents(&next, 1, SDL_GETEVENT, SDL_EVENT_TEXT_INPUT, SDL_EVENT_TEXT_INPUT);

	text = (const unsigned char *)next.text.text;
	if (!text) {
		return 0;
	}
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
		case SDL_EVENT_KEY_DOWN:
		case SDL_EVENT_KEY_UP:
			out->type = in->type == SDL_EVENT_KEY_DOWN ? HAL_EVENT_KEY_DOWN : HAL_EVENT_KEY_UP;
			out->key = (int)in->key.scancode;
			out->modifiers = Modifiers(in->key.mod);
			if (in->type == SDL_EVENT_KEY_DOWN) {
				out->character = Typed_Character();
			}
			return 1;

		case SDL_EVENT_MOUSE_BUTTON_DOWN:
		case SDL_EVENT_MOUSE_BUTTON_UP:
			out->type = in->type == SDL_EVENT_MOUSE_BUTTON_DOWN ? HAL_EVENT_MOUSE_DOWN : HAL_EVENT_MOUSE_UP;
			out->button = Button(in->button.button);
			sdl3_video_map_mouse(in->button.x, in->button.y, &out->x, &out->y);
			sdl3_video_pointer_moved(out->x, out->y);
			return out->button != 0;

		case SDL_EVENT_MOUSE_MOTION:
			out->type = HAL_EVENT_MOUSE_MOVE;
			sdl3_video_map_mouse(in->motion.x, in->motion.y, &out->x, &out->y);
			sdl3_video_pointer_moved(out->x, out->y);
			return 1;

		case SDL_EVENT_WINDOW_MOUSE_ENTER:
			sdl3_video_pointer_inside(1);
			return 0;

		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			sdl3_video_pointer_inside(0);
			return 0;

		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			out->type = HAL_EVENT_FOCUS_GAINED;
			return 1;

		case SDL_EVENT_WINDOW_FOCUS_LOST:
			out->type = HAL_EVENT_FOCUS_LOST;
			return 1;

		case SDL_EVENT_WINDOW_EXPOSED:
		case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			sdl3_video_refresh();
			return 0;

		case SDL_EVENT_QUIT:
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
	/* All movements are known now, so the pointer is drawn once for them. */
	sdl3_video_pointer_update();

	event->type = HAL_EVENT_NONE;
	return 0;
}

void hal_post_quit(void)
{
	SDL_Event event;

	SDL_zero(event);
	event.type = SDL_EVENT_QUIT;
	SDL_PushEvent(&event);
}

unsigned hal_key_modifiers(void)
{
	return Modifiers(SDL_GetModState());
}

int hal_key_down(int key)
{
	int count;
	const bool *keys = SDL_GetKeyboardState(&count);

	return key >= 0 && key < count && keys[key];
}

unsigned hal_mouse_buttons(void)
{
	SDL_MouseButtonFlags state = SDL_GetMouseState(NULL, NULL);
	unsigned result = 0;

	if (state & SDL_BUTTON_LMASK) result |= HAL_BUTTON_LEFT;
	if (state & SDL_BUTTON_MMASK) result |= HAL_BUTTON_MIDDLE;
	if (state & SDL_BUTTON_RMASK) result |= HAL_BUTTON_RIGHT;
	return result;
}

int hal_key_to_char(int key)
{
	SDL_Keycode code = SDL_GetKeyFromScancode((SDL_Scancode)key, SDL_KMOD_NONE, false);

	return code > 0 && code <= SDLK_Z ? (int)code : 0;
}
