#include "pch.h"
#include "../Header/HTTP.h"

void* HTTP::DispatchRequest(void* a1, void* MCP, int)
{
    return DispatchRequestOriginal(a1, MCP, 3);
}

void HTTP::Init()
{
    Runtime::Hook(IMAGEBASE + 0x17FA850, DispatchRequest, (void**)&DispatchRequestOriginal);
}