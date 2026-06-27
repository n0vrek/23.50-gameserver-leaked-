#include "pch.h"

#include "Config.h"
#include "Engine/HTTP/Header/HTTP.h"
#include "Engine/NetDriver/Header/NetDriver.h"
#include "FortniteGame/AbilitySystemComponent/Header/AbilitySystemComponent.h"
#include "FortniteGame/BuildingSMActor/Header/BuildingSMActor.h"
#include "FortniteGame/FortGameModeAthena/Header/FortGameModeAthena.h"
#include "FortniteGame/FortInventory/Header/FortInventory.h"
#include "FortniteGame/FortPhysics/Header/FortPhysics.h"
#include "FortniteGame/FortPlayerController/Header/FortPlayerController.h"
#include "FortniteGame/FortPlayerPawn/Header/FortPlayerPawn.h"
#include "FortniteGame/FortSafeZone/Header/FortSafeZone.h"
#include "FortniteGame/BuildingContainer/Header/BuildingContainer.h"
#include "FortniteGame/FortAthenaAI/Header/FortAthenaAI.h"
#include "FortniteGame/FortGameSessionDedicated/Header/FortGameSessionDedicated.h"

FUIExtension UIExtension(EUIExtensionSlot slot = EUIExtensionSlot::Primary)
{
    FUIExtension extension{};
    extension.Slot = slot;
    return extension;
}

DWORD WINAPI Main(LPVOID)
{
#ifdef SERVER
    AllocConsole(); 
    FILE* File = nullptr;
    freopen_s(&File, "CONOUT$", "w+", stdout);
    freopen_s(&File, "CONOUT$", "w+", stderr);
    char buffer[100];
    time_t now = time(nullptr);
    tm localTime;
    localtime_s(&localTime, &now);
    strftime(buffer, sizeof(buffer), "Fracture | Preparing | Compiled at: %I:%M:%S %p", &localTime);
    SetConsoleTitleA(buffer);

    ULONG numNodes = 0;
    GetNumaHighestNodeNumber(&numNodes);
    
    GROUP_AFFINITY affinity = {0};
    if (GetNumaNodeProcessorMaskEx(0, &affinity)) {
        SetThreadGroupAffinity(GetCurrentThread(), &affinity, nullptr);
        
        HANDLE process = GetCurrentProcess();
        SetProcessAffinityMask(process, affinity.Mask);
    }
    
    MH_Initialize();
    Sleep(5000);			
    Memory::InitalizeScanner(GetModuleHandle(0));

    *(bool*)(IMAGEBASE + 0xEBD8A4C) = false; //for zonngster: this is GISClient which defines if the game is client 
    *(bool*)(IMAGEBASE + 0xEBD8A4C + 1) = true; // this is GISServer which defines if the game is server
    
    FortGameModeAthena::Init();
    NetDriver::Init();
    FortPlayerController::Init();
    FortPlayerPawn::Init();
    AbilitySystemComponent::Init();
    FortInventory::Init();
    HTTP::Init();
    BuildingSMActor::Init();
    FortSafeZone::Init();
    if (Config::bAIS)
    {
        FortAthenaAI::Init();
    } else
    {
        Runtime::Patch(IMAGEBASE + 0xA433BD4, 0xC3);
    }
    
    FortPhysics::Init();
    Runtime::Hook(IMAGEBASE + 0x870DD80, BuildingContainer::SpawnLoot);

    Runtime::Hook(IMAGEBASE + 0x9E2CC14, RetTrue); //KickPlayer
    Runtime::Hook(IMAGEBASE + 0x47C35AC, RetTrue); //WorldGetNetMode
    Runtime::Hook(IMAGEBASE + 0x47C1278, RetTrue); //UNetDriver::GetNetMode
    Runtime::Patch(IMAGEBASE + 0xA065C42 + 1, 0x85);
    Runtime::Patch(IMAGEBASE + 0x2CB0094, 0xC3);
    Runtime::Patch(IMAGEBASE + 0x6060C30, 0xC3); 
    Runtime::Patch(IMAGEBASE + 0x25F340C, 0xC3);
    Runtime::Patch(IMAGEBASE + 0x14CEF98, 0xC3);
    Runtime::Hook(IMAGEBASE + 0x8CC3934, FortGameSessionDedicated::Restart);
    Runtime::Patch(IMAGEBASE + 0x14CE7DC, 0xC3);
    Runtime::Hook(IMAGEBASE + 0x74481CC, RetTrue);

    // some ai shit below 
  //  Runtime::Patch(IMAGEBASE + 0x129ACF1, 0xEB);
//    Runtime::Patch(IMAGEBASE + 0xEB13A9, 0xE9);
    
    if (!Config::bUseGameSessions) UWorld::GetWorld()->OwningGameInstance->LocalPlayers.Remove(0);
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"open Asteria_Terrain", nullptr);
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"log LogFortUIDirector", nullptr);
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"log LogWindows", nullptr);
    UKismetSystemLibrary::ExecuteConsoleCommand(UWorld::GetWorld(), L"log LogFortSafeZoneIndicator", nullptr);

    if (Config::bUseGameSessions)
    {
        Runtime::Patch(IMAGEBASE + 0xA8D6D8C, 0xC3);
        Runtime::Patch(IMAGEBASE + 0xD4BD48, 0xC3);
        Runtime::Patch(IMAGEBASE + 0x195E58C, 0xC3);
        Runtime::Patch(IMAGEBASE + 0x6CCA914, 0xC3);
        Runtime::Patch(IMAGEBASE + 0xE1C2D8, 0xC3);
        Runtime::Patch(IMAGEBASE + 0x1AAA680, 0xC3);
        Runtime::Patch(IMAGEBASE + 0x8A96294, 0xC3);
        Runtime::Hook(IMAGEBASE + 0x1AE3358, RetTrue); //SpawnPlayActor
        Runtime::Hook(IMAGEBASE + 0x134A9A8, FortGameSessionDedicated::Get, (void**)&FortGameSessionDedicated::GetOG);
        Runtime::Patch(IMAGEBASE + 0x849C6E8, 0xC3); // AFortGameModeAthena::StartMatchAbandonProcess
        Runtime::Hook(IMAGEBASE + 0x635E320, FortGameSessionDedicated::UWorld_Listen);
        uint8_t jmp[3] = { 0xEB, 0x03, 0x90 }; // jmp +3, nop
        Runtime::PatchMulti(IMAGEBASE + 0x5F64632, jmp, 3); // Dedicated Server Ready!
        Runtime::Hook(IMAGEBASE + 0x17E10B0, FortGameSessionDedicated::GetGameSessionClass);
        Runtime::Hook(IMAGEBASE + 0x1E408A0, FortGameSessionDedicated::MatchmakingServicePerms);
        Runtime::Hook(IMAGEBASE + 0x8CC09E4, FortGameSessionDedicated::PauseBeaconRequests, (void**)&FortGameSessionDedicated::PauseBeaconRequestsOG);
        // ts is a 14.40 offset btw i just cba rn Runtime::Hook(IMAGEBASE + 0x2941E40, GameSessionRestart);
    }

/*    std::ofstream PlaylistsFile("Playlists.txt"); 

    if (PlaylistsFile.is_open())
    {
        auto AllObjects = GetAllObjectsOfClass<UFortPlaylist>(UFortPlaylist::StaticClass());

        for (int i = 0; i < AllObjects.Num(); ++i)
        {
            auto Object = AllObjects[i];

            auto UIDisplayName = Object->UIDisplayName;

            std::string PlaylistName = UIDisplayName.ToString();

            PlaylistsFile << std::format("[{}] {}\n", PlaylistName.c_str(), Object->Name.ToString().c_str());
        }
    }
    else
        std::cout << "Failed to open playlist file!\n"; */

    static std::chrono::time_point<std::chrono::steady_clock> DestroyAllBuildsStartTime;

    if (Config::GetSettings().bRespawning) 
    {
        static std::thread DestroyAllBuildsThread([&]() {
            while (true) 
            {
                if (DestroyAllBuildsStartTime.time_since_epoch().count() == 0) 
                {
                    DestroyAllBuildsStartTime = std::chrono::steady_clock::now();
                }

                auto ElapsedTime = std::chrono::steady_clock::now() - DestroyAllBuildsStartTime;
                if (std::chrono::duration_cast<std::chrono::minutes>(ElapsedTime).count() >= 5) 
                {
                    auto AllBuildingSMActors = TArray<AActor*>();
                    UGameplayStatics::GetAllActorsOfClass(UWorld::GetWorld(), ABuildingSMActor::StaticClass(), &AllBuildingSMActors);

                    for (int i = 0; i < AllBuildingSMActors.Num(); i++)
                    {
                        auto CurrentBuildingSMActor = Runtime::Cast<ABuildingSMActor>(AllBuildingSMActors[i]);

                        if (CurrentBuildingSMActor && 
                            (CurrentBuildingSMActor->IsActorBeingDestroyed() || 
                             !CurrentBuildingSMActor->IsPlayerBuilt())) 
                        {
                            continue;
                        }

                        CurrentBuildingSMActor->K2_DestroyActor();
                    }

                    AllBuildingSMActors.Free();
                    DestroyAllBuildsStartTime = std::chrono::time_point<std::chrono::steady_clock>();

                    UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>()->CurrentPlaylistInfo.BasePlaylist->RespawnType = EAthenaRespawnType::None;
                    UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>()->CurrentPlaylistInfo.OverridePlaylist->RespawnType = EAthenaRespawnType::None;
                    UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>()->OnRep_CurrentPlaylistInfo();
                    UWorld::GetWorld()->GameState->Cast<AFortGameStateAthena>()->DefaultGliderRedeployCanRedeploy = true;
                    
                    Config::SetConfig(Config::GetSettings().bRespawning, false);
                }

                std::this_thread::sleep_for(std::chrono::seconds(1)); 
            }
        });

        DestroyAllBuildsThread.detach(); 
    }
	
#endif

#ifdef CLIENT
    MH_Initialize();
    Sleep(12000);
    uint8_t Byte = 0xEB;
    Runtime::Hook(IMAGEBASE + 0x8E9930C, RetFalse); //loadingscreenfix
    Runtime::Patch((IMAGEBASE + 0x9F5FC12), Byte); //EncryptionPatch
    UEngine::GetEngine()->GameViewport->ViewportConsole = reinterpret_cast<UConsole*>(UGameplayStatics::SpawnObject(UConsole::StaticClass(), UEngine::GetEngine()->GameViewport));
    auto ArenaExtension = UIExtension();
    auto ShowdownExtension = UIExtension();
    auto AiKillsExtension = UIExtension(EUIExtensionSlot::Secondary);
    AiKillsExtension.WidgetClass.ObjectID.AssetPath.PackageName = UKismetStringLibrary::Conv_StringToName(L"/Game/Athena/HUD/AthenaAIKillsWidget.AthenaAIKillsWidget_C");
    AiKillsExtension.WidgetClass.ObjectID.AssetPath.AssetName = UKismetStringLibrary::Conv_StringToName(L"AthenaAIKillsWidget_C");
    ArenaExtension.WidgetClass.ObjectID.AssetPath.PackageName = UKismetStringLibrary::Conv_StringToName(L"/Game/UI/Competitive/Arena/ArenaScoringHUD");
    ArenaExtension.WidgetClass.ObjectID.AssetPath.AssetName = UKismetStringLibrary::Conv_StringToName(L"ArenaScoringHUD_C");
    ShowdownExtension.WidgetClass.ObjectID.AssetPath.PackageName = UKismetStringLibrary::Conv_StringToName(L"/Game/UI/Frontend/Showdown/ShowdownScoringHUD");
    ShowdownExtension.WidgetClass.ObjectID.AssetPath.AssetName = UKismetStringLibrary::Conv_StringToName(L"ShowdownScoringHUD_C");
    
    TArray<FUIExtension> ArenaExtensions, ShowdownExtensions;
    ArenaExtensions.Add(ArenaExtension);
    ShowdownExtensions.Add(ShowdownExtension);
    ShowdownExtensions.Add(AiKillsExtension);

    for (int32 i = 0; i < UObject::GObjects->Num(); i++)
        {
        auto Object = UObject::GObjects->GetByIndex(i);
        if (Object && Object->IsA<UFortPlaylistAthena>())
        {
            auto Name = Object->Name.ToString();
            if (Name.contains("Showdown"))
            {
                Object->Cast<UFortPlaylistAthena>()->UIExtensions = Name.contains("ShowdownAlt") ? ArenaExtensions : ShowdownExtensions;
            }
        }
    }
#endif

    return 0;
}

BOOL APIENTRY DllMain( HMODULE hModule, DWORD reason, LPVOID lpReserved)
{
    if (reason == 1)
        CreateThread(nullptr, 0, Main, nullptr, 0, nullptr);
    return TRUE;
}

