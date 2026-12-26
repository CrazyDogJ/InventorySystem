// Fill out your copyright notice in the Description page of Project Settings.


#include "InventorySystemLibrary.h"

#include "InventoryContainerComponent.h"
#include "InventoryItemDefinition.h"
#include "InventoryItemInstance.h"
#include "InventorySystemSettings.h"
#include "InventoryUserWidget.h"
#include "Blueprint/UserWidget.h"
#include "InventoryItemActor.h"
#include "InventorySlotData.h"

const UScriptStruct* UInventorySystemLibrary::GetInstancedStructType(const FInstancedStruct InstancedStruct)
{
	return InstancedStruct.GetScriptStruct();
}

UInventoryItemInstance* UInventorySystemLibrary::NewItemInstance(UObject* Outer,
	UInventoryItemDefinition* ItemDefinition)
{
	return UInventoryItemInstance::NewItemInstance(Outer, ItemDefinition);
}

int UInventorySystemLibrary::FindInstanceStructByType(TArray<FInstancedStruct> InstanceStructs,
                                                      UScriptStruct* StructType)
{
	return InstanceStructs.IndexOfByPredicate([StructType](const FInstancedStruct& Item)
	{
		return Item.GetScriptStruct() == StructType;
	});
}

void UInventorySystemLibrary::MarkSingleIndexDirty(FInventoryItemList& ItemList, const int Index)
{
	ItemList.MarkIndexChange(Index);
}

void UInventorySystemLibrary::MarkIndexDirty(FInventoryItemList& ItemList, const TArray<int> Indices)
{
	ItemList.MarkIndexChange(Indices);
}

void UInventorySystemLibrary::AddEmptySlots(FInventoryItemList& ItemList, int Amount)
{
	ItemList.AddEmptySlots(Amount);
}

void UInventorySystemLibrary::RemoveSlots(FInventoryItemList& ItemList, TArray<int32> Indices)
{
	ItemList.RemoveSlots(Indices);
}

void UInventorySystemLibrary::EmptyAllSlots(FInventoryItemList& ItemList)
{
	for (int i = 0; i < ItemList.ItemList.Num(); ++i)
	{
		if (ItemList.ItemList.IsValidIndex(i))
		{
			ItemList.ItemList[i].EmptySlot();
			ItemList.MarkIndexChange(i);
		}
	}
}

void UInventorySystemLibrary::EmptySlots(FInventoryItemList& ItemList, TArray<int32> Indices)
{
	ItemList.EmptySlotByIndex(Indices, true);
}

UInventoryItemDefinition* UInventorySystemLibrary::GetItemDefinition(FInventoryItemList& ItemList, int Index)
{
	return ItemList.GetItemDefinition(Index);
}

UInventoryItemInstance* UInventorySystemLibrary::GetItemInstance(FInventoryItemList& ItemList, int Index)
{
	return ItemList.GetItemInstance(Index);
}

bool UInventorySystemLibrary::IsItemEntryEmpty(const FInventoryItemEntry& ItemEntry)
{
	return ItemEntry.IsSlotEmpty();
}

bool UInventorySystemLibrary::IsSlotEmpty(FInventoryItemList& ItemList, int Index, bool& Empty)
{
	return ItemList.IsSlotEmpty(Index, Empty);
}

int UInventorySystemLibrary::FindFirstEmptySlot(const FInventoryItemList& ItemList)
{
	return ItemList.FindFirstEmptySlot();
}

int UInventorySystemLibrary::FindFirstValidEmptySlot(const FInventoryItemList& ItemList,
	const UInventoryItemDefinition* ItemDefinition)
{
	return ItemList.FindFirstEmptySlot(ItemDefinition);
}

void UInventorySystemLibrary::AssignItemAddEvent(FInventoryItemList& ItemList,
                                                 FOnFastArraySerializerStaticEvent AddEvent)
{
	ItemList.OnItemListAdd.AddUFunction(AddEvent.GetUObject(), AddEvent.GetFunctionName());
}

void UInventorySystemLibrary::AssignItemRemoveEvent(FInventoryItemList& ItemList,
	FOnFastArraySerializerStaticEvent AddEvent)
{
	ItemList.OnItemListRemove.AddUFunction(AddEvent.GetUObject(), AddEvent.GetFunctionName());
}

void UInventorySystemLibrary::AssignItemChangeEvent(FInventoryItemList& ItemList,
	FOnFastArraySerializerStaticEvent AddEvent)
{
	ItemList.OnItemListChange.AddUFunction(AddEvent.GetUObject(), AddEvent.GetFunctionName());
}

UInventoryUserWidget* UInventorySystemLibrary::CreateInventoryUserWidget(
	APlayerController* OwningController, TSubclassOf<UInventoryUserWidget> InUserWidgetClass,
	UInventoryContainerComponent* InItemListComp, const int Index)
{
	if (!InItemListComp || !InUserWidgetClass || !OwningController)
	{
		return nullptr;
	}
	
	if (const auto NewWidget = CreateWidget<UInventoryUserWidget, APlayerController*>(OwningController, InUserWidgetClass))
	{
		NewWidget->InitParams(InItemListComp, Index);
		return NewWidget;
	}
	
	return nullptr;
}

TSubclassOf<UInventoryUserWidget> UInventorySystemLibrary::GetUserWidgetClassByInterface(
	TSubclassOf<UInterface> InInterface)
{
	if (const auto Settings = GetMutableDefault<UInventorySystemSettings>())
	{
		return Settings->GetUserWidgetClass(InInterface);
	}

	return nullptr;
}

TArray<TSubclassOf<UInventoryUserWidget>> UInventorySystemLibrary::GetUserWidgetsByItemInstance(
	UInventoryItemInstance* InItemInstance)
{
	TArray<TSubclassOf<UInventoryUserWidget>> Out;
	if (!InItemInstance) return Out;
	if (const auto Settings = GetMutableDefault<UInventorySystemSettings>())
	{
		for (auto Itr : Settings->GetAllUserWidgets())
		{
			if (InItemInstance->GetClass() &&
				InItemInstance->GetClass()->ImplementsInterface(Itr.Key.LoadSynchronous()))
			{
				Out.Add(Itr.Value.LoadSynchronous());
			}
		}
	}

	return Out;
}

AInventoryItemActor* UInventorySystemLibrary::DropItemActor(const UObject* WorldContextObject,
	const FTransform& ActorTransform, const FInventoryItemEntry& ItemEntry)
{
	if (!WorldContextObject) return nullptr;
	// 修复：槽数据和定义可独立编辑或复制，必须验证将要解引用的定义。
	if (!IsValid(ItemEntry.ItemDefinition)) return nullptr;
	if (!ItemEntry.ItemDefinition->ItemActorDesc.IsValid()) return nullptr;
	const auto Ptr = ItemEntry.ItemDefinition->ItemActorDesc.GetPtr<>();
	if (!Ptr->bCanDrop)
	{
		return nullptr;
	}
	const auto ActorClass = Ptr->GetItemActorClass();

	const auto World = WorldContextObject->GetWorld();
	if (!World) return nullptr;

	const auto NewItemActor = World->SpawnActorDeferred<AInventoryItemActor>(ActorClass, ActorTransform, 
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	// 修复：生成被世界或类配置拒绝时保留原物品。
	if (!IsValid(NewItemActor)) return nullptr;
	NewItemActor->ItemEntry = ItemEntry;
	if (const auto Def = NewItemActor->ItemEntry.ItemDefinition)
	{
		if (const auto CDO = Def->GetSlotDataDefinitionCDO())
		{
			CDO->PostBeginPlay(NewItemActor->ItemEntry, NewItemActor);
		}
	}
	NewItemActor->FinishSpawning(ActorTransform);
	
	return NewItemActor;
}

bool UInventorySystemLibrary::IsItemAllowed(const FInventoryItemEntry& Entry, const UInventoryItemDefinition* ItemDef)
{
	return Entry.IsItemAllowed(ItemDef);
}

void UInventorySystemLibrary::SetItemSlotFilter(FInventoryItemList& ItemList, int32 Index,
                                                const FItemSlotFilter& Filter)
{
	if (ItemList.ItemList.IsValidIndex(Index))
	{
		ItemList.ItemList[Index].SetItemSlotFilter(Filter);
		ItemList.MarkIndexChange(Index);
	}
}

void UInventorySystemLibrary::ChangeItemStackMapping(FItemStackMapping& ItemStackMapping,
	const TSoftObjectPtr<UInventoryItemDefinition>& InItemDefinition, const int DeltaAmount)
{
	ItemStackMapping.ChangeItemAmount(InItemDefinition, DeltaAmount);
}

void UInventorySystemLibrary::AssignItemStackChangeEvent(FItemStackMapping& ItemStackMapping,
	FItemStackMappingStaticEvent ChangeEvent)
{
	ItemStackMapping.ItemStackMappingEvent.AddUFunction(ChangeEvent.GetUObject(), ChangeEvent.GetFunctionName());
}

void UInventorySystemLibrary::SetupItemActor(AInventoryItemActor* InItemActor, UInventoryItemDefinition* InItemDefinition, bool bNeedConstruct)
{
	if (InItemActor && InItemDefinition)
	{
		if (bNeedConstruct)
		{
#if WITH_EDITOR
			InItemActor->Modify();
#endif
		}
		
		InItemActor->ItemEntry.ItemDefinition = InItemDefinition;
		if (const auto CDO = InItemDefinition->GetSlotDataDefinitionCDO())
		{
			InItemActor->ItemEntry.ItemSlotData = CDO->GetDefaultSlotData(InItemDefinition, InItemActor); // 修复：由物品 Actor 持有新实例。
		}

		if (bNeedConstruct)
		{
			InItemActor->OnConstruction(InItemActor->GetTransform());
#if WITH_EDITOR
			// ReSharper disable once CppExpressionWithoutSideEffects
			InItemActor->MarkPackageDirty();
#endif
		}
	}
}

FInventoryItemEntrySaveData UInventorySystemLibrary::GetItemEntrySaveData(const FInventoryItemEntry& ItemEntry)
{
	FInventoryItemEntrySaveData SaveData;
	SaveData.SaveEntry(ItemEntry);
	return SaveData;
}

void UInventorySystemLibrary::LoadItemEntrySaveData(FInventoryItemEntry& ItemEntry,
	const FInventoryItemEntrySaveData& InSaveData, UObject* OuterObject)
{
	InSaveData.LoadEntry(ItemEntry, OuterObject);
}

FInventoryItemListSaveData UInventorySystemLibrary::GetInventorySaveData(const FInventoryItemList& ItemList)
{
	FInventoryItemListSaveData Result;
	Result.SaveList(ItemList);
	return Result;
}

void UInventorySystemLibrary::LoadInventorySaveData(FInventoryItemList& ItemList,
	const FInventoryItemListSaveData& InSaveData, UObject* OuterObject)
{
	InSaveData.LoadList(ItemList, OuterObject);
}
