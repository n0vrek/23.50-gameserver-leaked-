#pragma once

#define WIN32_LEAN_AND_MEAN             // Exclude rarely-used stuff from Windows headers
// Windows Header Files
#include <windows.h>
#include <iostream>
#include <vector>
#include <memory>
#include <fstream>
#include <cstring>
#include <string>
#include <thread>
#include <random>
#include "SDK/SDK.hpp"
using namespace SDK;
using namespace std;
#include "Scanner/Scanner.h"
#include <MinHook.h>
#include "include/memcury.h"
#include "Runtime/Runtime.h"
#include <../Nexa/Libraries/curl/curl.h>
#include <../Nexa/Libraries/nlohmann/json.hpp>
using json = nlohmann::json;

//#define IMAGEBASE *(uint64_t*)(__readgsqword(0x60) + 0x10);

#define check(expr)                                                         \
    do {                                                                    \
        if (!(expr)) {                                                      \
            std::cerr << "Check failed: " << #expr << "\n"                  \
                      << "  File: " << __FILE__ << "\n"                     \
                      << "  Line: " << __LINE__ << "\n"                     \
                      << "  Function: " << __func__ << std::endl;           \
            std::abort();                                                   \
        }                                                                   \
    } while (0)


#define check(expr) ((void)0)

template <typename T>
constexpr const T& Min(const T& A, const T& B)
{
	return (A <= B) ? A : B;
}

template <typename T>
constexpr const T& Max(const T & A, const T & B)
{
	return (A >= B) ? A : B;
}

template <typename T>
constexpr const T& Clamp(const T& Value, const T& Min, const T& Max)
{
	return (Value < Min) ? Min : (Value > Max) ? Max : Value;
}

template <typename T, typename U>
constexpr auto Lerp(const T& A, const T& B, const U& Alpha) -> decltype(A + (B - A) * Alpha)
{
	return A + (B - A) * Alpha;
}

static int RetTrue()
{
	return 1;
}

static int RetFalse()
{
	return 0;
}

static void Return()
{
	return;
}

enum ELogLevel
{
	Fatal=0,
	Log = 1,
	Verbose = 2,
	VeryVerbose=3,
};

struct FLogCategory
{
	std::string LoggerName;
	ELogLevel LogLevel;
};

static std::wstring ToString(ELogLevel Verbosity) {
	switch (Verbosity) {
	case Fatal:
		return L"Fatal";
	case Log:
		return L"Log";
	case Verbose:
		return L"Verbose";
	case VeryVerbose:
		return L"VeryVerbose";
	}
}

inline void Log_Internal(FLogCategory LogCategory, ELogLevel Verbosity, const wchar_t* Format, ...) {
	if ((int)Verbosity > (int)(LogCategory.LogLevel))
		return;
	wchar_t wbuffer[2048];
	va_list args;
	va_start(args, Format);
	vswprintf(wbuffer, sizeof(wbuffer) / sizeof(wchar_t), Format, args);
	va_end(args);
	std::wstring CategoryName = std::wstring(LogCategory.LoggerName.begin(), LogCategory.LoggerName.end());
	std::wcout << L"[" << GetCurrentTime() << L"]"
		<< CategoryName << L": " << ToString(Verbosity)
		<< L": " << wbuffer << L"\n";
}

#define DefineLogCategory(LoggerName) \
inline FLogCategory LogCategory__##LoggerName = FLogCategory(#LoggerName, ELogLevel::Log);

#define UE_LOG(LoggerName, LogLevel, Format, ...) \
Log_Internal(LogCategory__##LoggerName, ELogLevel::##LogLevel, Format, ##__VA_ARGS__);

DefineLogCategory(LogNetTraffic);
DefineLogCategory(LogNet);

#define Log(...) do { \
char buffer[1024]; \
snprintf(buffer, sizeof(buffer), __VA_ARGS__); \
printf("[Fracture] %s (%s:%d) --> %s\n", __func__, __FILE__, __LINE__, buffer); \
} while(0)

#define DefUHookOg(_Name) static inline void (*_Name##OG)(UObject*, FFrame&); static void _Name(UObject*, FFrame&);
#define DefHookOg(_Rt, _Name, ...) static inline _Rt (*_Name##OG)(##__VA_ARGS__); static _Rt _Name(##__VA_ARGS__);
#define callOG(_Tr, _Fn, _Th, ...) ([&](){ _Fn->ExecFunction = (UFunction::FNativeFuncPtr) _Th##OG; _Tr->_Th(##__VA_ARGS__); _Fn->ExecFunction = (UFunction::FNativeFuncPtr) _Th; })()