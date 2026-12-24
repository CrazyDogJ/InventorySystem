// Fill out your copyright notice in the Description page of Project Settings.


#include "InventoryItemDefinition.h"

#include "InventorySlotData.h"
#if WITH_EDITOR
#include "Actors/ItemActor_StaticMesh.h"
#include "Misc/DataValidation.h"
#endif

UInventoryItemDefinition::UInventoryItemDefinition()
{
	ItemSlotDataDefinition = UInventorySlotDataBase::StaticClass();
}

UInventorySlotDataBase* UInventoryItemDefinition::GetSlotDataDefinitionCDO() const
{
	if (ItemSlotDataDefinition)
	{
		return ItemSlotDataDefinition.GetDefaultObject();
	}

	return nullptr;
}

#if WITH_EDITOR
EDataValidationResult UInventoryItemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const auto* Desc = ItemActorDesc.GetPtr<FItemActorDesc_Static>();
	if (!Desc) return Result;

	FName Name;
	if ((!Desc->bSimulatePhysics || Desc->bLockPhysicsOnStart) && !Desc->ResolveCollisionProfile(false, Name))
	{
		Context.AddError(FText::Format(NSLOCTEXT("InventorySystem", "InvalidStaticProfile",
			"Static collision profile '{0}' is missing or incompatible with the selected activation events."), FText::FromName(Name)));
		Result = EDataValidationResult::Invalid;
	}
	if (Desc->bSimulatePhysics && !Desc->ResolveCollisionProfile(true, Name))
	{
		Context.AddError(FText::Format(NSLOCTEXT("InventorySystem", "InvalidRuntimeProfile",
			"Runtime collision profile '{0}' is missing or does not support physics simulation."), FText::FromName(Name)));
		Result = EDataValidationResult::Invalid;
	}
	return Result == EDataValidationResult::Invalid ? Result : EDataValidationResult::Valid;
}

void UInventoryItemDefinition::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	
	Modify();

	// Post edit change event for rebuild or refresh.
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ThisClass, ItemDefaultFragments))
	{
		ItemDefaultFragments.RebuildTypeMapping();
	}
	if (PropertyChangedEvent.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(ThisClass, ItemBaseInfo))
	{
		ItemBaseInfo.RefreshLocalizationKey();
	}
	
	// ReSharper disable once CppExpressionWithoutSideEffects
	MarkPackageDirty();

	PropertyChangedDelegate.Broadcast(PropertyChangedEvent);
}
#endif
