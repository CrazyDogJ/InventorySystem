// Fill out your copyright notice in the Description page of Project Settings.


#include "ItemActorFactory.h"

#include "InventoryItemActor.h"
#include "InventoryItemDefinition.h"
#include "InventorySlotData.h"
#include "InventorySystemLibrary.h"
#include "Engine/Level.h"

UItemActorFactory::UItemActorFactory(const FObjectInitializer& ObjectInitializer)
{
	DisplayName = NSLOCTEXT("ActorFactory", "ItemActorFactory", "Used to spawn item actor. ");
}

FItemActorDescBase* UItemActorFactory::GetItemActorDesc(const FAssetData& AssetData)
{
	if (!AssetData.IsValid()) return nullptr;
	if (!AssetData.GetClass()) return nullptr;
	
	if (AssetData.GetClass()->IsChildOf(UInventoryItemDefinition::StaticClass()))
	{
		if (UInventoryItemDefinition* Asset = Cast<UInventoryItemDefinition>(AssetData.GetAsset()))
		{
			const auto ItemActorDesc = Asset->ItemActorDesc.GetMutablePtr<FItemActorDescBase>();
			return ItemActorDesc;
		}
	}
	
	return nullptr;
}

bool UItemActorFactory::CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg)
{
	const auto Ptr = GetItemActorDesc(AssetData);
	if (Ptr && Ptr->GetItemActorClass() && Ptr->IsDataValid())
	{
		return true;
	}
	
	return false;
}

AActor* UItemActorFactory::SpawnActor(UObject* InAsset, ULevel* InLevel, const FTransform& InTransform,
	const FActorSpawnParameters& InSpawnParams)
{
	const auto ItemDefAsset = Cast<UInventoryItemDefinition>(InAsset);
	if (!ItemDefAsset) return nullptr;
	
	const auto ItemActorDesc = ItemDefAsset->ItemActorDesc.GetMutablePtr<FItemActorDescBase>();
	if (!ItemActorDesc) return nullptr;

	// Item Actor Spawn
	// 修复：关卡卸载期间不能向无效世界生成物品。
	const auto World = InLevel ? InLevel->GetWorld() : nullptr;
	if (!World) return nullptr;
	auto Transform = InTransform;
	FActorSpawnParameters Params(InSpawnParams);
	Params.OverrideLevel = InLevel;
	const bool bReplacing = bMigrateExistingEntry && Params.OverrideActorGuid.IsValid();
	if (!bReplacing) Transform.SetScale3D(ItemActorDesc->Scale);
	const auto NewActor = World->SpawnActor(ItemActorDesc->GetItemActorClass(), &Transform, Params);
	
	// Item Actor Setup
	auto NewItemActor = Cast<AInventoryItemActor>(NewActor);
	if (IsValid(NewItemActor))
	{
		if (bReplacing) NewItemActor->ItemEntry.ItemDefinition = ItemDefAsset;
		else UInventorySystemLibrary::SetupItemActor(NewItemActor, ItemDefAsset, true);
	}
	
	return NewActor;
}

FString UItemActorFactory::GetDefaultActorLabel(UObject* Asset) const
{
	const auto ItemDefAsset = Cast<UInventoryItemDefinition>(Asset);
	if (!ItemDefAsset) return Super::GetDefaultActorLabel(Asset);
	
	return "Item_" + ItemDefAsset->ItemBaseInfo.Id;
}
