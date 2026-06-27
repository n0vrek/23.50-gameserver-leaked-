#include "pch.h"
#include "../Header/AbilitySystemComponent.h"

void AbilitySystemComponent::InternalServerTryActivateAbility(
    UFortAbilitySystemComponentAthena* AbilitySystemComponent, 
    FGameplayAbilitySpecHandle Handle, 
    bool InputPressed, 
    FPredictionKey& PredictionKey, 
    FGameplayEventData* TriggerEventData)
{
    
   auto Spec = AbilitySystemComponent->ActivatableAbilities.Items.Search(
        [&](FGameplayAbilitySpec& Item) { return Item.Handle.Handle == Handle.Handle; }
    );
    
    if (!Spec)
    {
        printf("Failed to find ability spec");
        return AbilitySystemComponent->ClientActivateAbilityFailed(Handle, PredictionKey.Current);
    }
    
    Spec->InputPressed = InputPressed;
    UGameplayAbility* InstancedAbility = nullptr;
    
    using TryActivateFunc = bool (*)(
        UAbilitySystemComponent*, 
        FGameplayAbilitySpecHandle, 
        FPredictionKey, 
        UGameplayAbility**, 
        void*, 
        const FGameplayEventData*
    );
    
    auto InternalTryActivate = reinterpret_cast<TryActivateFunc>(IMAGEBASE + 0x6D22518);
    
    if (!InternalTryActivate(
        AbilitySystemComponent, 
        Handle, 
        PredictionKey, 
        &InstancedAbility, 
        nullptr, 
        TriggerEventData))
    {
        AbilitySystemComponent->ClientActivateAbilityFailed(Handle, PredictionKey.Current);
        Spec->InputPressed = false;
    }
    
    AbilitySystemComponent->ActivatableAbilities.MarkItemDirty(*Spec);
}

void AbilitySystemComponent::GiveAbility(
    UFortAbilitySystemComponent* AbilitySystemComponent,
    UObject* Ability)
{
    FGameplayAbilitySpec Spec{};

    using ConstructSpecFunc = void (*)(
        FGameplayAbilitySpec*,
        UGameplayAbility*,
        int,
        int,
        UObject*
        );

    using GiveAbilityFunc = FGameplayAbilitySpecHandle * (__fastcall*)(
        UAbilitySystemComponent*,
        FGameplayAbilitySpecHandle*,
        FGameplayAbilitySpec
        );


    ((ConstructSpecFunc)uint64_t(IMAGEBASE + 0x6D0EE0C))(&Spec, (UGameplayAbility*)Ability, 1, -1, nullptr);
    ((GiveAbilityFunc)uint64_t(IMAGEBASE + 0x6D208D0))(AbilitySystemComponent, &Spec.Handle, Spec);
}

void AbilitySystemComponent::GiveAbilitySet(UFortAbilitySystemComponent* AbilitySystemComponent, UFortAbilitySet* Set)
{
    if (Set)
    {
        for (auto& GameplayAbility : Set->GameplayAbilities)
            GiveAbility(AbilitySystemComponent, GameplayAbility->DefaultObject);
        for (auto& GameplayEffect : Set->PassiveGameplayEffects)
            AbilitySystemComponent->BP_ApplyGameplayEffectToSelf(GameplayEffect.GameplayEffect.Get(), GameplayEffect.Level, AbilitySystemComponent->MakeEffectContext());
    }
}

void AbilitySystemComponent::Init()
{
    Runtime::Every<UFortAbilitySystemComponentAthena>(0x112, AbilitySystemComponent::InternalServerTryActivateAbility);
    Runtime::Every<UFortAbilitySystemComponent>(0x112, AbilitySystemComponent::InternalServerTryActivateAbility);
	Runtime::Every<UAbilitySystemComponent>(0x112, AbilitySystemComponent::InternalServerTryActivateAbility);
}