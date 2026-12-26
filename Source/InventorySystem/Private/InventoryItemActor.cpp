// Fill out your copyright notice in the Description page of Project Settings.


#include "InventoryItemActor.h"

#include "InventoryItemDefinition.h"
#include "InventorySaveGame.h"
#include "InventorySlotData.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#if WITH_EDITOR
#include "PropertyPairsMap.h"
#endif

UObject* AInventoryItemActor::GetWorldItemDefinitionAsset() const
{
	return ItemEntry.ItemDefinition;
}

TSubclassOf<AActor> AInventoryItemActor::ResolveWorldItemClass(UObject* Definition)
{
	const auto* Asset = Cast<UInventoryItemDefinition>(Definition);
	const auto* Desc = Asset ? Asset->ItemActorDesc.GetPtr<FItemActorDescBase>() : nullptr;
	return Desc ? Desc->GetItemActorClass().Get() : nullptr;
}

#if WITH_EDITOR
void AInventoryItemActor::GetActorDescProperties(FPropertyPairsMap& Properties) const
{
	Super::GetActorDescProperties(Properties);
	if (ItemEntry.ItemDefinition)
		Properties.AddProperty(TEXT("DefinitionPath"), FName(*ItemEntry.ItemDefinition->GetPathName()));
}

void AInventoryItemActor::EditorReplacedActor(AActor* OldActor)
{
	if (const auto* Previous = Cast<AInventoryItemActor>(OldActor);
		Previous && ItemEntry.ItemDefinition && ItemEntry.ItemDefinition==Previous->ItemEntry.ItemDefinition)
	{
		FInventoryItemEntrySaveData Saved;
		Saved.SaveEntry(Previous->ItemEntry);
		Saved.LoadEntry(ItemEntry, this);
		bShouldTickItem = Previous->bShouldTickItem;
		ObserveItemDefinition();
		OnRep_ItemEntry();
	}
	Super::EditorReplacedActor(OldActor);
}
#endif

void AInventoryItemActor::OnEntryPickedUp_Implementation(int Index)
{
	NativeOnItemActorPickedUp();
	OnItemActorPickedUp();
}

AInventoryItemActor::AInventoryItemActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	bReplicateUsingRegisteredSubObjectList = true;
}

void AInventoryItemActor::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ThisClass, ItemEntry)
}

void AInventoryItemActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Valid item stack.
	if (ItemEntry.ItemDefinition)
	{
		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			CDO->ValidateStackAmount(ItemEntry);
		}
	}
	
#if WITH_EDITOR
	// Check item instance is updated.
	ObserveItemDefinition();
	if (ObservedDefinition.IsValid())
	{
		CheckShouldRefresh();
	}
#endif
	
	OnRep_ItemEntry();
}

void AInventoryItemActor::BeginPlay()
{
	Super::BeginPlay();

	// Manually add replicated sub-object when begin play.
	if (ItemEntry.ItemDefinition)
	{
		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			CDO->PostBeginPlay(ItemEntry, this);
		}
	}
}

void AInventoryItemActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ItemEntry.ItemDefinition && bShouldTickItem)
	{
		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			CDO->TickItemEntry(ItemEntry, DeltaSeconds);
		}
	}
}

void AInventoryItemActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	if (HasAuthority())
	{
		ItemEntry.EmptySlot(true);
	}
}

void AInventoryItemActor::SetItemEntry_Implementation(FInventoryItemEntry NewEntry)
{
	ItemEntry = NewEntry;
}

void AInventoryItemActor::PostLoadItemEntry()
{
	OnRep_ItemEntry();
	if (ItemEntry.ItemDefinition)
	{
		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			CDO->PostBeginPlay(ItemEntry, this);
		}
	}
}

#if WITH_EDITOR
void AInventoryItemActor::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Reopening a saved level does not necessarily rerun construction.
	ObserveItemDefinition();
}

void AInventoryItemActor::ObserveItemDefinition()
{
	const UWorld* World = GetWorld();
	UInventoryItemDefinition* Definition = World && World->IsEditorWorld() && !World->IsGameWorld() ? ItemEntry.ItemDefinition : nullptr;
	if (ObservedDefinition.Get() == Definition) return;
	if (auto* Previous = ObservedDefinition.Get()) Previous->PropertyChangedDelegate.RemoveAll(this);
	ObservedDefinition = Definition;
	if (Definition)
	{
		Definition->PropertyChangedDelegate.AddUObject(this, &ThisClass::OnItemDefPropertyChanged);
	}
}

void AInventoryItemActor::RefreshItemInstance()
{
	if (ItemEntry.ItemDefinition)
	{
		Modify();

		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			ItemEntry.ItemSlotData = CDO->GetDefaultSlotData(ItemEntry.ItemDefinition, this);
			CDO->ValidateStackAmount(ItemEntry);
		}
		OnRep_ItemEntry();

		// ReSharper disable once CppExpressionWithoutSideEffects
		MarkPackageDirty();
	}
}

void AInventoryItemActor::CheckShouldRefresh()
{
	// 修复：编辑器事件到达时物品定义可能已被清空。
	if (!ItemEntry.ItemDefinition) return;
	if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
	{
		if (CDO->ShouldRefreshItemEntry(ItemEntry))
		{
			RefreshItemInstance();
		}
	}
}

void AInventoryItemActor::OnItemDefPropertyChanged(const FPropertyChangedEvent& PropertyChangedEvent)
{
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UInventoryItemDefinition, ItemActorDesc))
	{
		// Refresh the representation without replacing the item's slot data or instance.
		Modify();
		if (GetRootComponent()) GetRootComponent()->Modify();
		OnRep_ItemEntry();
		MarkPackageDirty();
		return;
	}
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UInventoryItemDefinition, ItemSlotDataDefinition))
	{
		RefreshItemInstance();
	}
	
	CheckShouldRefresh();
}

void AInventoryItemActor::PostEditChangeChainProperty(struct FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);
	
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ThisClass, ItemEntry))
	{
		if (ItemEntry.ItemDefinition)
		{
			if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
			{
				CDO->ValidateStackAmount(ItemEntry);
			}
		}
	}
}

#endif

bool AInventoryItemActor::IsPlacedItem() const
{
#if WITH_EDITOR
	// PIE can duplicate an unsaved editor actor without RF_WasLoaded.
	if (GetWorld()->WorldType == EWorldType::PIE && IsActorInitialized() && IsNetStartupActor()) return true;
#endif
	return HasAnyFlags(RF_WasLoaded);
}

void AInventoryItemActor::TransToRuntimeActor()
{
	if (bIsTransitioningToRuntime || !HasAuthority() || !IsPlacedItem() || IsActorBeingDestroyed() || !ItemEntry.ItemDefinition) return;
	const auto* Desc = ItemEntry.ItemDefinition->ItemActorDesc.GetPtr<FItemActorDescBase>();
	if (!Desc || !Desc->GetItemActorClass()) return;
	// FinishSpawning can synchronously generate more overlaps before this actor is destroyed.
	TGuardValue<bool> TransitionGuard(bIsTransitioningToRuntime, true);
	FInventoryItemEntrySaveData Saved;
	Saved.SaveEntry(ItemEntry);
	const FTransform Transform = GetActorTransform();
	FActorSpawnParameters Params;
	if (Desc->GetItemActorClass() == GetClass()) Params.Template = this;
	Params.TransformScaleMethod = ESpawnActorScaleMethod::OverrideRootScale;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	AInventoryItemActor* Replacement = GetWorld()->SpawnActor<AInventoryItemActor>(Desc->GetItemActorClass(), Transform, Params);
	if (!IsValid(Replacement)) return;
	// Mutable item instances must belong to the replacement before the old actor empties its slot.
	Replacement->ItemEntry = {};
	Saved.LoadEntry(Replacement->ItemEntry, Replacement);
	Replacement->FinishSpawning(Transform, true);
	if (!IsValid(Replacement)) return;
	if (Destroy(true)) Replacement->PostTransRuntime();
	else Replacement->Destroy();
}

void AInventoryItemActor::OnRep_ItemEntry()
{
	// Client change outer here.
	if (ItemEntry.ItemDefinition)
	{
		if (const auto CDO = ItemEntry.ItemDefinition->GetSlotDataDefinitionCDO())
		{
			CDO->PostBeginPlay(ItemEntry, this);
		}
	}
}

void AInventoryItemActor::Serialize(FArchive& Ar)
{
	if (!Ar.IsSaveGame() || IsTemplate()) { Super::Serialize(Ar); return; }
	bHasInventorySnapshot = Ar.IsSaving();
	if (Ar.IsSaving()) InventorySnapshot.SaveEntry(ItemEntry);
	Super::Serialize(Ar);
	if (Ar.IsLoading() && bHasInventorySnapshot)
	{
		InventorySnapshot.LoadEntry(ItemEntry, this);
		PostLoadItemEntry();
	}
	InventorySnapshot = {};
	bHasInventorySnapshot = false;
}
