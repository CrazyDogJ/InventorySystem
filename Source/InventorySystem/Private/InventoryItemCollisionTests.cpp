#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Actors/ItemActor_StaticMesh.h"
#include "InventoryItemDefinition.h"
#include "InventorySystemLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Tests/AutomationCommon.h"

namespace InventoryCollisionTests
{
	static UInventoryItemDefinition* MakeDefinition()
	{
		auto* Def = NewObject<UInventoryItemDefinition>();
		auto& Desc = Def->ItemActorDesc.InitializeAs<FItemActorDesc_Static>();
		Desc.StaticMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		Desc.ItemActorClassOverride = AItemActor_StaticMesh::StaticClass();
		Desc.bShouldOverrideMass = true;
		Desc.MassOverrideInKg = 3.5f;
		return Def;
	}

	static AItemActor_StaticMesh* Place(UWorld* World, UInventoryItemDefinition* Definition, float X)
	{
		const FTransform Transform(FVector(X, 0, 0));
		auto* Item = World->SpawnActorDeferred<AItemActor_StaticMesh>(AItemActor_StaticMesh::StaticClass(),
			Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		// Model a level-loaded actor without editing or saving a test map.
		Item->SetFlags(RF_WasLoaded);
		Item->ItemEntry.ItemDefinition = Definition;
		Item->FinishSpawning(Transform);
		return Item;
	}

	static UBoxComponent* MakeProbe(UWorld* World, ECollisionChannel Channel)
	{
		auto* Owner = World->SpawnActor<AActor>();
		auto* Probe = NewObject<UBoxComponent>(Owner);
		Owner->SetRootComponent(Probe);
		Probe->SetBoxExtent(FVector(10));
		Probe->SetWorldLocation(FVector(-500, 0, 0));
		Probe->SetGenerateOverlapEvents(true);
		Probe->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Probe->SetCollisionObjectType(Channel);
		Probe->SetCollisionResponseToAllChannels(ECR_Block);
		Probe->RegisterComponent();
		return Probe;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryItemOverlapTest, "InventorySystem.Collision.OverlapAndReplacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryItemOverlapTest::RunTest(const FString&)
{
	using namespace InventoryCollisionTests;
	FTestWorldWrapper Fixture;
	if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Fixture.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
	if (!Fixture.BeginPlayInTestWorld()) return false;

	auto* Def = MakeDefinition();
	auto* First = Place(World, Def, 0);
	auto* Second = Place(World, Def, 80);
	TestTrue(TEXT("Touching placements remain locked"), IsValid(First) && IsValid(Second));
	if (!IsValid(First) || !IsValid(Second)) return false;
	auto* Mesh = First->RootStaticMeshComponent;
	TestEqual(TEXT("Static profile"), Mesh->GetCollisionProfileName(), FName(TEXT("StaticMeshItem")));
	TestTrue(TEXT("PhysicsBody object"), Mesh->GetCollisionObjectType() == ECC_PhysicsBody);
	TestFalse(TEXT("Locked"), Mesh->IsSimulatingPhysics());
	TestTrue(TEXT("Pickup trace"), Mesh->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
	TestTrue(TEXT("Static overlap events"), Mesh->GetGenerateOverlapEvents());
	TestTrue(TEXT("Static mass setting"), FMath::IsNearlyEqual(Mesh->BodyInstance.GetMassOverride(), 3.5f));
	for (const auto Channel : { ECC_Vehicle, ECC_PhysicsBody })
	{
		TestTrue(TEXT("Static activation response"), Mesh->GetCollisionResponseToChannel(Channel) == ECR_Overlap);
	}
	auto* Trigger = MakeProbe(World, ECC_WorldDynamic);
	Trigger->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	Trigger->SetWorldLocation(FVector(-30, 0, 0));
	TestTrue(TEXT("Passive trigger ignored"), IsValid(First));
	auto* Probe = MakeProbe(World, ECC_Vehicle);
	Probe->SetWorldLocation(FVector(-30, 0, 0));
	TestFalse(TEXT("Vehicle overlap replaces first actor"), IsValid(First));
	TestFalse(TEXT("Runtime neighbor activates second actor"), IsValid(Second));

	const UCollisionProfile* Profiles = UCollisionProfile::Get();
	FCollisionResponseTemplate RuntimeProfile;
	if (!TestTrue(TEXT("Runtime preset installed"), Profiles->GetProfileTemplate(TEXT("RuntimeMeshItem"), RuntimeProfile))) return false;
	int32 Count = 0;
	for (TActorIterator<AItemActor_StaticMesh> It(World); It; ++It)
	{
		++Count;
		auto* Body = It->RootStaticMeshComponent;
		TestTrue(TEXT("Replacement retains definition"), It->ItemEntry.ItemDefinition == Def);
		TestFalse(TEXT("Replacement has runtime identity"), It->HasAnyFlags(RF_WasLoaded));
		TestEqual(TEXT("Runtime profile"), Body->GetCollisionProfileName(), FName(TEXT("RuntimeMeshItem")));
		TestTrue(TEXT("Simulation enabled"), Body->IsSimulatingPhysics());
		TestTrue(TEXT("Mass override retained"), FMath::IsNearlyEqual(Body->GetMass(), 3.5f));
		// Only the channels exposed to gameplay are part of a project's collision matrix.
		TestTrue(TEXT("Activated item blocks the vehicle"), Body->GetCollisionResponseToChannel(ECC_Vehicle) == ECR_Block);
		for (int32 Index = 0; Index < ECC_MAX; ++Index)
		{
			const auto Channel = static_cast<ECollisionChannel>(Index);
			if (Profiles->ConvertToObjectType(Channel) != ObjectTypeQuery_MAX || Profiles->ConvertToTraceType(Channel) != TraceTypeQuery_MAX)
			{
				TestTrue(FString::Printf(TEXT("Runtime respects preset for %s"), *Profiles->ReturnChannelNameFromContainerIndex(Index).ToString()),
					Body->GetCollisionResponseToChannel(Channel) == RuntimeProfile.ResponseToChannels.GetResponse(Channel));
			}
		}
		Body->PutAllRigidBodiesToSleep();
		TestEqual(TEXT("Sleep retains runtime profile"), Body->GetCollisionProfileName(), FName(TEXT("RuntimeMeshItem")));
	}
	TestEqual(TEXT("Exactly one replacement per actor"), Count, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryItemModesTest, "InventorySystem.Collision.ActivationAndDrop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryItemModesTest::RunTest(const FString&)
{
	using namespace InventoryCollisionTests;
	FTestWorldWrapper Fixture;
	if (!Fixture.CreateTestWorld(EWorldType::Game)) return false;
	UWorld* World = Fixture.GetTestWorld();
	World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
	if (!Fixture.BeginPlayInTestWorld()) return false;
	auto* Def = MakeDefinition();
	auto& Desc = Def->ItemActorDesc.GetMutable<FItemActorDesc_Static>();
	FInventoryItemEntry Entry;
	Entry.ItemDefinition = Def;
	auto* Drop = Cast<AItemActor_StaticMesh>(UInventorySystemLibrary::DropItemActor(World, FTransform::Identity, Entry));
	if (!TestNotNull(TEXT("Drop spawned"), Drop)) return false;
	TestTrue(TEXT("Drop bypasses placement lock"), Drop->RootStaticMeshComponent->IsSimulatingPhysics());
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, true);
	FObjectAndNameAsStringProxyArchive Save(Writer, false);
	Save.ArIsSaveGame = true;
	static_cast<UObject*>(Drop)->Serialize(Save);
	auto* Restored = World->SpawnActor<AItemActor_StaticMesh>(FVector(-1000, 0, 0), FRotator::ZeroRotator);
	FMemoryReader Reader(Bytes, true);
	FObjectAndNameAsStringProxyArchive Load(Reader, true);
	Load.ArIsSaveGame = true;
	static_cast<UObject*>(Restored)->Serialize(Load);
	TestTrue(TEXT("Archive round trip"), !Writer.IsError() && !Reader.IsError() && Restored->ItemEntry.ItemDefinition == Def);
	TestEqual(TEXT("Load retains runtime profile"), Restored->RootStaticMeshComponent->GetCollisionProfileName(), Desc.RuntimeCollisionProfile.Name);
	TestTrue(TEXT("Restored runtime item simulates"), Restored->RootStaticMeshComponent->IsSimulatingPhysics());

	Desc.bActivateOnOverlap = false;
	Desc.bActivateOnDamage = false;
	auto* Item = Place(World, Def, 500);
	auto* Probe = MakeProbe(World, ECC_PhysicsBody);
	Probe->SetWorldLocation(Item->GetActorLocation());
	Item->TakeDamage(1, FDamageEvent(), nullptr, nullptr);
	Item->NotifyHit(Item->RootStaticMeshComponent, Probe->GetOwner(), Probe, false, {}, {}, {}, FHitResult());
	TestTrue(TEXT("Disabled triggers ignored"), IsValid(Item));
	Desc.bActivateOnDamage = true;
	Item->TakeDamage(1, FDamageEvent(), nullptr, nullptr);
	TestFalse(TEXT("Damage activates"), IsValid(Item));

	Desc.bActivateOnHit = true;
	auto* HitItem = Place(World, Def, 1000);
	HitItem->NotifyHit(HitItem->RootStaticMeshComponent, Probe->GetOwner(), Probe, false, {}, {}, {}, FHitResult());
	TestFalse(TEXT("Opt-in hit activates"), IsValid(HitItem));
	Desc.bLockPhysicsOnStart = false;
	TestTrue(TEXT("Unlocked placement simulates"), Place(World, Def, 1500)->RootStaticMeshComponent->IsSimulatingPhysics());
	Desc.bLockPhysicsOnStart = true;
	Desc.bActivateOnOverlap = true;
	Desc.bActivateOnHit = false;
	auto* BodyItem = Place(World, Def, 1750);
	Probe->SetWorldLocation(BodyItem->GetActorLocation());
	TestFalse(TEXT("PhysicsBody activates"), IsValid(BodyItem));
	auto* PawnItem = Place(World, Def, 2250);
	FCollisionResponseTemplate StaticProfile;
	if (!TestTrue(TEXT("Static preset installed"), UCollisionProfile::Get()->GetProfileTemplate(Desc.StaticCollisionProfile.Name, StaticProfile))) return false;
	MakeProbe(World, ECC_Pawn)->SetWorldLocation(PawnItem->GetActorLocation());
	TestEqual(TEXT("Pawn activation follows the project's preset"), !IsValid(PawnItem), StaticProfile.ResponseToChannels.GetResponse(ECC_Pawn) == ECR_Overlap);
	FCollisionResponseTemplate CharacterProfile;
	if (UCollisionProfile::Get()->GetProfileTemplate(TEXT("CharacterMesh"), CharacterProfile))
	{
		auto* CharacterItem = Place(World, Def, 2500);
		auto* CharacterProbe = MakeProbe(World, CharacterProfile.ObjectType);
		CharacterProbe->SetCollisionProfileName(CharacterProfile.Name);
		CharacterProbe->SetWorldLocation(CharacterItem->GetActorLocation());
		TestFalse(TEXT("Project character mesh profile activates"), IsValid(CharacterItem));
	}
	Desc.bSimulatePhysics = false;
	auto* Decoration = Place(World, Def, 2000);
	Probe->SetWorldLocation(Decoration->GetActorLocation());
	Decoration->TakeDamage(1, FDamageEvent(), nullptr, nullptr);
	TestTrue(TEXT("Non-physical decoration remains static"), IsValid(Decoration) && !Decoration->RootStaticMeshComponent->IsSimulatingPhysics());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventoryItemEditorTest, "InventorySystem.Collision.EditorRefreshAndValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInventoryItemEditorTest::RunTest(const FString&)
{
	FTestWorldWrapper Fixture;
	if (!Fixture.CreateTestWorld(EWorldType::EditorPreview)) return false;
	auto* Def = InventoryCollisionTests::MakeDefinition();
	auto& Desc = Def->ItemActorDesc.GetMutable<FItemActorDesc_Static>();
	Desc.OverrideMaterials.Add(UMaterial::GetDefaultMaterial(MD_Surface));
	auto* Item = Fixture.GetTestWorld()->SpawnActor<AItemActor_StaticMesh>();
	UInventorySystemLibrary::SetupItemActor(Item, Def, true);
	auto* Mesh = Item->RootStaticMeshComponent;
	TestTrue(TEXT("Editor preview uses static preset"), Mesh->GetCollisionProfileName() == Desc.StaticCollisionProfile.Name);
	TestTrue(TEXT("Override applied"), Mesh->GetMaterial(0) == Desc.OverrideMaterials[0]);
	FPropertyChangedEvent Event(UInventoryItemDefinition::StaticClass()->FindPropertyByName(
		GET_MEMBER_NAME_CHECKED(UInventoryItemDefinition, ItemActorDesc)));
	Desc.OverrideMaterials.Reset();
	Desc.Scale = FVector(2);
	Desc.StaticCollisionProfile.Name = TEXT("OverlapAllDynamic");
	Def->PropertyChangedDelegate.Broadcast(Event);
	TestTrue(TEXT("Cleared override"), Mesh->OverrideMaterials.IsValidIndex(0) && Mesh->OverrideMaterials[0] == nullptr);
	TestTrue(TEXT("Updated scale"), Item->GetActorScale3D().Equals(Desc.Scale));
	TestEqual(TEXT("Updated profile"), Mesh->GetCollisionProfileName(), Desc.StaticCollisionProfile.Name);
	Desc.StaticCollisionProfile.Name = TEXT("MissingInventoryTestProfile");
	Desc.RuntimeCollisionProfile.Name = TEXT("OverlapAllDynamic");
	FDataValidationContext Context;
	TestTrue(TEXT("Reject invalid profiles"), Def->IsDataValid(Context) == EDataValidationResult::Invalid);
	TestEqual(TEXT("Both errors surfaced"), Context.GetNumErrors(), 2u);
	AddExpectedMessagePlain(TEXT("missing or incompatible static collision profile"), ELogVerbosity::Warning);
	Def->PropertyChangedDelegate.Broadcast(Event);
	TestTrue(TEXT("Fallback keeps vehicle overlap"), Mesh->GetCollisionResponseToChannel(ECC_Vehicle) == ECR_Overlap);
	TestTrue(TEXT("Fallback retains pickup"), Mesh->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
	return true;
}

#endif
