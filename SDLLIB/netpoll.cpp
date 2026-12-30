#include <stddef.h>

#include "netpoll.h"

struct NetworkPoll
{
    NetworkCallback callback;
    void *data;
};

// Not a container: global objects unregister in their destructors, when a container
// could have been destroyed already.
static NetworkPoll Polls[8];
static const int MaxPolls = sizeof(Polls) / sizeof(Polls[0]);

bool Network_Register_Poll(NetworkCallback callback, void *data)
{
    int free_slot = -1;

    if(!callback)
        return false;

    for(int i = 0; i < MaxPolls; i++)
    {
        if(!Polls[i].callback)
        {
            if(free_slot < 0)
                free_slot = i;
        }
        else if(Polls[i].callback == callback && Polls[i].data == data)
            return false;
    }

    if(free_slot < 0)
        return false;

    Polls[free_slot].callback = callback;
    Polls[free_slot].data = data;
    return true;
}

void Network_Unregister_Poll(NetworkCallback callback, void *data)
{
    for(int i = 0; i < MaxPolls; i++)
    {
        if(Polls[i].callback == callback && Polls[i].data == data)
            Polls[i].callback = NULL;
    }
}

void Network_Poll()
{
    // a callback may remove itself
    for(int i = 0; i < MaxPolls; i++)
    {
        if(Polls[i].callback)
            Polls[i].callback(Polls[i].data);
    }
}
