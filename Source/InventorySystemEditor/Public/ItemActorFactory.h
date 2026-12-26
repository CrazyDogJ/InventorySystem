// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InventoryUtility.h"
#include "ActorFactories/ActorFactory.h"
#include "ItemActorFactory.generated.h"

/**
 * 
 */
UCLASS()
class INVENTORYSYSTEMEDITOR_API UItemActorFactory : public UActorFactory
{
	GENERATED_BODY()

public:
	UItemActorFactory(const FObjectInitializer& ObjectInitializer);

	// Only the migration tool supplies an existing entry in EditorReplacedActor.
	// Ordinary replacements with a different asset still need default slot data.
	bool bMigrateExistingEntry = false;

	FItemActorDescBase* GetItemActorDesc(const FAssetData& AssetData);
	
	virtual bool CanCreateActorFrom(const FAssetData& AssetData, FText& OutErrorMsg) override;
	virtual AActor* SpawnActor(UObject* InAsset, ULevel* InLevel, const FTransform& InTransform, const FActorSpawnParameters& InSpawnParams) override;
	virtual FString GetDefaultActorLabel(UObject* Asset) const override;

};
