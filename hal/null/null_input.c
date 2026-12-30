/*
** HAL input from a script, so that tests can operate the game.
**
** The environment variable HAL_SCRIPT names a text file. Every line has a time in
** milliseconds of the virtual clock and a command:
**
**   1500 move 320 200
**   1600 click 320 200       press and release the left button
**   1600 rclick 320 200      the same with the right button
**   1700 down 100 100        press the left button only
**   1800 up 300 300
**   2000 key 41              press and release a key (HID usage number)
**   2500 shot menu.bmp       save the picture
**   3000 draw 0              do not display anything until "draw 1" (backend bench)
**   3000 mark battle         print what the time since the last mark went into (backend bench)
**   3000 sh ls -l            run a command and wait for it
**   9000 quit                close the window
**   9500 exit                end the process at once
**
** Lines are in order of time; empty lines and lines starting with # are ignored.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/input.h"
#include "null_internal.h"

static FILE *Script;
static int Opened;
static int HaveLine;
static uint64_t LineTime;
static char Command[16], Argument[256];

static HalEvent Queue[16];
static int Count, Next;
static unsigned Buttons;

static void Add(HalEventType type, int button, int x, int y, int key)
{
	HalEvent *event;

	if (Next == Count) {
		Next = Count = 0;
	}
	if (Count == (int)(sizeof(Queue) / sizeof(Queue[0]))) {
		return;
	}
	event = &Queue[Count++];
	memset(event, 0, sizeof(*event));
	event->type = type;
	event->button = button;
	event->x = x;
	event->y = y;
	event->key = key;
	if (type == HAL_EVENT_KEY_DOWN) {
		event->character = hal_key_to_char(key);
	}
}

static void Read_Line(void)
{
	char line[320];
	unsigned long ms;

	HaveLine = 0;
	while (Script && fgets(line, sizeof(line), Script)) {
		Argument[0] = '\0';
		if (line[0] != '#' && sscanf(line, "%lu %15s %255[^\r\n]", &ms, Command, Argument) >= 2) {
			LineTime = (uint64_t)ms * 1000;
			HaveLine = 1;
			return;
		}
	}
}

static void Execute(void)
{
	int x = 0, y = 0;

	sscanf(Argument, "%d %d", &x, &y);

	if (strcmp(Command, "move") == 0) {
		Add(HAL_EVENT_MOUSE_MOVE, 0, x, y, 0);
	} else if (strcmp(Command, "click") == 0 || strcmp(Command, "rclick") == 0) {
		int button = Command[0] == 'r' ? HAL_BUTTON_RIGHT : HAL_BUTTON_LEFT;
		Add(HAL_EVENT_MOUSE_MOVE, 0, x, y, 0);
		Add(HAL_EVENT_MOUSE_DOWN, button, x, y, 0);
		Add(HAL_EVENT_MOUSE_UP, button, x, y, 0);
	} else if (strcmp(Command, "down") == 0) {
		Add(HAL_EVENT_MOUSE_MOVE, 0, x, y, 0);
		Add(HAL_EVENT_MOUSE_DOWN, HAL_BUTTON_LEFT, x, y, 0);
	} else if (strcmp(Command, "up") == 0) {
		Add(HAL_EVENT_MOUSE_MOVE, 0, x, y, 0);
		Add(HAL_EVENT_MOUSE_UP, HAL_BUTTON_LEFT, x, y, 0);
	} else if (strcmp(Command, "key") == 0) {
		Add(HAL_EVENT_KEY_DOWN, 0, 0, 0, x);
		Add(HAL_EVENT_KEY_UP, 0, 0, 0, x);
	} else if (strcmp(Command, "shot") == 0) {
		if (!null_video_save(Argument)) {
			fprintf(stderr, "HAL_SCRIPT: cannot write %s\n", Argument);
		}
	} else if (strcmp(Command, "draw") == 0) {
		null_video_draw(x);
	} else if (strcmp(Command, "mark") == 0) {
		null_video_mark(Argument);
	} else if (strcmp(Command, "sh") == 0) {
		if (system(Argument) != 0) {
			fprintf(stderr, "HAL_SCRIPT: the command failed: %s\n", Argument);
		}
	} else if (strcmp(Command, "quit") == 0) {
		hal_post_quit();
	} else if (strcmp(Command, "exit") == 0) {
		exit(0);
	} else {
		fprintf(stderr, "HAL_SCRIPT: unknown command %s\n", Command);
	}
}

int hal_poll_event(HalEvent *event)
{
	if (!Opened) {
		const char *name = getenv("HAL_SCRIPT");

		Opened = 1;
		if (name) {
			Script = fopen(name, "r");
			if (!Script) {
				fprintf(stderr, "HAL_SCRIPT: cannot open %s\n", name);
			}
		}
		Read_Line();
		Add(HAL_EVENT_FOCUS_GAINED, 0, 0, 0, 0);
	}

	if (Next == Count && HaveLine && null_now_us() >= LineTime) {
		Execute();
		Read_Line();
	}
	if (Next < Count) {
		*event = Queue[Next++];
		if (event->type == HAL_EVENT_MOUSE_DOWN) {
			Buttons |= (unsigned)event->button;
		} else if (event->type == HAL_EVENT_MOUSE_UP) {
			Buttons &= ~(unsigned)event->button;
		}
		return 1;
	}

	event->type = HAL_EVENT_NONE;
	null_advance_us(100);
	return 0;
}

void hal_post_quit(void)
{
	Add(HAL_EVENT_QUIT, 0, 0, 0, 0);
}

unsigned hal_key_modifiers(void)
{
	return 0;
}

int hal_key_down(int key)
{
	(void)key;
	return 0;
}

unsigned hal_mouse_buttons(void)
{
	return Buttons;
}

/* US layout. */
int hal_key_to_char(int key)
{
	if (key >= 4 && key <= 29) {
		return 'a' + key - 4;
	}
	if (key >= 30 && key <= 38) {
		return '1' + key - 30;
	}
	switch (key) {
		case 39: return '0';
		case 40: return '\r';
		case 41: return 27;
		case 42: return '\b';
		case 43: return '\t';
		case 44: return ' ';
		case 45: return '-';
		case 54: return ',';
		case 55: return '.';
		default: return 0;
	}
}
