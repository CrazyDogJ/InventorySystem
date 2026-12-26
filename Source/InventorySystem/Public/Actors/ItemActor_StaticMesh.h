// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "InventoryItemActor.h"
#include "InventoryUtility.h"
#include "Engine/CollisionProfile.h"
#include "ItemActor_StaticMesh.generated.h"

struct FItemActorDesc_Static;

/** Placed meshes can be activated once. Runtime meshes keep their physics profile even when asleep. */
UCLASS()
class INVENTORYSYSTEM_API AItemActor_StaticMesh : public AInventoryItemActor
{
	GENERATED_BODY()

public:
	AItemActor_StaticMesh();

	UPROPERTY(BlueprintReadOnly, VisibleAnywhere, Category = "Item Actor")
	UStaticMeshComponent* RootStaticMeshComponent;

	virtual void NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other, class UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;
	
	void Interact();
	
	UFUNCTION(BlueprintImplementableEvent)
	bool OnFellOutOfWorld();
	
protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void OnRep_ItemEntry() override;
	
	virtual void FellOutOfWorld(const class UDamageType& dmgType) override;

private:
	UFUNCTION()
	void OnItemBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	const FItemActorDesc_Static* GetMeshDesc() const;
	bool UsesRuntimeProfile(const FItemActorDesc_Static& Desc) const;
	void ApplyItemMeshSettings();
};

/** Default static mesh item actor. */
USTRUCT(BlueprintType)
struct INVENTORYSYSTEM_API FItemActorDesc_Static : public FItemActorDescBase
{
	GENERATED_BODY()

	FItemActorDesc_Static();
	
	/** Item actor class override. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TSubclassOf<AItemActor_StaticMesh> ItemActorClassOverride;
	
	/** Item mesh. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	UStaticMesh* StaticMesh = nullptr;

	/** Override materials for static mesh. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere)
	TArray<TObjectPtr<UMaterialInterface>> OverrideMaterials;
	
	/** Should item simulate physics. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Physics")
	bool bSimulatePhysics = true;

	/** Lock placed items until activation. Drops and restored runtime items always start unlocked. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Physics", meta = (EditCondition = bSimulatePhysics))
	bool bLockPhysicsOnStart = true;

	/** Should override the item mass. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Mass")
	bool bShouldOverrideMass = false;

	/** Item mass. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Mass", meta = (EditCondition = bShouldOverrideMass, Units = "kg"))
	float MassOverrideInKg = 1.0f;

	/** Used by locked placements and items without physics simulation. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Collision")
	FCollisionProfileName StaticCollisionProfile;

	/** Used by drops, activated items and placements with physics unlocked. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Collision", meta = (EditCondition = "bSimulatePhysics"))
	FCollisionProfileName RuntimeCollisionProfile;

	/** Only object channels set to Overlap on the static profile can trigger activation. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Activation", meta = (EditCondition = "bSimulatePhysics && bLockPhysicsOnStart"))
	bool bActivateOnOverlap = true;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Activation", meta = (EditCondition = "bSimulatePhysics && bLockPhysicsOnStart"))
	bool bActivateOnDamage = true;

	/** Blocking hits may impart an impulse before the item unlocks. */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Activation", meta = (EditCondition = "bSimulatePhysics && bLockPhysicsOnStart"))
	bool bActivateOnHit = false;

	bool ResolveCollisionProfile(bool bRuntime, FName& OutName) const;

	virtual TSubclassOf<AInventoryItemActor> GetItemActorClass() const override { return ItemActorClassOverride; }
	virtual bool IsDataValid() const override { return ItemActorClassOverride && StaticMesh != nullptr; }
};
