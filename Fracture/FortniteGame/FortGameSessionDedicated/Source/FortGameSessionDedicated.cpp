#include "pch.h"

#include "../Header/FortGameSessionDedicated.h"

UClass** FortGameSessionDedicated::GetGameSessionClass(AFortGameModeAthena* GameMode, UClass** ClassRet)
{
    *ClassRet = AFortGameSessionDedicatedAthena::StaticClass();
    return ClassRet;
}

const wchar_t* FortGameSessionDedicated::Get()
{
    static auto cmdLine = wstring(GetOG()) + L" -AllowAllPlaylistsInShipping -EnableMMS";
    return cmdLine.c_str(); // -EnableMMS may work for backfill?
}

void FortGameSessionDedicated::Restart(void*)
{
    TerminateProcess(GetCurrentProcess(), 1);
}

bool FortGameSessionDedicated::UWorld_Listen()
{
    static void* (*GetWorldContextFromObject)(UEngine*, UWorld*) = decltype(GetWorldContextFromObject)(IMAGEBASE + 0xE1FF14);
    void* WorldContext = GetWorldContextFromObject(UEngine::GetEngine(), UWorld::GetWorld());
    static UNetDriver* (*CreateNetDriver_Local)(UEngine*, void*, FName) = decltype(CreateNetDriver_Local)(IMAGEBASE + 0x1AE8DD8);
    FName GameNetDriver = SDK::UKismetStringLibrary::Conv_StringToName(L"GameNetDriver");
    UWorld::GetWorld()->NetDriver = CreateNetDriver_Local(UEngine::GetEngine(), WorldContext, GameNetDriver);

    if (UWorld::GetWorld()->NetDriver)
    {
        UWorld::GetWorld()->NetDriver->NetDriverName = GameNetDriver;
        UWorld::GetWorld()->NetDriver->World = UWorld::GetWorld();
        FURL URL{};
        URL.Port = 7777;
        static bool (*InitListen)(UNetDriver*, UWorld*, FURL, bool, FString) = decltype(InitListen)(IMAGEBASE + 0x70510AC);
        InitListen(UWorld::GetWorld()->NetDriver, UWorld::GetWorld(), URL, false, {});
        static void (*SetWorld)(UNetDriver*, UWorld*) = decltype(SetWorld)(IMAGEBASE + 0x1AEAC94);
        SetWorld(UWorld::GetWorld()->NetDriver, UWorld::GetWorld());
        for (int i = 0; i < UWorld::GetWorld()->LevelCollections.Num(); i++)
        {
            UWorld::GetWorld()->LevelCollections[i].NetDriver = UWorld::GetWorld()->NetDriver;
        }

        char buffer[100];
        time_t now = time(nullptr);
        tm localTime;
        localtime_s(&localTime, &now);
        strftime(buffer, sizeof(buffer), "Fracture | Listening on Port: 7777 | Compiled at: %I:%M:%S %p", &localTime);
        SetConsoleTitleA(buffer);
    }
    
    return true;
}

FServicePermissionsMcp* FortGameSessionDedicated::MatchmakingServicePerms(int64, int64)
{
    static FServicePermissionsMcp* ServicePerms = nullptr;
    if (!ServicePerms)
    {
        ServicePerms = new FServicePermissionsMcp{ .Id = L"ec684b8c687f479fadea3cb2ad83f5c6" };
    }
    
    return ServicePerms;
}

void FortGameSessionDedicated::PauseBeaconRequests(AOnlineBeaconHost* Beacon, bool)
{
    return PauseBeaconRequestsOG(Beacon, false);
}
