// more portable replacements for winstub

#include "function.h"

#include "ww_win.h"

#include "hal/endian.h"
#include "hal/input.h"
#include "hal/time.h"

bool ReadyToQuit = 0;

void Focus_Loss(void);
void Focus_Restore(void);

void VQA_ResumeAudio(void);

void CCDebugString (char const *string)
{
}

void Check_For_Focus_Loss(void)
{
	if(!GameInFocus)
	{
		Event_Loop();
		hal_sleep_ms(10);
		if(GameInFocus)
			VQA_ResumeAudio();
	}
}
void Memory_Error_Handler(void)
{
	VisiblePage.Clear();
	Set_Palette(GamePalette);
	while (Get_Mouse_State()) {Show_Mouse();};
	CCMessageBox().Process("Error - out of memory.", "Abort");

	exit(0);
}

#define WINDOW_NAME "Command & Conquer"

void Create_Main_Window(HANDLE instance, int command_show, int width, int height)
{
	if(!Open_Main_Window(WINDOW_NAME, width, height))
		exit(EXIT_FAILURE);

	//Audio_Focus_Loss_Function = &Focus_Loss;
	Misc_Focus_Loss_Function = &Focus_Loss;
	Misc_Focus_Restore_Function = &Focus_Restore;
	//Gbuffer_Focus_Loss_Function = &Focus_Loss;
}

void App_Event_Handler(const HalEvent &event)
{
	switch(event.type)
	{
		case HAL_EVENT_FOCUS_GAINED:
			GameInFocus = true;
			Focus_Restore();
			break;

		case HAL_EVENT_FOCUS_LOST:
			GameInFocus = false;
			Focus_Loss();
			break;

		case HAL_EVENT_QUIT:
			Prog_End();
			VisiblePage.Un_Init();
			HiddenPage.Un_Init();
			fflush(stdout);

			exit(0);
			break;

		default:
			Kbd.Event_Handler(event);
			break;
	}
}

// CRC.ASM in WIN32LIB
// (re-implemented in RA)
extern "C" long Calculate_CRC(void *buffer, long length)
{
	if(!length)
		return 0;

	uint32_t crc = 0;
	auto ptr8 = (uint8_t *)buffer;

	// The original adds little-endian words. The buffer need not be aligned.
	// A buffer shorter than four bytes has only the remainder.
	for(auto len32 = length >> 2; len32 > 0; len32--)
	{
		crc = (crc << 1 | crc >> 31) + hal_get_le32(ptr8);
		ptr8 += 4;
	}

	int remainder = length & 3;
	if(remainder)
	{
		uint32_t tmp = 0;
		int i;
		for(i = 0; i < remainder; i++)
			tmp = tmp >> 8 | *ptr8++ << 24;
		for(; i < 4; i++)
			tmp = tmp >> 8 | tmp << 24;

		crc = (crc << 1 | crc >> 31) + tmp;
	}

	return crc;
}

// SHAKESCR.ASM in WIN32LIB
// based on Shake_The_Screen in RA's conquer.cpp
void Shake_Screen(int shakes)
{
	shakes += shakes;

	Hide_Mouse();
	SeenBuff.Blit(HidPage);
	int oldyoff = 0;
	int newyoff = 0;
	while(shakes--) {
		int x = TickCount.Time();

		do {
			newyoff = Sim_Random_Pick(0,2) - 1;
		} while (newyoff == oldyoff);
		switch (newyoff) {
			case -1:
				HidPage.Blit(SeenBuff, 0,2, 0,0, 640,398);
				break;
			case 0:
				HidPage.Blit(SeenBuff);
				break;
			case 1:
				HidPage.Blit(SeenBuff, 0,0, 0,2, 640,398);
				break;
		}
#ifdef PORTABLE
		while (x == TickCount.Time()) Video_End_Frame();
#else
		while (x == TickCount);
#endif
	}

	HidPage.Blit(SeenBuff);
	Show_Mouse();
}