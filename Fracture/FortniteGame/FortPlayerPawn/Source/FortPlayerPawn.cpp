#include "pch.h"
#include "../Header/FortPlayerPawn.h"

#include "../../FortInventory/Header/FortInventory.h"

void FortPlayerPawn::ServerAcknowledgePossesion(AFortPlayerControllerAthena* PlayerController, APawn* PawnToAcknowledge)
{
    PlayerController->AcknowledgedPawn = PawnToAcknowledge;
    
    auto PlayerState = Runtime::Cast<AFortPlayerStateAthena>(PlayerController->PlayerState);
    PlayerState->HeroType = PlayerController->CosmeticLoadoutPC.Character == nullptr ? nullptr : PlayerController->CosmeticLoadoutPC.Character->HeroDefinition;
    
    UFortKismetLibrary::UpdatePlayerCustomCharacterPartsVisualization(PlayerState);
}

void FortPlayerPawn::MovingEmoteStopped(AFortPawn* Pawn)
{
    Pawn->bMovingEmote = false;
    Pawn->bMovingEmoteSkipLandingFX = false;
    Pawn->bMovingEmoteForwardOnly = false;
    Pawn->bMovingEmoteFollowingOnly = false;
    return MovingEmoteStoppedOG(Pawn);
}

void FortPlayerPawn::ServerSendZiplineState(AFortPlayerPawnAthena* Pawn, FZiplinePawnState State)  
{
    std::cout << "ServerSendZiplineState\n" << std::endl;
    if (!Pawn) return;
    Pawn->ZiplineState = State;

    auto Zipline = Pawn->GetActiveZipline();

    ((void (*)(AFortPlayerPawn*))(IMAGEBASE + 0x8DFB224))(Pawn);

    if (State.bJumped)
    {
        auto Velocity = Pawn->CharacterMovement->Velocity;
        auto VelocityX = Velocity.X * -0.5f;
        auto VelocityY = Velocity.Y * -0.5f;
        auto VelocityZ = Velocity.Z * -0.5f;
        Pawn->LaunchCharacterJump({ VelocityX >= -750 ? fminf(VelocityX, 750) : -750, VelocityY >= -750 ? fminf(VelocityY, 750) : -750, 1200 }, false, false, true, true);
    }
    
    static auto ZipLineClass = Runtime::StaticFindObject<UClass>("/Ascender/Gameplay/Ascender/B_Athena_Zipline_Ascender.B_Athena_Zipline_Ascender_C");
    if (auto Ascender = Zipline->Cast<AFortAscenderZipline>(ZipLineClass))
    {
        TWeakObjectPtr<AFortPlayerPawn> PawnUsingHandle{};
        PawnUsingHandle.ObjectIndex = -1;
        Ascender->PawnUsingHandle = PawnUsingHandle;
        Ascender->PreviousPawnUsingHandle = Pawn;
        Ascender->OnRep_PawnUsingHandle();
    }
}

static void (*TeleportPlayerPawnOriginal)(UObject* Context, FFrame& Stack, void* Ret);

void FortPlayerPawn::TeleportPlayerPawnHook(UObject* Context, FFrame& Stack, void* Ret)
{
    printf("Teleported PlayerPawn!\n");

    UObject* WorldContextObject = nullptr;
    AFortPlayerPawn* PlayerPawn = nullptr;
    FVector DestLocation;
    FRotator DestRotation;
    bool bIgnoreCollision = false;
    bool bIgnoreSupplementalKillVolumeSweep = false;

    Stack.StepCompiledIn(&WorldContextObject);
    Stack.StepCompiledIn(&PlayerPawn);
    Stack.StepCompiledIn(&DestLocation);
    Stack.StepCompiledIn(&DestRotation);
    Stack.StepCompiledIn(&bIgnoreCollision);
    Stack.StepCompiledIn(&bIgnoreSupplementalKillVolumeSweep);

    bool bSuccess = false;
    if (PlayerPawn)
    {
        bSuccess = PlayerPawn->K2_TeleportTo(DestLocation, DestRotation);
    }

    *static_cast<bool*>(Ret) = true;
}

void FortPlayerPawn::ServerHandlePickupInfo(AFortPlayerPawn* Pawn, AFortPickup* Pickup, FFortPickupRequestInfo Params)
{
    if (!Pawn || !Pickup || Pickup->bPickedUp)
        return;
    
    auto PlayerController = (AFortPlayerControllerAthena*)Pawn->Controller;

    AFortInventory* Inventory = nullptr;

    if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
    {
        Inventory = Controller->Inventory;
    }

    if (!Inventory) Inventory = PlayerController->WorldInventory;

	
    if ((Params.bTrySwapWithWeapon || Params.bUseRequestedSwap) && Pawn->CurrentWeapon && FortInventory::GetQuickbar(Pawn->CurrentWeapon->WeaponData) == EFortQuickBars::Primary && FortInventory::GetQuickbar(Pickup->PrimaryPickupItemEntry.ItemDefinition) == EFortQuickBars::Primary)
    {
        auto SwapEntry = Inventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry)
            { return entry.ItemGuid == Params.SwapWithItem; });
        if (!Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
        {
            PlayerController->SwappingItemDefinition = (UFortWorldItemDefinition*)SwapEntry;
        }
    }
    
    Pawn->IncomingPickups.Add(Pickup);
    Pickup->PickupLocationData.bPlayPickupSound = Params.bPlayPickupSound;
    Pickup->PickupLocationData.FlyTime = 0.4f;
    Pickup->PickupLocationData.ItemOwner = Pawn;
    Pickup->PickupLocationData.PickupGuid = Pickup->PrimaryPickupItemEntry.ItemGuid;
    Pickup->PickupLocationData.PickupTarget = Pawn;
    Pickup->OnRep_PickupLocationData();
    Pickup->bPickedUp = true;
    Pickup->OnRep_bPickedUp();
}

void FortPlayerPawn::InternalPickup(AFortPlayerControllerAthena* PlayerController, FFortItemEntry PickupEntry)
{
   AFortInventory* Inventory = nullptr;

	if (auto Controller = Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
	{
		Inventory = Controller->Inventory;
	}

	if (!Inventory) Inventory = PlayerController->WorldInventory;
	auto MaxStack = (int32)Runtime::ScalableFloat(PickupEntry.ItemDefinition->MaxStackSize, 1.0f);
	if (MaxStack <= 0.f)
	{
		MaxStack = PickupEntry.ItemDefinition->GetMaxStackSize(PlayerController->Pawn->Cast<AFortAIPawn>()->AbilitySystemComponent);
	}
	int ItemCount = 0;
	for (auto& Item : Inventory->Inventory.ReplicatedEntries)
	{
		if (FortInventory::GetQuickbar(Item.ItemDefinition) == EFortQuickBars::Primary)
			ItemCount += ((UFortWorldItemDefinition*)Item.ItemDefinition)->NumberOfSlotsToTake;
	}
	auto GiveOrSwap = [&]() {
		if (ItemCount == 5 && FortInventory::GetQuickbar(PickupEntry.ItemDefinition) == EFortQuickBars::Primary) {
			if (FortInventory::GetQuickbar(PlayerController->Pawn->Cast<AFortAIPawn>()->CurrentWeapon->WeaponData) == EFortQuickBars::Primary) {
				auto itemEntry = Inventory->Inventory.ReplicatedEntries.Search([PlayerController](FFortItemEntry& entry)
					{ return entry.ItemGuid == PlayerController->Pawn->Cast<AFortAIPawn>()->CurrentWeapon->ItemEntryGuid; });
				FortInventory::SpawnPickup(PlayerController->GetViewTarget()->K2_GetActorLocation(), *itemEntry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::Unset, PlayerController->Pawn->Cast<AFortPlayerPawn>());
				FortInventory::Remove(PlayerController, PlayerController->Pawn->Cast<AFortAIPawn>()->CurrentWeapon->ItemEntryGuid);
				FortInventory::GiveItem(PlayerController, PickupEntry.ItemDefinition, PickupEntry.Count, PickupEntry.LoadedAmmo, PickupEntry.Level);
			}
			else {
				FortInventory::SpawnPickup(PlayerController->GetViewTarget()->K2_GetActorLocation(), (FFortItemEntry&)PickupEntry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::Unset, PlayerController->Pawn->Cast<AFortPlayerPawn>());
			}
		}
		else
			FortInventory::GiveItem(PlayerController, PickupEntry.ItemDefinition, PickupEntry.Count, PickupEntry.LoadedAmmo, PickupEntry.Level);
		};
	auto GiveOrSwapStack = [&](int32 OriginalCount) {
		if (PickupEntry.ItemDefinition->bAllowMultipleStacks && ItemCount < 5)
			FortInventory::GiveItem(PlayerController, PickupEntry.ItemDefinition, OriginalCount - MaxStack, PickupEntry.LoadedAmmo, PickupEntry.Level);
		else
			FortInventory::SpawnPickup(PlayerController->GetViewTarget()->K2_GetActorLocation(), (FFortItemEntry&)PickupEntry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::Unset, PlayerController->Pawn->Cast<AFortPlayerPawn>(), OriginalCount - MaxStack);
		};
	if (PickupEntry.ItemDefinition->IsStackable()) {
		auto itemEntry = Inventory->Inventory.ReplicatedEntries.Search([PickupEntry, MaxStack](FFortItemEntry& entry)
			{ return entry.ItemDefinition == PickupEntry.ItemDefinition && entry.Count < MaxStack; });
		if (itemEntry) {
			auto State = itemEntry->StateValues.Search([](FFortItemEntryStateValue& Value)
				{ return Value.StateType == EFortItemEntryState::ShouldShowItemToast; });
			if (!State) {
				FFortItemEntryStateValue Value{};
				Value.StateType = EFortItemEntryState::ShouldShowItemToast;
				Value.IntValue = true;
				itemEntry->StateValues.Add(Value);
			}
			else State->IntValue = true;
			if ((itemEntry->Count += PickupEntry.Count) > MaxStack) {
				auto OriginalCount = itemEntry->Count;
				itemEntry->Count = MaxStack;
				GiveOrSwapStack(OriginalCount);
			}
			FortInventory::ReplaceEntry(PlayerController, *itemEntry);
		}
		else {
			if (PickupEntry.Count > MaxStack) {
				auto OriginalCount = PickupEntry.Count;
				PickupEntry.Count = MaxStack;
				GiveOrSwapStack(OriginalCount);
			}
			GiveOrSwap();
		}
	}
	else {
		GiveOrSwap();
	}
}

bool FortPlayerPawn::CompletePickupAnimation(AFortPickup* Pickup) {
    auto Pawn = (AFortPlayerPawnAthena*)Pickup->PickupLocationData.PickupTarget.Get();
    if (!Pawn) return CompletePickupAnimationOG(Pickup);
	
    auto PlayerController = (AFortPlayerControllerAthena*)Pawn->Controller;
    if (!PlayerController)return CompletePickupAnimationOG(Pickup);

    if (Runtime::Cast<AFortAthenaAIBotController>(PlayerController))
    {
        InternalPickup(PlayerController, Pickup->PrimaryPickupItemEntry);
    }
    else if (auto entry = (FFortItemEntry*)PlayerController->SwappingItemDefinition)
    {
        FortInventory::SpawnPickup(PlayerController->GetViewTarget()->K2_GetActorLocation(), *entry, EFortPickupSourceTypeFlag::Player, EFortPickupSpawnSource::Unset, PlayerController->MyFortPawn);
        FortInventory::Remove(PlayerController, entry->ItemGuid);
        FortInventory::GiveItem(PlayerController, Pickup->PrimaryPickupItemEntry.ItemDefinition, Pickup->PrimaryPickupItemEntry.Count, Pickup->PrimaryPickupItemEntry.ItemDefinition->IsA<UFortWeaponItemDefinition>() ? FortInventory::GetStats((UFortWeaponItemDefinition*)Pickup->PrimaryPickupItemEntry.ItemDefinition)->ClipSize : 0);
        PlayerController->SwappingItemDefinition = nullptr;
    }
    else
    {
        InternalPickup(PlayerController, Pickup->PrimaryPickupItemEntry);
    }
    return CompletePickupAnimationOG(Pickup);
}

void FortPlayerPawn::NetMulticast_Athena_BatchedDamageCues(AFortPlayerPawnAthena* Pawn, FAthenaBatchedDamageGameplayCues_Shared SharedData, FAthenaBatchedDamageGameplayCues_NonShared NonSharedData)
{
	if (!Pawn || !Pawn->Controller || !Pawn->CurrentWeapon) return;

	if (Pawn->CurrentWeapon) {
		auto ent = ((AFortPlayerControllerAthena*)Pawn->Controller)->WorldInventory->Inventory.ReplicatedEntries.Search([&](FFortItemEntry& entry) {
			return entry.ItemGuid == Pawn->CurrentWeapon->ItemEntryGuid;
			});
		ent->LoadedAmmo = Pawn->CurrentWeapon->AmmoCount;
		FortInventory::ReplaceEntry((AFortPlayerControllerAthena*)Pawn->Controller, *ent);
	}

	return NetMulticast_Athena_BatchedDamageCuesOG(Pawn, SharedData, NonSharedData);
}

void FortPlayerPawn::Init()
{
	Runtime::VFTHook(AFortPlayerPawnAthena::GetDefaultObj()->VTable, 0x132, NetMulticast_Athena_BatchedDamageCues, (void**)&NetMulticast_Athena_BatchedDamageCuesOG);
	Runtime::Hook(IMAGEBASE + 0x8B7EC9C, CompletePickupAnimation, (void**)&CompletePickupAnimationOG);
    Runtime::ExecVFT<AFortPlayerPawnAthena>("/Script/FortniteGame.FortPlayerPawn.ServerHandlePickupInfo", ServerHandlePickupInfo);
    Runtime::ExecVFT<AFortPlayerPawnAthena>("/Script/FortniteGame.FortPawn.MovingEmoteStopped", MovingEmoteStopped);
    Runtime::ExecVFT<AFortPlayerControllerAthena>("/Script/Engine.PlayerController.ServerAcknowledgePossession", ServerAcknowledgePossesion, ServerAcknowledgePossesionOG);
    Runtime::ExecVFT<AFortPlayerPawnAthena>("/Script/FortniteGame.FortPlayerPawn.ServerSendZiplineState", ServerSendZiplineState);
	Runtime::Exec("/Script/FortniteGame.FortPlayerPawn.TeleportPlayerPawn", TeleportPlayerPawnHook, TeleportPlayerPawnOriginal);
}
