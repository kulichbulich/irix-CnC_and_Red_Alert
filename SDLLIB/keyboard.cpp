#include <ctype.h>
#include <string.h>

#include "hal/input.h"
#include "hal/time.h"

#include "keyboard.h"
#include "mouse.h"
#include "ww_win.h"

WWKeyboardClass::WWKeyboardClass() : MouseQX(0), MouseQY(0), Head(0), Tail(0)
{
    // clear buffer
    memset(Buffer, 0, sizeof(Buffer));
    memset(Characters, 0, sizeof(Characters));
}

bool WWKeyboardClass::Check(void)
{
    // poll for events, return key if any pressed
    Event_Loop();

    if(Head == Tail) return false;

    return Buffer[Head];
}

int WWKeyboardClass::Get(void)
{
	return Buff_Get();
}

bool WWKeyboardClass::Put(int key)
{
	int	temp = (Tail + 1) & 255;
	if(temp != Head)
	{
		Buffer[Tail] = (short)key;

		Tail = temp;
		return true;
	}
	return false;
}

int WWKeyboardClass::Room(void) const
{
	return 255 - ((Tail - Head) & 255);
}

bool WWKeyboardClass::Put_Key_Message(unsigned vk_key, bool release, unsigned modifiers)
{
	//
	// Note that we do not want to set the shift, ctrl and alt bits for Mouse keypresses as this
	// would be incompatible with the dos version.
	//
	// Caps lock and num lock don't count as shift. Otherwise hotkeys would do something else
	// as soon as num lock is on.
	//
	if (!Is_Mouse_Key(vk_key))
    {
		if (modifiers & HAL_MOD_SHIFT)
            vk_key |= WWKEY_SHIFT_BIT;

		if (modifiers & HAL_MOD_CTRL)
            vk_key |= WWKEY_CTRL_BIT;

		if (modifiers & HAL_MOD_ALT)
            vk_key |= WWKEY_ALT_BIT;
	}
	if (release)
        vk_key |= WWKEY_RLS_BIT;

	//
	// Finally use the put command to enter the key into the keyboard
	// system.
	//
	return Put(vk_key);
}

int WWKeyboardClass::To_ASCII(int num)
{
    if(num & WWKEY_RLS_BIT)
        return 0;

    // the character the key gave when it was last pressed with these modifiers
    int character = Characters[num & 0x7FF];

    if(!character)
    {
        character = hal_key_to_char(num & 0xFF);

        if(num & WWKEY_SHIFT_BIT)
            character = toupper(character);
    }

    return character;
}

void WWKeyboardClass::Clear(void)
{
    Head = Tail;
}

int WWKeyboardClass::Down(int key)
{
    // gadget uses this to poll mouse buttons
    switch(key)
    {
        case KN_LMOUSE:
            return (hal_mouse_buttons() & HAL_BUTTON_LEFT) != 0;
        case KN_RMOUSE:
            return (hal_mouse_buttons() & HAL_BUTTON_RIGHT) != 0;

        // either of the two keys
        case KN_LSHIFT:
            return (hal_key_modifiers() & HAL_MOD_SHIFT) != 0;
        case KN_LCTRL:
            return (hal_key_modifiers() & HAL_MOD_CTRL) != 0;
        case KN_LALT:
            return (hal_key_modifiers() & HAL_MOD_ALT) != 0;
    }

    if(Is_Mouse_Key(key))
        return 0;

    return hal_key_down(key & 0xFF);
}

bool WWKeyboardClass::Is_Mouse_Key(int key)
{
	key &= 0xFF;
	return key == VK_LBUTTON || key == VK_MBUTTON || key == VK_RBUTTON;
}

bool WWKeyboardClass::Event_Handler(const HalEvent &event)
{
    switch(event.type)
    {
        case HAL_EVENT_MOUSE_DOWN:
        case HAL_EVENT_MOUSE_UP:
        {
            int button = VK_LBUTTON;
            if(event.button == HAL_BUTTON_RIGHT)
                button = VK_RBUTTON;
            else if(event.button == HAL_BUTTON_MIDDLE)
                button = VK_MBUTTON;

            Update_Mouse_Pos(event.x, event.y);

            // a button without its position would garble all that follows
            if(Room() >= 3)
            {
                Put_Key_Message(button, event.type == HAL_EVENT_MOUSE_UP);
                Put(event.x);
                Put(event.y);
            }
            return true;
        }

        case HAL_EVENT_KEY_DOWN:
        case HAL_EVENT_KEY_UP:
            if(event.key <= 0 || event.key > 0xFF || Is_Mouse_Key(event.key))
                return true;

            if(event.character > 0 && event.character < 0x80)
            {
                int index = event.key;
                if(event.modifiers & HAL_MOD_SHIFT)
                    index |= WWKEY_SHIFT_BIT;
                if(event.modifiers & HAL_MOD_CTRL)
                    index |= WWKEY_CTRL_BIT;
                if(event.modifiers & HAL_MOD_ALT)
                    index |= WWKEY_ALT_BIT;
                Characters[index] = event.character;
            }

            Put_Key_Message(event.key, event.type == HAL_EVENT_KEY_UP, event.modifiers);
            return true;

        case HAL_EVENT_MOUSE_MOVE:
            Update_Mouse_Pos(event.x, event.y);
            return true;

        default:
            return false;
    }
}

int WWKeyboardClass::Buff_Get(void)
{
	while (!Check()) hal_sleep_ms(1);				    // wait for key in buffer
	int temp = Buffer[Head];						    // get key out of the buffer
	int newhead = Head;									// save off head for manipulation
	if (Is_Mouse_Key(temp))
    {								// if key is a mouse then
		MouseQX	= Buffer[(Head + 1) & 255];			//		get the x and y pos
		MouseQY	= Buffer[(Head + 2) & 255];			//		from the buffer
		newhead += 3;		  									//		adjust head forward
	}
    else
		newhead += 1;		  									//		adjust head forward
	
	newhead	&= 255;
	Head		 = newhead;
	return temp ;
}

static const struct {
	unsigned char Key;
	unsigned char Windows;
} WindowsKeys[] = {
	{VK_LBUTTON, 0x01}, {VK_RBUTTON, 0x02}, {VK_MBUTTON, 0x04},
	{VK_BACK, 0x08}, {VK_TAB, 0x09}, {VK_RETURN, 0x0D}, {VK_SHIFT, 0x10}, {VK_CONTROL, 0x11},
	{VK_MENU, 0x12}, {VK_PAUSE, 0x13}, {VK_CAPITAL, 0x14}, {VK_ESCAPE, 0x1B}, {VK_SPACE, 0x20},
	{VK_PRIOR, 0x21}, {VK_NEXT, 0x22}, {VK_END, 0x23}, {VK_HOME, 0x24},
	{VK_LEFT, 0x25}, {VK_UP, 0x26}, {VK_RIGHT, 0x27}, {VK_DOWN, 0x28}, {VK_SELECT, 0x29},
	{VK_SNAPSHOT, 0x2C}, {VK_INSERT, 0x2D}, {VK_DELETE, 0x2E}, {VK_0, 0x30}, {VK_NUMPAD0, 0x60},
	{VK_NUMPAD5, 0x0C},	// the same key without num lock
	{VK_MULTIPLY, 0x6A}, {VK_ADD, 0x6B}, {VK_SUBTRACT, 0x6D}, {VK_DECIMAL, 0x6E}, {VK_DIVIDE, 0x6F},
	{VK_NUMLOCK, 0x90}, {VK_SCROLL, 0x91},
	{VK_OEM_1, 0xBA}, {VK_OEM_PLUS, 0xBB}, {VK_OEM_COMMA, 0xBC}, {VK_OEM_MINUS, 0xBD},
	{VK_OEM_PERIOD, 0xBE}, {VK_OEM_2, 0xBF}, {VK_OEM_3, 0xC0}, {VK_OEM_4, 0xDB},
	{VK_OEM_5, 0xDC}, {VK_OEM_6, 0xDD}, {VK_OEM_7, 0xDE}
};

// keys with consecutive codes on both sides
static const struct {
	int Key;
	int Windows;
	int Count;
} WindowsRanges[] = {
	{VK_A, 'A', 26}, {VK_1, '1', 9}, {VK_NUMPAD1, 0x61, 9}, {VK_F1, 0x70, 12}
};

int Key_To_Windows(int key)
{
	int code = key & 0xFF;
	int bits = key & ~0xFF;

	for(const auto &range : WindowsRanges)
		if(code >= range.Key && code < range.Key + range.Count)
			return bits | (range.Windows + code - range.Key);

	for(const auto &entry : WindowsKeys)
		if(entry.Key == code)
			return bits | entry.Windows;

	return 0;
}

int Key_From_Windows(int code)
{
	int key = code & 0xFF;
	int bits = code & ~0xFF;

	for(const auto &range : WindowsRanges)
		if(key >= range.Windows && key < range.Windows + range.Count)
			return bits | (range.Key + key - range.Windows);

	for(const auto &entry : WindowsKeys)
		if(entry.Windows == key)
			return bits | entry.Key;

	return 0;
}
