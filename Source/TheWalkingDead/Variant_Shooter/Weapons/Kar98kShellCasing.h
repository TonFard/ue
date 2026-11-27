// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Kar98kShellCasing.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class USoundBase;

/**
 *  Spent rifle case. Simple physics actor: thrown out of the ejection port, tinkles when it lands.
 */
UCLASS()
class THEWALKINGDEAD_API AKar98kShellCasing : public AActor
{
	GENERATED_BODY()

public:

	/** Constructor */
	AKar98kShellCasing();

	/** Throws the case in the given direction */
	void Launch(const FVector& Direction, float Speed);

protected:

	/** Gameplay init */
	virtual void BeginPlay() override;

	/** Bounce sound on impact */
	UFUNCTION()
	void OnCasingHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Casing mesh */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> CasingMesh;

	/** How long the case sticks around */
	UPROPERTY(EditAnywhere, Category="Casing", meta = (ClampMin = 0.5, Units = "s"))
	float LifeSpanSeconds = 5.0f;

	/** Case mesh, set in the blueprint */
	UPROPERTY(EditAnywhere, Category="Casing")
	TObjectPtr<UStaticMesh> CasingStaticMesh;

	/** Bounce sounds, picked at random */
	UPROPERTY(EditAnywhere, Category="Casing")
	TArray<TObjectPtr<USoundBase>> BounceSounds;

	/** Minimum impact speed for a bounce sound */
	UPROPERTY(EditAnywhere, Category="Casing", meta = (ClampMin = 0.0))
	float MinBounceSpeed = 60.0f;

	/** Bounce sound volume */
	UPROPERTY(EditAnywhere, Category="Casing", meta = (ClampMin = 0.0, ClampMax = 4.0))
	float BounceVolume = 0.55f;

	/** Shortest gap between two bounce sounds */
	UPROPERTY(EditAnywhere, Category="Casing", meta = (ClampMin = 0.0, Units = "s"))
	float BounceCooldown = 0.08f;

	/** World time of the last bounce sound */
	float LastBounceTime = -10.0f;
};
