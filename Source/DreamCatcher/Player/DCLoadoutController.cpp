#include "DCLoadoutController.h"

#include "AbilitySystem/DCAbilitySystemComponent.h"
#include "AbilitySystem/DCGameplayTags.h"
#include "Blueprint/UserWidget.h"
#include "Character/DCPawnData.h"
#include "Character/DCPawnExtensionComponent.h"
#include "Character/DCLyraHealthComponent.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "Equipment/DCLyraEquipmentInstance.h"
#include "Equipment/DCLyraEquipmentManagerComponent.h"
#include "Equipment/DCLyraQuickBarComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "Inventory/DCInventoryItemDefinition.h"
#include "Inventory/DCInventoryItemInstance.h"
#include "Inventory/DCInventoryManagerComponent.h"
#include "Player/DCPlayerState.h"
#include "TimerManager.h"
#include "System/DCDifficultySubsystem.h"
#include "UI/Weapons/DCLyraWeaponUserInterface.h"
#include "Weapon/DCLyraWeaponInstance.h"
#include "Weapon/DCLyraWeaponStateComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(DCLoadoutController)

DEFINE_LOG_CATEGORY_STATIC(LogDCRifleIntegration, Log, All);

ADCRifleIntegrationController::ADCRifleIntegrationController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RifleInventory = CreateDefaultSubobject<UDCInventoryManagerComponent>(TEXT("RifleInventory"));
	RifleQuickBar = CreateDefaultSubobject<UDCLyraQuickBarComponent>(TEXT("RifleQuickBar"));
	RifleWeaponState = CreateDefaultSubobject<UDCLyraWeaponStateComponent>(TEXT("RifleWeaponState"));
}

void ADCRifleIntegrationController::OnPossess(APawn* InPawn)
{
	ClearIntegrationRifle();
	DetachPawnListener();
	Super::OnPossess(InPawn);
	if (HasAuthority())
	{
		BoundPawnExtension = UDCPawnExtensionComponent::FindPawnExtensionComponent(InPawn);
		if (UDCPawnExtensionComponent* Extension = BoundPawnExtension.Get())
		{
			Extension->OnAbilitySystemUninitializing_Register(FSimpleMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::ClearIntegrationRifle));
		}
		EquipIntegrationRifle();
	}
}

void ADCRifleIntegrationController::EquipIntegrationRifle()
{
	if (!HasAuthority() || bClearingLoadout || !GrantedItems.IsEmpty() || !GetWorld()) { return; }
	GetWorldTimerManager().ClearTimer(EquipTimer);
	if (StartingItems.IsEmpty() || StartingItems.Contains(nullptr))
	{
		UE_LOG(LogDCRifleIntegration, Error, TEXT("%s: StartingItems is empty or contains an unassigned item."), *GetNameSafe(GetClass()));
		return;
	}
	// Wait only for the existing PawnExtension/ASC pipeline; no replacement initialization.
	RemainingReadinessChecks = 100;
	GetWorldTimerManager().SetTimer(EquipTimer, this, &ThisClass::TryEquipWhenReady, 0.05f, true);
}

void ADCRifleIntegrationController::TryEquipWhenReady()
{
	APawn* ControlledPawn = GetPawn();
	// A queued readiness check must not grant a loadout during teardown or to a new possession.
	if (!HasAuthority() || IsActorBeingDestroyed() || bClearingLoadout
		|| !IsValid(ControlledPawn) || ControlledPawn->IsActorBeingDestroyed()
		|| ControlledPawn->GetController() != this)
	{
		if (GetWorld()) { GetWorldTimerManager().ClearTimer(EquipTimer); }
		return;
	}
	UDCPawnExtensionComponent* Extension = BoundPawnExtension.Get();
	UDCAbilitySystemComponent* ASC = GetDCAbilitySystemComponent();
	UDCLyraEquipmentManagerComponent* Equipment = ControlledPawn->FindComponentByClass<UDCLyraEquipmentManagerComponent>();
	if (!ControlledPawn->HasActorBegunPlay() || !IsValid(Extension) || Extension->GetOwner() != ControlledPawn
		|| Extension->IsAbilitySystemUninitializing() || !IsValid(ASC) || ASC->GetAvatarActor() != ControlledPawn
		|| !IsValid(Equipment) || Equipment->IsBeingDestroyed() || Equipment->IsTemplate()
		|| Equipment->GetOwner() != ControlledPawn || !Equipment->IsRegistered() || !Equipment->HasBeenInitialized()
		|| RifleQuickBar->GetSlots().IsEmpty()
		|| !Extension->HasReachedInitState(DCGameplayTags::InitState_GameplayReady))
	{
		if (RemainingReadinessChecks > 0 && --RemainingReadinessChecks == 0)
		{
			// Report once, then keep trying: a slow first load must not leave the player unarmed.
			UE_LOG(LogDCRifleIntegration, Warning, TEXT("Loadout is not ready after 5 seconds; still retrying. Pawn=%s Extension=%s ASC=%s Equipment=%s"),
				*GetNameSafe(ControlledPawn), *GetNameSafe(Extension), *GetNameSafe(ASC), *GetNameSafe(Equipment));
			GetWorldTimerManager().SetTimer(EquipTimer, this, &ThisClass::TryEquipWhenReady, 0.5f, true);
		}
		return;
	}
	GetWorldTimerManager().ClearTimer(EquipTimer);
	if (ASC->HasMatchingGameplayTag(DCGameplayTags::Status_Death)) { return; }
	const UDCPawnData* PawnData = Extension->GetPawnData();
	const TArray<UDCInventoryItemInstance*> Slots = RifleQuickBar->GetSlots();
	bool bSlotsFree = StartingItems.Num() <= Slots.Num();
	for (int32 Index = 0; bSlotsFree && Index < StartingItems.Num(); ++Index) { bSlotsFree = Slots[Index] == nullptr; }
	if (!PawnData || !GrantedItems.IsEmpty() || !bSlotsFree
		|| !Equipment->GetEquipmentInstancesOfType(UDCLyraEquipmentInstance::StaticClass()).IsEmpty())
	{
		UE_LOG(LogDCRifleIntegration, Error, TEXT("Refusing loadout: PawnData, empty equipment and %d free QuickBar slots are required (slots=%d)."),
			StartingItems.Num(), Slots.Num());
		return;
	}
	const UDCDifficultySubsystem* Difficulty = UDCDifficultySubsystem::GetForStage(GetWorld());
	for (const TSubclassOf<UDCInventoryItemDefinition>& ItemClass : StartingItems)
	{
		UDCInventoryItemInstance* Item = RifleInventory->AddItemDefinition(ItemClass, 1);
		if (Item) { GrantedItems.Add(Item); }
		if (!Item || (Difficulty && !Difficulty->ApplyStartingAmmo(Item)))
		{
			UE_LOG(LogDCRifleIntegration, Error, TEXT("%s; removing the granted loadout: %s"),
				Item ? TEXT("Starting ammo exceeds the weapon capacity") : TEXT("Inventory item grant failed"), *GetNameSafe(ItemClass.Get()));
			ClearIntegrationRifle();
			return;
		}
	}
	for (int32 Index = 0; Index < StartingItems.Num(); ++Index)
	{
		// Inventory/QuickBar messages may re-enter and clear the loadout, so check it at every step.
		UDCInventoryItemInstance* Item = GrantedItems.IsValidIndex(Index) ? GrantedItems[Index].Get() : nullptr;
		if (Item) { RifleQuickBar->AddItemToSlot(Index, Item); }
		if (!Item || !GrantedItems.Contains(Item) || RifleQuickBar->GetSlots()[Index] != Item)
		{
			UE_LOG(LogDCRifleIntegration, Error, TEXT("QuickBar slot %d insertion failed; removing the granted loadout."), Index);
			ClearIntegrationRifle();
			return;
		}
	}
	RifleQuickBar->SetActiveSlotIndex(0);
	const TArray<UDCLyraEquipmentInstance*> Instances = Equipment->GetEquipmentInstancesOfType(UDCLyraEquipmentInstance::StaticClass());
	if (GrantedItems.IsEmpty() || RifleQuickBar->GetActiveSlotIndex() != 0
		|| Instances.Num() != 1 || !Instances[0] || Instances[0]->GetInstigator() != GrantedItems[0])
	{
		UE_LOG(LogDCRifleIntegration, Error, TEXT("Equipment/Inventory Instigator link failed; removing the granted loadout."));
		ClearIntegrationRifle();
		return;
	}
	UE_LOG(LogDCRifleIntegration, Log, TEXT("Loadout equipped. Pawn=%s Items=%d Active=%s Equipment=%s"),
		*GetNameSafe(ControlledPawn), GrantedItems.Num(), *GetNameSafe(GrantedItems[0]), *GetNameSafe(Instances[0]));
}

void ADCRifleIntegrationController::ClearIntegrationRifle()
{
	// UI is local, even when equipment ownership is authoritative elsewhere.
	RemoveWeaponReticleHost();
	if (GetWorld()) { GetWorldTimerManager().ClearTimer(EquipTimer); }
	if (!HasAuthority() || bClearingLoadout || GrantedItems.IsEmpty()) { return; }
	TGuardValue<bool> Clearing(bClearingLoadout, true);
	for (int32 Index = 0; Index < RifleQuickBar->GetSlots().Num(); ++Index)
	{
		UDCInventoryItemInstance* Item = RifleQuickBar->GetSlots()[Index];
		if (Item && GrantedItems.Contains(Item)) { RifleQuickBar->RemoveItemFromSlot(Index); }
	}
	for (UDCInventoryItemInstance* Item : GrantedItems)
	{
		if (Item) { RifleInventory->RemoveItemInstance(Item); }
	}
	GrantedItems.Reset();
	UE_LOG(LogDCRifleIntegration, Log, TEXT("Granted loadout removed; equipment abilities/actors released through QuickBar."));
}

void ADCRifleIntegrationController::DetachPawnListener()
{
	if (UDCPawnExtensionComponent* Extension = BoundPawnExtension.Get()) { Extension->UnregisterAbilitySystemDelegates(this); }
	BoundPawnExtension.Reset();
}

void ADCRifleIntegrationController::OnUnPossess()
{
	// QuickBar locates the EquipmentManager through GetPawn(): remove before Super clears it.
	ClearIntegrationRifle();
	DetachPawnListener();
	Super::OnUnPossess();
}

void ADCRifleIntegrationController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bWeaponReticleHostEndingPlay = true;
	ClearIntegrationRifle();
	DetachPawnListener();
	Super::EndPlay(EndPlayReason);
}

void ADCRifleIntegrationController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateWeaponReticleHost();
}

void ADCRifleIntegrationController::UpdateWeaponReticleHost()
{
	APawn* ControlledPawn = GetPawn();
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (bWeaponReticleHostEndingPlay || bClearingLoadout || !IsLocalController()
		|| !LocalPlayer || !LocalPlayer->GetViewportClient() || !WeaponReticleHostClass
		|| !IsValid(ControlledPawn) || !ControlledPawn->HasActorBegunPlay())
	{
		RemoveWeaponReticleHost();
		return;
	}

	const AHUD* CurrentHUD = GetHUD();
	UDCPawnExtensionComponent* Extension = UDCPawnExtensionComponent::FindPawnExtensionComponent(ControlledPawn);
	UDCAbilitySystemComponent* ASC = Extension ? Extension->GetDCAbilitySystemComponent() : nullptr;
	UDCLyraHealthComponent* Health = UDCLyraHealthComponent::FindHealthComponent(ControlledPawn);
	if ((CurrentHUD && !CurrentHUD->bShowHUD) || !IsValid(Extension) || Extension->IsAbilitySystemUninitializing()
		|| !Extension->HasReachedInitState(DCGameplayTags::InitState_GameplayReady)
		|| !IsValid(ASC) || ASC->GetAvatarActor() != ControlledPawn
		|| ASC->HasMatchingGameplayTag(DCGameplayTags::Status_Death) || !IsValid(Health) || Health->IsDeadOrDying())
	{
		RemoveWeaponReticleHost();
		return;
	}

	UDCLyraEquipmentManagerComponent* Equipment = ControlledPawn->FindComponentByClass<UDCLyraEquipmentManagerComponent>();
	UDCLyraWeaponInstance* Weapon = Equipment ? Equipment->GetFirstInstanceOfType<UDCLyraWeaponInstance>() : nullptr;
	UDCInventoryItemInstance* Item = IsValid(Weapon) ? Cast<UDCInventoryItemInstance>(Weapon->GetInstigator()) : nullptr;
	if (!IsValid(Item))
	{
		// The original widget updates on valid weapon changes, not on an empty slot.
		RemoveWeaponReticleHost();
		return;
	}

	if (WeaponReticleHost && (!IsValid(WeaponReticleHost) || WeaponReticlePawn.Get() != ControlledPawn
		|| WeaponReticleHost->GetClass() != WeaponReticleHostClass.Get() || !WeaponReticleHost->IsInViewport()))
	{
		RemoveWeaponReticleHost();
	}
	if (WeaponReticleHost || bWeaponReticleHostCreationFailed)
	{
		return;
	}
	if (WeaponReticleHostClass->HasAnyClassFlags(CLASS_Abstract))
	{
		bWeaponReticleHostCreationFailed = true;
		UE_LOG(LogDCRifleIntegration, Error, TEXT("[R7] Reticle host class must be concrete: %s"), *GetNameSafe(WeaponReticleHostClass.Get()));
		return;
	}

	WeaponReticleHost = CreateWidget<UDCLyraWeaponUserInterface>(this, WeaponReticleHostClass);
	if (!IsValid(WeaponReticleHost) || !WeaponReticleHost->AddToPlayerScreen())
	{
		RemoveWeaponReticleHost();
		// Avoid retrying/logging every frame; a new eligible lifetime can try again.
		bWeaponReticleHostCreationFailed = true;
		UE_LOG(LogDCRifleIntegration, Error, TEXT("[R7] Could not display reticle host: %s"), *GetNameSafe(WeaponReticleHostClass.Get()));
		return;
	}
	WeaponReticlePawn = ControlledPawn;
	UE_LOG(LogDCRifleIntegration, Log, TEXT("[R7] Reticle host shown. Pawn=%s Weapon=%s Item=%s Class=%s"),
		*GetNameSafe(ControlledPawn), *GetNameSafe(Weapon), *GetNameSafe(Item), *GetNameSafe(WeaponReticleHostClass.Get()));
}

void ADCRifleIntegrationController::RemoveWeaponReticleHost()
{
	UDCLyraWeaponUserInterface* HostToRemove = WeaponReticleHost.Get();
	// Release our state before Blueprint Destruct callbacks can re-enter cleanup.
	WeaponReticleHost = nullptr;
	WeaponReticlePawn.Reset();
	bWeaponReticleHostCreationFailed = false;
	if (IsValid(HostToRemove))
	{
		HostToRemove->RemoveFromParent();
		UE_LOG(LogDCRifleIntegration, Log, TEXT("[R7] Reticle host removed."));
	}
}

