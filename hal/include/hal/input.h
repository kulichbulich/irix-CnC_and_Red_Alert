/*
** Keyboard, mouse and window events.
**
** Key codes are USB HID usage numbers. These are the values of the VK_*
** constants in SDLLIB/include/keyboard.h, and they are stored in the
** configuration files.
*/
#ifndef HAL_INPUT_H
#define HAL_INPUT_H

#include "platform.h"

HAL_BEGIN_C

typedef enum HalEventType {
	HAL_EVENT_NONE,
	HAL_EVENT_KEY_DOWN,
	HAL_EVENT_KEY_UP,
	HAL_EVENT_MOUSE_MOVE,
	HAL_EVENT_MOUSE_DOWN,
	HAL_EVENT_MOUSE_UP,
	HAL_EVENT_FOCUS_GAINED,
	HAL_EVENT_FOCUS_LOST,
	HAL_EVENT_QUIT
} HalEventType;

enum {
	HAL_MOD_SHIFT = 1,
	HAL_MOD_CTRL = 2,
	HAL_MOD_ALT = 4,
	HAL_MOD_CAPS = 8,
	HAL_MOD_NUM = 16
};

enum {
	HAL_BUTTON_LEFT = 1,
	HAL_BUTTON_MIDDLE = 2,
	HAL_BUTTON_RIGHT = 4
};

typedef struct HalEvent {
	HalEventType type;
	int key;			/* key events: HID usage number */
	unsigned modifiers;	/* key events: HAL_MOD_* */
	int character;		/* key down: the character typed (Latin-1), or 0 */
	int button;			/* button events: one HAL_BUTTON_* */
	int x;				/* mouse events: position in the frame buffer */
	int y;
} HalEvent;

/* Fetch the next event. Returns 0 if there is none. */
int hal_poll_event(HalEvent *event);

/* Queue a HAL_EVENT_QUIT. */
void hal_post_quit(void);

/* State after the events fetched so far. */
unsigned hal_key_modifiers(void);
int hal_key_down(int key);
unsigned hal_mouse_buttons(void);

/*
** The character on a key of the current keyboard layout without modifiers,
** or 0 if it is not a character up to 'z'.
*/
int hal_key_to_char(int key);

HAL_END_C

#endif
