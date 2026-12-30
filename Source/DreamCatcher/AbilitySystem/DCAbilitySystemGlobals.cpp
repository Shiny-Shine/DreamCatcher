// Copyright Epic Games, Inc. All Rights Reserved.

#include "DCAbilitySystemGlobals.h"

#include "DCGameplayEffectContext.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DCAbilitySystemGlobals)

struct FGameplayEffectContext;

UDCAbilitySystemGlobals::UDCAbilitySystemGlobals(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

FGameplayEffectContext* UDCAbilitySystemGlobals::AllocGameplayEffectContext() const
{
	return new FDCGameplayEffectContext();
}

