#pragma once
#include "../framework.h"

namespace HTTP
{
    inline void* (*DispatchRequestOriginal)(void* a1, void* MCP, int);
    void* DispatchRequest(void* a1, void* MCP, int);

    void Init();
}