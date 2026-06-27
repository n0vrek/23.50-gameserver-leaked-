#pragma once
#include "../framework.h"

namespace AbilitySystemComponent
{
    void InternalServerTryActivateAbility(UFortAbilitySystemComponentAthena*, FGameplayAbilitySpecHandle, bool, FPredictionKey&, FGameplayEventData*);
    void GiveAbility(UFortAbilitySystemComponent* AbilitySystemComponent, UObject* Ability);
    void GiveAbilitySet(UFortAbilitySystemComponent* AbilitySystemComponent, UFortAbilitySet* Set);
    
    void Init();
}