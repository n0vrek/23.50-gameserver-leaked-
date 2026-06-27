#include "pch.h"
#include "../Header/FortSafeZone.h"

#include "../../../Config.h"
#include "../../FortQuestObjective/Header/FortQuestObjective.h"

void FortSafeZone::StartNewSafeZonePhase(AFortGameModeAthena* GameMode, int a2)
{
	AFortGameStateAthena* GameState = (AFortGameStateAthena*)GameMode->GameState;
	AFortSafeZoneIndicator* Indicator = GameMode->SafeZoneIndicator;
	
	int32 Phase = Indicator->CurrentPhase;
	
	const float Time = (float)UGameplayStatics::GetTimeSeconds(GameState);
	const float ServerTime = GameState->ServerWorldTimeSecondsDelta + Time;
	
	if (!Phases.IsValidIndex(Phase)) return;
	
	FFortSafeZonePhaseInfo PrevPhase = Phases[Phase];
	
	Indicator->PreviousCenter = FVector_NetQuantize100(PrevPhase.Center);
	Indicator->PreviousRadius = PrevPhase.Radius;
	
	Phase++;
	
	FFortSafeZonePhaseInfo NextPhase = Phases[Phase];

	float Damage = 1.f;
	switch (Phase)
	{
	case 4:
		Damage = 2.f;
		break;
	case 5:
		Damage = 2.f;
		break;
	case 6:
		Damage = 5.f;
		break;
	case 7:
		Damage = 8.f;
		break;
	case 8:
		Damage = 10.f;
		break;
	case 9:
		Damage = 10.f;
		break;
	default:
		Damage = 1.f;
		break;
	}
	
	Indicator->NextCenter = FVector_NetQuantize100(NextPhase.Center);
	Indicator->NextRadius = NextPhase.Radius;
	Indicator->SafeZoneStartShrinkTime = ServerTime + NextPhase.WaitTime;
	Indicator->SafeZoneFinishShrinkTime = Indicator->SafeZoneStartShrinkTime + NextPhase.ShrinkTime;
	Indicator->CurrentPhase = Phase;
	
	Indicator->CurrentDamageInfo.Damage = Damage;
	Indicator->CurrentDamageInfo.bPercentageBasedDamage = false;
	
	//Indicator->OnRep_CurrentPhase();
}

void FortSafeZone::InitialSafeZone(AFortGameModeAthena* GameMode)
{
	AFortGameStateAthena* GameState = (AFortGameStateAthena*)GameMode->GameState;
	
	if (GameMode->SafeZoneIndicator) return InitialSafeZoneOG(GameMode);
	
	UClass* IndicatorClass = GameMode->SafeZoneIndicatorClass;
	AFortSafeZoneIndicator* Indicator = Runtime::SpawnActor<AFortSafeZoneIndicator>(IndicatorClass, FVector{});
	
	if (!Indicator) return InitialSafeZoneOG(GameMode);
	
	FFortSafeZoneDefinition Definition = GameState->MapInfo->SafeZoneDefinition;
	float ZoneCount = Runtime::ScalableFloat(Definition.Count, 0);
	
	if (Phases.IsValid()) Phases.Free();
	
	const float Time = (float)UGameplayStatics::GetTimeSeconds(GameState);
	const float ServerTime = GameState->ServerWorldTimeSecondsDelta + Time;
	
	for (float i = 0; i < ZoneCount; i++)
	{
		FFortSafeZonePhaseInfo Phase{};
		
		Phase.Radius = Runtime::ScalableFloat(Definition.Radius, i);
		Phase.WaitTime = Runtime::ScalableFloat(Definition.WaitTime, i);
		Phase.ShrinkTime = Runtime::ScalableFloat(Definition.ShrinkTime, i);
		Phase.PlayerCap = (int)Runtime::ScalableFloat(Definition.PlayerCapSolo, i);
		Phase.DamageInfo = FFortSafeZoneDamageInfo();
		Phase.DamageInfo.Damage = 1.f;
		Phase.DamageInfo.bPercentageBasedDamage = false;
		Phase.TimeBetweenStormCapDamage = 1;
		Phase.StormCapDamagePerTick = 1;
		Phase.StormCampingIncrementTimeAfterDelay = 1;
		Phase.StormCampingInitialDelayTime = 1;
		Phase.MegaStormGridCellThickness = (int)Runtime::ScalableFloat(Definition.MegaStormGridCellThickness, i);
		
		Phase.Center = GameMode->SafeZoneLocations[i];
		
		Phases.Add(Phase);
		Indicator->PhaseCount++;
	}
	
	Indicator->OnRep_PhaseCount();
	Indicator->SetSafeZonePhases(Phases);
	
	int32 CurrentPhase = Config::GetSettings().bLateGame ? 3 : 0;
	Indicator->SafeZoneStartShrinkTime = ServerTime + Phases[CurrentPhase].WaitTime;
	Indicator->SafeZoneFinishShrinkTime = Indicator->SafeZoneStartShrinkTime + Phases[CurrentPhase].ShrinkTime;
	Indicator->CurrentPhase = CurrentPhase;
	
	Indicator->OnRep_CurrentPhase();
	
	GameState->GamePhaseStep = EAthenaGamePhaseStep::StormHolding;
	GameMode->SafeZoneIndicator = Indicator;
	GameState->SafeZoneIndicator = Indicator;
	
	GameState->OnRep_SafeZoneIndicator();
	
	return InitialSafeZoneOG(GameMode);
}
void FortSafeZone::UpdateNewSafeZonePhase(AFortGameModeAthena* GameMode)
{
	if (Config::GetSettings().bStopZones)
	{
		GameMode->bSafeZonePaused = true;
		return UpdateNewSafeZonePhaseOG(GameMode);
	}

	if (GameMode->bSafeZoneActive &&
		UGameplayStatics::GetTimeSeconds(GameMode) >= GameMode->SafeZoneIndicator->SafeZoneFinishShrinkTime &&
		!GameMode->bSafeZonePaused)
	{
		int32 nextPhase = GameMode->SafeZoneIndicator->CurrentPhase + 1;

		if (Phases.IsValidIndex(nextPhase)) {
			StartNewSafeZonePhase(GameMode, nextPhase);
		}
	}

	for (auto& PlayerController : GameMode->AlivePlayers)
	{
		if (!PlayerController || !PlayerController->IsA<AFortPlayerControllerAthena>()) continue;

		FortQuestObjective::SendStatEvent(PlayerController, EFortQuestObjectiveStatEvent::StormPhase);
	}
	
	return UpdateNewSafeZonePhaseOG(GameMode);
}


void FortSafeZone::Init()
{
	Runtime::Hook(IMAGEBASE + 0x849AB68, 
		FortSafeZone::InitialSafeZone, 
		(void**)&FortSafeZone::InitialSafeZoneOG);
	Runtime::Hook(IMAGEBASE+ 0x848DCC4, 
		FortSafeZone::StartNewSafeZonePhase);
	Runtime::Hook(IMAGEBASE + 0x849ED64, 
		FortSafeZone::UpdateNewSafeZonePhase, 
		(void**)&FortSafeZone::UpdateNewSafeZonePhaseOG); 
}
