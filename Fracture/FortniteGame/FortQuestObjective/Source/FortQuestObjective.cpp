#include "pch.h"
#include "../Header/FortQuestObjective.h"

void FortQuestObjective::SendStatEvent(AFortPlayerControllerAthena* Controller, EFortQuestObjectiveStatEvent Event)
{
    UDataTable* Table = Runtime::Find<UDataTable>("/Game/Athena/Items/Quests/AthenaObjectiveStatXPTable.AthenaObjectiveStatXPTable");

    TArray<FName> RowNames;
    UDataTableFunctionLibrary::GetDataTableRowNames(Table, &RowNames);

    for (const FName& RowName : RowNames)
    {
        FFortQuestObjectiveStatXPTableRow RowData;
        if (UDataTableFunctionLibrary::GetDataTableRowFromName(Table, RowName, &RowData))
        {
            if (RowData.Type == Event)
            {
                RowData.MaxCount = RowData.MaxCount * 3; // triple xp cause these amounts are so low 
                
                Controller->XPComponent->TotalXpEarned += RowData.MaxCount;
                Controller->XPComponent->PlayerXp += RowData.MaxCount;
                Controller->XPComponent->MatchXp += RowData.MaxCount;
                
                FXPEventInfo XpEventInfo{};
                XpEventInfo.EventXpValue = RowData.MaxCount;
                XpEventInfo.RestedValuePortion = RowData.MaxCount;
                XpEventInfo.RestedXPRemaining = RowData.MaxCount;
                XpEventInfo.TotalXpEarnedInMatch = Controller->XPComponent->TotalXpEarned;
                XpEventInfo.SeasonBoostValuePortion = Controller->XPComponent->CachedSeasonMatchXpBoost;
                Controller->XPComponent->OnXPEvent(XpEventInfo);
                Controller->XPComponent->OnXpUpdated(Controller->XPComponent->CombatXp,
                    Controller->XPComponent->SurvivalXp,
                    Controller->XPComponent->MedalBonusXP,
                    Controller->XPComponent->ChallengeXp,
                    Controller->XPComponent->MatchXp,
                    Controller->XPComponent->TotalXpEarned);
            }
        }
    }
}