// Copyright Epic Games, Inc. All Rights Reserved.

#include "Kar98kShellCasing.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AKar98kShellCasing::AKar98kShellCasing()
{
	PrimaryActorTick.bCanEverTick = false;

	CasingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Casing Mesh"));
	RootComponent = CasingMesh;

	CasingMesh->SetCollisionProfileName(FName("PhysicsActor"));
	CasingMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CasingMesh->SetNotifyRigidBodyCollision(true);
	CasingMesh->SetSimulatePhysics(false);
	CasingMesh->SetMobility(EComponentMobility::Movable);
	CasingMesh->bCastDynamicShadow = false;
}

void AKar98kShellCasing::BeginPlay()
{
	Super::BeginPlay();

	if (CasingStaticMesh)
	{
		CasingMesh->SetStaticMesh(CasingStaticMesh);
	}

	CasingMesh->OnComponentHit.AddDynamic(this, &AKar98kShellCasing::OnCasingHit);

	SetLifeSpan(LifeSpanSeconds);
}

void AKar98kShellCasing::Launch(const FVector& Direction, float Speed)
{
	CasingMesh->SetSimulatePhysics(true);

	const FVector Impulse = Direction.GetSafeNormal() * Speed * CasingMesh->GetMass();
	CasingMesh->AddImpulse(Impulse, NAME_None, false);

	// spin it so it tumbles
	CasingMesh->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-400.0f, 400.0f),
		FMath::FRandRange(-400.0f, 400.0f), FMath::FRandRange(-400.0f, 400.0f)), NAME_None, false);
}

void AKar98kShellCasing::OnCasingHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	UWorld* World = GetWorld();
	if (!World || BounceSounds.Num() == 0)
	{
		return;
	}

	// don't machine gun the tinkle
	const float Now = World->GetTimeSeconds();
	if (Now - LastBounceTime < BounceCooldown)
	{
		return;
	}

	if (CasingMesh->GetPhysicsLinearVelocity().Size() < MinBounceSpeed)
	{
		return;
	}

	LastBounceTime = Now;

	if (USoundBase* Bounce = BounceSounds[FMath::RandRange(0, BounceSounds.Num() - 1)])
	{
		UGameplayStatics::PlaySoundAtLocation(this, Bounce, Hit.ImpactPoint, BounceVolume,
			FMath::FRandRange(0.9f, 1.15f));
	}
}
