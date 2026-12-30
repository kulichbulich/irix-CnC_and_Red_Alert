#include <stdio.h>
#include <string.h>

#include "hal/input.h"
#include "hal/time.h"
#include "hal/video.h"

#include "ww_win.h"
#include "netpoll.h"
#include "gbuffer.h"

unsigned int WinX;
unsigned int WinY;
unsigned int Window;

int Change_Window(int windnum)
{
    printf("%s\n", __func__);
    return 0;
}

static int WindowScale = 1;

bool Set_Window_Scale(const char *text)
{
    static const char *const scales[] = {"1", "2", "4", "8", "16"};

    for(int i = 0; i < 5; i++)
    {
        if(strcmp(text, scales[i]) == 0)
        {
            WindowScale = 1 << i;
            return true;
        }
    }
    return false;
}

bool Open_Main_Window(const char *title, int width, int height)
{
    if(!hal_video_open(title, width, height, WindowScale))
    {
        fprintf(stderr, "Cannot open the window: %s\n", hal_last_error());
        return false;
    }

    // the games only test it
    static int window;
    MainWindow = &window;
    return true;
}

void Event_Loop()
{
    // this is replacing WSAAsyncSelect, which would send through the windows event loop
    Network_Poll();

    HalEvent event;
    while(hal_poll_event(&event))
        App_Event_Handler(event);

    // something was drawn and nobody called Video_End_Frame
    if(WindowBuffer)
        WindowBuffer->Present_If_Late();
}

void Video_End_Frame()
{
    // Many loops do nothing but call this until some time has passed. Don't use
    // the whole CPU for that.
    if(!WindowBuffer || !WindowBuffer->Present())
        hal_sleep_ms(1);

    Event_Loop();
}

void Send_Quit()
{
    hal_post_quit();
}
