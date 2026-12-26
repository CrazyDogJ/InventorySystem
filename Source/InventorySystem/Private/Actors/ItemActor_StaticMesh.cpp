// Fill out your copyright notice in the Description page of Project Settings.

#include "Actors/ItemActor_StaticMesh.h"

#include "InventoryItemDefinition.h"
#include "InventorySystem.h"
#include "InventorySystemSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AItemActor_StaticMesh::AItemActor_StaticMesh()
{
	PrimaryActorTick.bCanEverTick = true;
	RootStaticMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RootStaticMesh"));
	SetRootComponent(RootStaticMeshComponent);
	RootStaticMeshComponent->bApplyImpulseOnDamage = true;
	RootStaticMeshComponent->SetIsReplicated(true);
}

const FItemActorDesc_Static* AItemActor_StaticMesh::GetMeshDesc() const
{
	return ItemEntry.ItemDefinition ? ItemEntry.ItemDefinition->ItemActorDesc.GetPtr<FItemActorDesc_Static>() : nullptr;
}

bool AItemActor_StaticMesh::UsesRuntimeProfile(const FItemActorDesc_Static& Desc) const
{
	// A freshly dragged editor actor has no RF_WasLoaded yet. Sleep never changes the profile.
	return Desc.bSimulatePhysics && (!Desc.bLockPhysicsOnStart || (GetWorld()->IsGameWorld() && !IsPlacedItem()));
}

void AItemActor_StaticMesh::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// Cooked level actors may load serialized settings without rerunning construction.
	if (IsPlacedItem()) ApplyItemMeshSettings();
}

void AItemActor_StaticMesh::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && IsPlacedItem())
	{
		RootStaticMeshComponent->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::OnItemBeginOverlap);
	}
	else
	{
		// The new component can inherit its template's dynamic delegates.
		RootStaticMeshComponent->OnComponentBeginOverlap.RemoveDynamic(this, &ThisClass::OnItemBeginOverlap);
	}
}

void AItemActor_StaticMesh::OnItemBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority() || !HasActorBegunPlay() || !IsPlacedItem() || IsActorBeingDestroyed()
		|| !IsValid(OtherActor) || OtherActor == this || !IsValid(OtherComp)) return;

	const auto* Desc = GetMeshDesc();
	if (!Desc || !Desc->bSimulatePhysics || !Desc->bLockPhysicsOnStart || !Desc->bActivateOnOverlap) return;
	// A trigger volume can request an overlap even when the item blocks its object type.
	if (RootStaticMeshComponent->GetCollisionResponseToChannel(OtherComp->GetCollisionObjectType()) != ECR_Overlap) return;
	if (const auto* OtherItem = Cast<AItemActor_StaticMesh>(OtherActor))
	{
		const auto* OtherDesc = OtherItem->GetMeshDesc();
		if (!OtherDesc || !OtherItem->UsesRuntimeProfile(*OtherDesc)) return;
	}
	Interact();
}

void AItemActor_StaticMesh::NotifyHit(class UPrimitiveComponent* MyComp, AActor* Other,
	class UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal,
	FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	// A placed item that started with physics unlocked also needs a runtime identity on contact.
	const auto* Desc = GetMeshDesc();
	if (Desc && MyComp == RootStaticMeshComponent && (Desc->bActivateOnHit || !Desc->bLockPhysicsOnStart))
	{
		Interact();
	}
}

float AItemActor_StaticMesh::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	class AController* EventInstigator, AActor* DamageCauser)
{
	const float AppliedDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	const auto* Desc = GetMeshDesc();
	if (AppliedDamage != 0.f && Desc && Desc->bLockPhysicsOnStart && Desc->bActivateOnDamage)
	{
		Interact();
	}
	
	return AppliedDamage;
}

void AItemActor_StaticMesh::Interact()
{
	const auto* Desc = GetMeshDesc();
	if (HasAuthority() && HasActorBegunPlay() && Desc && Desc->bSimulatePhysics)
	{
		TransToRuntimeActor();
	}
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

void AItemActor_StaticMesh::FellOutOfWorld(const class UDamageType& dmgType)
{
	if (!OnFellOutOfWorld())
	{
		Super::FellOutOfWorld(dmgType);
	}
}

void AItemActor_StaticMesh::ApplyItemMeshSettings()
{
	const auto* Desc = GetMeshDesc();
	if (!Desc || !RootStaticMeshComponent || IsActorBeingDestroyed())
	{
		return;
	}

	if (HasAuthority() || !RootStaticMeshComponent->GetIsReplicated())
	{
		RootStaticMeshComponent->SetStaticMesh(Desc->StaticMesh);
		SetActorScale3D(Desc->Scale);
	}

	// Clear stale slots when a material override is removed or the array shrinks.
	const int32 SlotCount = FMath::Max(RootStaticMeshComponent->GetNumOverrideMaterials(), Desc->OverrideMaterials.Num());
	for (int32 Index = 0; Index < SlotCount; ++Index)
	{
		RootStaticMeshComponent->SetMaterial(Index, Desc->OverrideMaterials.IsValidIndex(Index) ? Desc->OverrideMaterials[Index].Get() : nullptr);
	}

	const bool bRuntime = UsesRuntimeProfile(*Desc);
	RootStaticMeshComponent->SetGenerateOverlapEvents(true);
	FName ProfileName;
	if (Desc->ResolveCollisionProfile(bRuntime, ProfileName))
	{
		RootStaticMeshComponent->SetCollisionProfileName(ProfileName);
	}
	else
	{
		UE_LOG(LogInventorySystem, Warning, TEXT("%s: missing or incompatible %s collision profile '%s'. Using built-in item responses."),
			*GetPathNameSafe(ItemEntry.ItemDefinition), bRuntime ? TEXT("runtime") : TEXT("static"), *ProfileName.ToString());
		// Another host project may not have installed the presets. Keep interaction traces blocking.
		FCollisionResponseContainer Responses(ECR_Block);
		Responses.SetResponse(COLLISION_GIZMO, ECR_Ignore);
		if (!bRuntime)
		{
			Responses.SetResponse(ECC_Pawn, ECR_Overlap);
			Responses.SetResponse(ECC_PhysicsBody, ECR_Overlap);
			Responses.SetResponse(ECC_Vehicle, ECR_Overlap);
		}
		RootStaticMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		RootStaticMeshComponent->SetCollisionObjectType(ECC_PhysicsBody);
		RootStaticMeshComponent->SetCollisionResponseToChannels(Responses);
	}

	RootStaticMeshComponent->SetMassOverrideInKg(NAME_None, Desc->MassOverrideInKg, Desc->bShouldOverrideMass);
	RootStaticMeshComponent->SetNotifyRigidBodyCollision(HasAuthority() && IsPlacedItem() && Desc->bSimulatePhysics
		&& (!Desc->bLockPhysicsOnStart || Desc->bActivateOnHit));
	if (HasAuthority() || !IsReplicatingMovement())
	{
		RootStaticMeshComponent->SetSimulatePhysics(bRuntime);
	}
	else
	{
		// Movement may have arrived before the root had a physics body.
		SyncReplicatedPhysicsSimulation();
	}
}

FItemActorDesc_Static::FItemActorDesc_Static()
	: StaticCollisionProfile(FName(TEXT("StaticMeshItem")))
	, RuntimeCollisionProfile(FName(TEXT("RuntimeMeshItem")))
{
	ItemActorClassOverride = GetDefault<UInventorySystemSettings>()->GetStaticMeshItemActorClass();
}

bool FItemActorDesc_Static::ResolveCollisionProfile(bool bRuntime, FName& OutName) const
{
	OutName = bRuntime ? RuntimeCollisionProfile.Name : StaticCollisionProfile.Name;
	const UCollisionProfile* Profiles = UCollisionProfile::Get();
	if (const FName* Redirect = Profiles->LookForProfileRedirect(OutName))
	{
		OutName = *Redirect;
	}

	FCollisionResponseTemplate Profile;
	if (!Profiles->GetProfileTemplate(OutName, Profile)) return false;
	if (bRuntime) return CollisionEnabledHasPhysics(Profile.CollisionEnabled);
	if (!bSimulatePhysics || !bLockPhysicsOnStart) return true;
	return (!bActivateOnOverlap || CollisionEnabledHasQuery(Profile.CollisionEnabled))
		&& (!bActivateOnHit || CollisionEnabledHasPhysics(Profile.CollisionEnabled));
}
