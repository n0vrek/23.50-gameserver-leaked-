#include "pch.h"
#include "NexaGame.h"

#include "../Classes/Tournament.h"

void NexaGame::TriggerPlacementUpdate()
{
    if (Nexa::Classes::PlacementScores.empty()) { // fallbacks to arena
        Nexa::Classes::PlacementScores = {
            {1, 30},
            {2, 25},
            {5, 15},
            {25, 10},
            {50, 5},
        };
    }

    AFortGameStateAthena* GameState = (AFortGameStateAthena*)(UWorld::GetWorld()->GameState);
    AFortGameModeAthena* GameMode = (AFortGameModeAthena*)(UWorld::GetWorld()->AuthorityGameMode);
    
    for (const auto& entry : Nexa::Classes::PlacementScores)
    {
        if (entry.first == GameState->PlayersLeft)
        {
            for (int i = 0; i < GameMode->AlivePlayers.Num(); i++)
            {
                GameMode->AlivePlayers[i]->ClientReportTournamentPlacementPointsScored(GameState->PlayersLeft, entry.second);
            }
            break;
        }
    }
}
