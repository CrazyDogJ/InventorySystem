// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InventoryUtility.h"
#include "InventoryListContainer.h"
#include "InventorySaveGame.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "InventorySystemLibrary.generated.h"

class UInventoryUserWidget;
class UInventoryItemProcessor;
class UInventoryContainerComponent;

/**
 * Inventory system blueprint function library.
 */
UCLASS()
class INVENTORYSYSTEM_API UInventorySystemLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintCallable, Category="Inventory System|Instanced Struct")
	static const UScriptStruct* GetInstancedStructType(const FInstancedStruct InstancedStruct);

	UFUNCTION(BlueprintCallable, Category="Inventory System|Instanced Struct")
	static int FindInstanceStructByType(TArray<FInstancedStruct> InstanceStructs, UScriptStruct* StructType);

	UFUNCTION(BlueprintCallable, Category="Inventory System|Inventory Manage", BlueprintAuthorityOnly)
	static UInventoryItemInstance* NewItemInstance(UObject* Outer, UInventoryItemDefinition* ItemDefinition);

	// Mark item at index dirty after you change data in a slot.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void MarkIndexDirty(UPARAM(ref)FInventoryItemList& ItemList, TArray<int> Indices);
	
	UFUNCTION(BlueprintCallable, Category="Inventory System|Instanced Struct")
	static void MarkSingleIndexDirty(FInventoryItemList& ItemList, int Index);
	
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void AddEmptySlots(UPARAM(ref)FInventoryItemList& ItemList, int Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void RemoveSlots(UPARAM(ref)FInventoryItemList& ItemList, TArray<int32> Indices);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void EmptyAllSlots(UPARAM(ref)FInventoryItemList& ItemList);
	
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void EmptySlots(UPARAM(ref)FInventoryItemList& ItemList, TArray<int32> Indices);

	UFUNCTION(BlueprintPure, Category = "Inventory System|Inventory Manage")
	static UInventoryItemDefinition* GetItemDefinition(UPARAM(ref)FInventoryItemList& ItemList, int Index);
	
	/** Will return nullptr if slot has no item instance. */
	UFUNCTION(BlueprintPure, Category = "Inventory System|Inventory Manage")
	static UInventoryItemInstance* GetItemInstance(UPARAM(ref)FInventoryItemList& ItemList, int Index);

	UFUNCTION(BlueprintPure, Category = "Inventory System|Inventory Manage")
	static bool IsItemEntryEmpty(const FInventoryItemEntry& ItemEntry);
	
	UFUNCTION(BlueprintPure, Category = "Inventory System|Inventory Manage")
	static bool IsSlotEmpty(UPARAM(ref)FInventoryItemList& ItemList, int Index, bool& Empty);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|Inventory Manage")
	static int FindFirstEmptySlot(const FInventoryItemList& ItemList);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|Inventory Manage")
	static int FindFirstValidEmptySlot(const FInventoryItemList& ItemList, const UInventoryItemDefinition* ItemDefinition);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Item List Events")
	static void AssignItemAddEvent(UPARAM(ref)FInventoryItemList& ItemList, FOnFastArraySerializerStaticEvent AddEvent);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|Item List Events")
	static void AssignItemRemoveEvent(UPARAM(ref)FInventoryItemList& ItemList, FOnFastArraySerializerStaticEvent AddEvent);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|Item List Events")
	static void AssignItemChangeEvent(UPARAM(ref)FInventoryItemList& ItemList, FOnFastArraySerializerStaticEvent AddEvent);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|User Widget", meta=(DeterminesOutputType="InUserWidgetClass"))
	static UInventoryUserWidget* CreateInventoryUserWidget(APlayerController* OwningController, TSubclassOf<UInventoryUserWidget> InUserWidgetClass,
		UInventoryContainerComponent* InItemListComp, int Index);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|User Widget")
	static TSubclassOf<UInventoryUserWidget> GetUserWidgetClassByInterface(TSubclassOf<UInterface> InInterface);

	UFUNCTION(BlueprintCallable, Category = "Inventory System|User Widget")
	static TArray<TSubclassOf<UInventoryUserWidget>> GetUserWidgetsByItemInstance(UInventoryItemInstance* InItemInstance);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage", meta=(WorldContext = "WorldContextObject"))
	static AInventoryItemActor* DropItemActor(const UObject* WorldContextObject, const FTransform& ActorTransform, const FInventoryItemEntry& ItemEntry);

	UFUNCTION(BlueprintPure, Category = "Inventory System|Inventory Manage")
	static bool IsItemAllowed(const FInventoryItemEntry& Entry, const UInventoryItemDefinition* ItemDef);
	
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Inventory System|Inventory Manage")
	static void SetItemSlotFilter(UPARAM(ref)FInventoryItemList& ItemList, int32 Index, const FItemSlotFilter& Filter);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Inventory Manage")
	static void ChangeItemStackMapping(UPARAM(ref)FItemStackMapping& ItemStackMapping,
		const TSoftObjectPtr<UInventoryItemDefinition>& InItemDefinition, const int DeltaAmount);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Inventory Manage")
	static void AssignItemStackChangeEvent(UPARAM(ref)FItemStackMapping& ItemStackMapping, FItemStackMappingStaticEvent ChangeEvent);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|PCG")
	static void SetupItemActor(AInventoryItemActor* InItemActor, UInventoryItemDefinition* InItemDefinition, bool bNeedConstruct = false);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Save Game")
	static FInventoryItemEntrySaveData GetItemEntrySaveData(const FInventoryItemEntry& ItemEntry);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Save Game")
	static void LoadItemEntrySaveData(UPARAM(ref)FInventoryItemEntry& ItemEntry, const FInventoryItemEntrySaveData& InSaveData, UObject* OuterObject = nullptr);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Save Game")
	static FInventoryItemListSaveData GetInventorySaveData(const FInventoryItemList& ItemList);
	
	UFUNCTION(BlueprintCallable, Category = "Inventory System|Save Game")
	static void LoadInventorySaveData(UPARAM(ref)FInventoryItemList& ItemList, const FInventoryItemListSaveData& InSaveData, UObject* OuterObject = nullptr);
};
