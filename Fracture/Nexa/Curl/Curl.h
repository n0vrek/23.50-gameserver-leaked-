#pragma once
#include "../framework.h"

namespace Nexa::Curl
{
    void Delete(string, const char* = "Content-Type: application/json");
    string Get(string, const char* = nullptr, const char* = nullptr);
    string Post(string, string, const char* = nullptr, const char* = nullptr);
}