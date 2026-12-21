// Fill out your copyright notice in the Description page of Project Settings.

#include "Actors/ItemActor_StaticMesh.h"

#include "InventoryItemDefinition.h"
#include "InventorySystemSettings.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"

AItemActor_StaticMesh::AItemActor_StaticMesh()
{
	PrimaryActorTick.bCanEverTick = true;
	RootStaticMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RootStaticMesh"));
	SetRootComponent(RootStaticMeshComponent);
	RootStaticMeshComponent->bApplyImpulseOnDamage = true;
	RootStaticMeshComponent->SetIsReplicated(true);
}

void AItemActor_StaticMesh::NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other,
	class UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal,
	FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	// A placed item that started with physics unlocked also needs a runtime identity on contact.
	if (bReceiveHitAndDamage || (HasAnyFlags(RF_WasLoaded) && RootStaticMeshComponent->IsSimulatingPhysics()))
	{
		Interact();
	}
}

float AItemActor_StaticMesh::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	class AController* EventInstigator, AActor* DamageCauser)
{
	if (bReceiveHitAndDamage)
	{
		Interact();
	}
	
	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

void AItemActor_StaticMesh::PostTransRuntime()
{
	Interact();
}

void AItemActor_StaticMesh::OnRep_ItemEntry()
{
	Super::OnRep_ItemEntry();

	if (HasAuthority())
	{
		ApplyItemMeshSettings();
	}
	else
	{
		// Even material and collision setters can read the mesh while its component RepNotify is pending.
		GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::ApplyItemMeshSettings);
	}
}

void AItemActor_StaticMesh::ApplyItemMeshSettings()
{
	const auto* Desc = ItemEntry.ItemDefinition ? ItemEntry.ItemDefinition->ItemActorDesc.GetPtr<FItemActorDesc_Static>() : nullptr;
	if (!Desc || !RootStaticMeshComponent)
	{
		return;
	}

	if (HasAuthority() || !RootStaticMeshComponent->GetIsReplicated())
	{
		RootStaticMeshComponent->SetStaticMesh(Desc->StaticMesh);
		SetActorScale3D(Desc->Scale);
	}

	for (int32 Index = 0; Index < Desc->OverrideMaterials.Num(); ++Index)
	{
		if (UMaterialInterface* Material = Desc->OverrideMaterials[Index])
		{
			RootStaticMeshComponent->SetMaterial(Index, Material);
		}
	}

	RootStaticMeshComponent->SetMassOverrideInKg(NAME_None, Desc->MassOverrideInKg, Desc->bShouldOverrideMass);
	RootStaticMeshComponent->SetCollisionObjectType(Desc->CollisionChannel);
	RootStaticMeshComponent->SetCollisionResponseToChannels(Desc->MeshCollisionResponseContainer);
	if (HasAuthority() || !IsReplicatingMovement())
	{
		RootStaticMeshComponent->SetSimulatePhysics(Desc->bSimulatePhysics && !Desc->bLockPhysicsOnStart);
	}
	else
	{
		// Movement may have arrived before the root had a physics body.
		SyncReplicatedPhysicsSimulation();
	}
	RegisterWakeEvents(Desc->bSimulatePhysics && Desc->bLockPhysicsOnStart);
}

void AItemActor_StaticMesh::RegisterWakeEvents(const bool bRegisterOrNot)
{
	bReceiveHitAndDamage = bRegisterOrNot;
	RootStaticMeshComponent->BodyInstance.SetInstanceNotifyRBCollision(bReceiveHitAndDamage);
}

void AItemActor_StaticMesh::Interact()
{
	if (HasAuthority())
	{
		if (HasAnyFlags(RF_WasLoaded))
		{
			TransToRuntimeActor();
		}
		else
		{
			RootStaticMeshComponent->SetSimulatePhysics(true);
		}
	}
}

FItemActorDesc_Static::FItemActorDesc_Static()
{
	const auto Settings = GetDefault<UInventorySystemSettings>();
	ItemActorClassOverride = Settings->GetStaticMeshItemActorClass();
}
