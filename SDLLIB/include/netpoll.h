#pragma once

// Replaces WSAAsyncSelect, which delivered network events through the Windows
// message loop: Event_Loop calls every registered function, which then fetches
// the packets that are waiting.

typedef void (*NetworkCallback)(void *data);

bool Network_Register_Poll(NetworkCallback callback, void *data);
void Network_Unregister_Poll(NetworkCallback callback, void *data);

void Network_Poll();
