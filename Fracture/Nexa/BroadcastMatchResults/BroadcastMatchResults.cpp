#include "pch.h"
#include "BroadcastMatchResults.h"

#include "../Nexa.h"
#include "../NexaAuth.h"
#include "../NexaHelpers.h"
#include "../Curl/Curl.h"

// idk why i typed blah object but i did

void Nexa::BroadcastMatchResults(AFortPlayerControllerAthena* Controller, AFortPlayerStateAthena* PlayerState, FPlaylistData PlaylistData, AFortGameModeAthena* GameMode)
{
    AFortGameStateAthena* GameState = static_cast<AFortGameStateAthena*>(UWorld::GetWorld()->GameState);
    std::string AccountID = Nexa::Helpers::GetAccountID(PlayerState);

    json Payload;

    // player controller object
    Payload["FortPlayerControllerAthena"]["XPComponent"]["TotalXpEarned"] = Controller->XPComponent->TotalXpEarned;
    Payload["FortPlayerControllerAthena"]["MatchReport"]["Place"] = Controller->MatchReport->TeamStats.Place;
    Payload["FortPlayerControllerAthena"]["MatchReport"]["TotalPlayers"] = Controller->MatchReport->TeamStats.TotalPlayers;

    // player state object 
    Payload["FortPlayerStateAthena"]["KillScore"] = PlayerState->KillScore;
    Payload["FortPlayerStateAthena"]["TeamKillScore"] = PlayerState->TeamKillScore;
    Payload["FortPlayerStateAthena"]["DeathInfo"]["DeathCause"] = PlayerState->DeathInfo.DeathCause;
    Payload["FortPlayerStateAthena"]["DeathInfo"]["DeathLocation"]["X"] = PlayerState->DeathInfo.DeathLocation.X;
    Payload["FortPlayerStateAthena"]["DeathInfo"]["DeathLocation"]["Y"] = PlayerState->DeathInfo.DeathLocation.Y;
    Payload["FortPlayerStateAthena"]["DeathInfo"]["DeathLocation"]["Z"] = PlayerState->DeathInfo.DeathLocation.Z;

    // playlist object 
    Payload["PlaylistData"]["PlaylistName"] = PlaylistData.PlaylistName.ToString().c_str();
    if (PlaylistData.TournamentId.IsValid())
    {
        Payload["PlaylistData"]["TournamentId"] = PlaylistData.TournamentId.ToString().c_str();
        Payload["PlaylistData"]["EventWindowId"] = PlaylistData.EventWindowId.ToString().c_str();
    }

    // game mode object 
    Payload["FortGameModeAthena"]["bSafeZonePaused"] = GameMode->bSafeZonePaused;
    Payload["FortGameStateAthena"]["GamePhase"] = std::map<EAthenaGamePhase, std::string>{
        {EAthenaGamePhase::None, "EAthenaGamePhase::None"},
        {EAthenaGamePhase::Setup, "EAthenaGamePhase::Setup"},
        {EAthenaGamePhase::Warmup, "EAthenaGamePhase::Warmup"},
        {EAthenaGamePhase::Aircraft, "EAthenaGamePhase::Aircraft"},
        {EAthenaGamePhase::SafeZones, "EAthenaGamePhase::SafeZones"},
        {EAthenaGamePhase::EndGame, "EAthenaGamePhase::EndGame"},
    }.contains(GameState->GamePhase) ? std::map<EAthenaGamePhase, std::string>{
        {EAthenaGamePhase::None, "EAthenaGamePhase::None"},
        {EAthenaGamePhase::Setup, "EAthenaGamePhase::Setup"},
        {EAthenaGamePhase::Warmup, "EAthenaGamePhase::Warmup"},
        {EAthenaGamePhase::Aircraft, "EAthenaGamePhase::Aircraft"},
        {EAthenaGamePhase::SafeZones, "EAthenaGamePhase::SafeZones"},
        {EAthenaGamePhase::EndGame, "EAthenaGamePhase::EndGame"},
    }[GameState->GamePhase] : "Unknown";
    
    // nexa object 
    Payload["Nexa"]["StartingPlayers"] = Nexa::StartingPlayers ? Nexa::StartingPlayers : 0;
    Payload["Nexa"]["AccountId"] = AccountID;
    
    std::string endpoint = "http://147.93.1.220/nxa/server/api/v1/" + GameState->GameSessionId.ToString() + "/BroadcastMatchRewards";

    static std::vector<std::thread> activeThreads;
    for (auto& thread : activeThreads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    
    std::thread t([endpoint, Payload]() {
        int r = 3;
        while (r > 0) {
            string authHeader = "Authorization: Basic " + NexaAuth::NexaAuthToken;

            string res = Curl::Post(endpoint, Payload.dump(), "Content-Type: application/json", authHeader.c_str());
            if (!res.empty()) {
                break;
            }
            --r;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    });
    activeThreads.push_back(std::move(t));
}
