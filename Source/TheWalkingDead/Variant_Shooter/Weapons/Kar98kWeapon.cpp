// Copyright Epic Games, Inc. All Rights Reserved.

#include "Kar98kWeapon.h"
#include "Kar98kShellCasing.h"
#include "ShooterWeaponHolder.h"
#include "ShooterProjectile.h"
#include "TheWalkingDeadCharacter.h"

#include "Animation/AnimSequenceBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

AKar98kWeapon::AKar98kWeapon()
{
	PrimaryActorTick.bCanEverTick = true;

	// the ARC9 gun carries its muzzle / ejection port / attachment as bones, not sockets
	MuzzleSocketName = FName("tag_flash");

	// five round clip
	MagazineSize = 5;
	CurrentBullets = 5;

	// bolt action: one shot per cycle; StartFiring handles the pacing
	bFullAuto = false;
	RefireRate = 1.2333f;

	// sniper kick
	FiringRecoil = -2.0f;
	AimVariance = 0.8f;

	// fake suppressor mesh, hidden until it is fitted
	SuppressorComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Suppressor"));
	SuppressorComponent->SetCollisionProfileName(FName("NoCollision"));
	SuppressorComponent->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	SuppressorComponent->SetOnlyOwnerSee(true);
	SuppressorComponent->SetGenerateOverlapEvents(false);
	SuppressorComponent->SetCastShadow(false);
	SuppressorComponent->SetVisibility(false);
}

void AKar98kWeapon::BeginPlay()
{
	Super::BeginPlay();
}

void AKar98kWeapon::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ClearSoundTimers();
	RestoreFirstPersonRig();

	Super::EndPlay(EndPlayReason);
}

void AKar98kWeapon::ActivateWeapon(const FName& OwnerTag)
{
	Super::ActivateWeapon(OwnerTag);

	SetupFirstPersonRig();
	RefreshSuppressor();
	PlayIdle();
}

void AKar98kWeapon::DeactivateWeapon()
{
	State = EKar98kState::Idle;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActionTimer);
		World->GetTimerManager().ClearTimer(EjectTimer);
	}
	ClearSoundTimers();

	RestoreFirstPersonRig();

	Super::DeactivateWeapon();
}

void AKar98kWeapon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (RecoilTime <= 0.0f)
	{
		return;
	}

	USkeletalMeshComponent* GunMesh = GetFirstPersonMesh();
	if (!GunMesh)
	{
		RecoilTime = 0.0f;
		return;
	}

	RecoilTime = FMath::Max(0.0f, RecoilTime - DeltaSeconds);

	// ramp the kick out quickly at the start and ease it back in
	const float Alpha = FMath::Square(RecoilTime / FMath::Max(RecoilDuration, KINDA_SMALL_NUMBER));

	GunMesh->SetRelativeLocation(FVector(-RecoilDistance * Alpha, 0.0f, 0.0f));
	GunMesh->SetRelativeRotation(FRotator(-RecoilPitch * Alpha, 0.0f, 0.0f));

	if (RecoilTime <= 0.0f)
	{
		GunMesh->SetRelativeLocation(FVector::ZeroVector);
		GunMesh->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

// ---------------------------------------------------------------- rig

void AKar98kWeapon::SetupFirstPersonRig()
{
	ATheWalkingDeadCharacter* Character = Cast<ATheWalkingDeadCharacter>(GetOwner());
	USkeletalMeshComponent* CharacterMesh = Character ? Character->GetFirstPersonMesh() : nullptr;

	if (!CharacterMesh)
	{
		return;
	}

	// remember what the character looked like so we can put it back
	OwnerFirstPersonMesh = CharacterMesh;
	CachedOwnerMesh = CharacterMesh->GetSkeletalMeshAsset();
	CachedOwnerAnimClass = CharacterMesh->GetAnimInstance() ? CharacterMesh->GetAnimInstance()->GetClass() : nullptr;
	CachedOwnerAnimationMode = static_cast<uint8>(CharacterMesh->GetAnimationMode());

	// arms only body, driven by the baked ARC9 arm animations
	if (FirstPersonArmsMesh)
	{
		CharacterMesh->SetAnimInstanceClass(nullptr);
		CharacterMesh->SetSkeletalMeshAsset(FirstPersonArmsMesh);
	}
	CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	// parent the gun to the hand bone, exactly like the preview scene does
	USkeletalMeshComponent* GunMesh = GetFirstPersonMesh();
	if (GunMesh)
	{
		GunMesh->AttachToComponent(CharacterMesh, FAttachmentTransformRules::KeepRelativeTransform, AttachBone);
		GunMesh->SetRelativeLocation(FVector::ZeroVector);
		GunMesh->SetRelativeRotation(FRotator::ZeroRotator);
		GunMesh->SetRelativeScale3D(FVector(RigScale));
		GunMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	}
}

void AKar98kWeapon::RestoreFirstPersonRig()
{
	USkeletalMeshComponent* CharacterMesh = OwnerFirstPersonMesh.Get();
	if (!CharacterMesh)
	{
		return;
	}

	CharacterMesh->SetAnimationMode(static_cast<EAnimationMode::Type>(CachedOwnerAnimationMode));
	CharacterMesh->SetAnimInstanceClass(CachedOwnerAnimClass);
	CharacterMesh->SetSkeletalMeshAsset(CachedOwnerMesh.Get());

	OwnerFirstPersonMesh.Reset();
	CachedOwnerMesh.Reset();
	CachedOwnerAnimClass = nullptr;
}

void AKar98kWeapon::RefreshSuppressor()
{
	if (!SuppressorComponent)
	{
		return;
	}

	USkeletalMeshComponent* GunMesh = GetFirstPersonMesh();

	if (bSuppressed && SuppressorMesh && GunMesh)
	{
		SuppressorComponent->SetStaticMesh(SuppressorMesh);
		SuppressorComponent->AttachToComponent(GunMesh, FAttachmentTransformRules::KeepRelativeTransform, SilencerBone);
		SuppressorComponent->SetRelativeLocation(FVector::ZeroVector);
		SuppressorComponent->SetRelativeRotation(FRotator::ZeroRotator);
		SuppressorComponent->SetRelativeScale3D(FVector(RigScale));
		SuppressorComponent->SetVisibility(true);
	}
	else
	{
		SuppressorComponent->SetVisibility(false);
	}
}

void AKar98kWeapon::SetSuppressed(bool bInSuppressed)
{
	bSuppressed = bInSuppressed;
	RefreshSuppressor();
}

// ---------------------------------------------------------------- animation

void AKar98kWeapon::PlayOn(USkeletalMeshComponent* Mesh, UAnimSequence* Anim, bool bLoop) const
{
	if (!Mesh || !Anim)
	{
		return;
	}

	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->PlayAnimation(Anim, bLoop);
}

void AKar98kWeapon::PlayIdle()
{
	PlayOn(OwnerFirstPersonMesh.Get(), ArmsIdle, false);
	PlayOn(GetFirstPersonMesh(), GunIdle, false);
}

void AKar98kWeapon::PlayAction(UAnimSequence* ArmsAnim, UAnimSequence* GunAnim)
{
	PlayOn(OwnerFirstPersonMesh.Get(), ArmsAnim, false);
	PlayOn(GetFirstPersonMesh(), GunAnim, false);
}

// ---------------------------------------------------------------- firing

void AKar98kWeapon::StartFiring()
{
	bIsFiring = true;

	if (!WeaponOwner || IsHidden())
	{
		return;
	}

	// still working the bolt or reloading
	if (State != EKar98kState::Idle)
	{
		return;
	}

	// empty: no click-chasing, just reload (the character has no reload button)
	if (CurrentBullets <= 0)
	{
		StartReload();
		return;
	}

	Fire();
}

void AKar98kWeapon::StopFiring()
{
	bIsFiring = false;
}

void AKar98kWeapon::Fire()
{
	if (!WeaponOwner || State != EKar98kState::Idle || CurrentBullets <= 0)
	{
		return;
	}

	// bullet
	FireProjectile(WeaponOwner->GetWeaponTargetLocation());

	TimeOfLastShot = GetWorld()->GetTimeSeconds();

	// AI perception
	if (PawnOwner)
	{
		MakeNoise(ShotLoudness, PawnOwner, PawnOwner->GetActorLocation(), ShotNoiseRange, NoiseOwnerTag);
	}

	// consume one round; the clip is refilled by the reload, never automatically
	--CurrentBullets;
	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);

	// kick
	WeaponOwner->AddWeaponRecoil(FiringRecoil);
	RecoilTime = RecoilDuration;

	PlayShotFx();
	StartCycle();
}

void AKar98kWeapon::FireProjectile(const FVector& TargetLocation)
{
	if (!ProjectileClass)
	{
		return;
	}

	// same spawn as the base class, but without the base ammo bookkeeping
	const FTransform SpawnTransform = CalculateProjectileSpawnTransform(TargetLocation);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.TransformScaleMethod = ESpawnActorScaleMethod::OverrideRootScale;
	SpawnParams.Owner = GetOwner();
	SpawnParams.Instigator = PawnOwner;

	if (AShooterProjectile* Projectile = GetWorld()->SpawnActor<AShooterProjectile>(ProjectileClass, SpawnTransform, SpawnParams))
	{
		Projectile->SetNoiseTag(NoiseOwnerTag);
	}
}

void AKar98kWeapon::PlayShotFx()
{
	const float Pitch = FMath::FRandRange((float)FirePitchRange.X, (float)FirePitchRange.Y);

	const TArray<TObjectPtr<USoundBase>>& BodySounds = bSuppressed ? SuppressedFireSounds : FireSounds;
	const TArray<TObjectPtr<USoundBase>>& TailSounds = bSuppressed ? SuppressedFireTailSounds : FireTailSounds;

	if (BodySounds.Num() > 0)
	{
		if (USoundBase* Body = BodySounds[FMath::RandRange(0, BodySounds.Num() - 1)])
		{
			UGameplayStatics::PlaySound2D(this, Body, 1.0f, Pitch);
		}
	}

	if (TailSounds.Num() > 0)
	{
		if (USoundBase* Tail = TailSounds[FMath::RandRange(0, TailSounds.Num() - 1)])
		{
			UGameplayStatics::PlaySound2D(this, Tail, 0.9f, Pitch);
		}
	}

	USkeletalMeshComponent* GunMesh = GetFirstPersonMesh();
	if (!GunMesh)
	{
		return;
	}

	// a suppressor kills the flash
	if (!bSuppressed && MuzzleFlashSystem)
	{
		UNiagaraComponent* Flash = UNiagaraFunctionLibrary::SpawnSystemAttached(MuzzleFlashSystem, GunMesh, MuzzleBone,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
		if (Flash)
		{
			// random size and roll so no two flashes look the same
			const float S = FMath::FRandRange(0.8f, 1.2f);
			Flash->SetRelativeScale3D(FVector(S));
			Flash->SetRelativeRotation(FRotator(0.0f, 0.0f, FMath::FRandRange(0.0f, 360.0f)));
		}
	}

	if (BarrelSmokeSystem)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(BarrelSmokeSystem, GunMesh, MuzzleBone,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
	}
}

// ---------------------------------------------------------------- action flow

void AKar98kWeapon::StartCycle()
{
	State = EKar98kState::Cycling;

	PlayAction(ArmsCycle, GunCycle);

	// bolt foley, timed like the ARC9 cycle animation
	FKar98kSoundEvent BoltOpen;
	BoltOpen.Sound = BoltOpenSound;
	BoltOpen.Time = 0.22f;
	ScheduleSound(BoltOpen);

	FKar98kSoundEvent Cloth;
	Cloth.Sound = BoltClothSound;
	Cloth.Time = 0.35f;
	ScheduleSound(Cloth);

	FKar98kSoundEvent BoltClose;
	BoltClose.Sound = BoltCloseSound;
	BoltClose.Time = 0.60f;
	ScheduleSound(BoltClose);

	// casing out of the port
	GetWorldTimerManager().SetTimer(EjectTimer, this, &AKar98kWeapon::EjectCasing, EjectTime, false);

	// end of the bolt action
	GetWorldTimerManager().SetTimer(ActionTimer, this, &AKar98kWeapon::FinishCycle, FMath::Max(CycleTime, 0.1f), false);
}

void AKar98kWeapon::FinishCycle()
{
	State = EKar98kState::Idle;
	PlayIdle();

	// out of ammo: reload on its own, the character has no reload input yet
	if (CurrentBullets <= 0)
	{
		StartReload();
	}
}

void AKar98kWeapon::StartReload()
{
	if (!WeaponOwner || State == EKar98kState::Reloading)
	{
		return;
	}

	State = EKar98kState::Reloading;

	PlayAction(ArmsReload, GunReload);

	for (const FKar98kSoundEvent& Event : ReloadSounds)
	{
		ScheduleSound(Event);
	}

	GetWorldTimerManager().SetTimer(ActionTimer, this, &AKar98kWeapon::FinishReload, FMath::Max(ReloadTime, 0.1f), false);
}

void AKar98kWeapon::FinishReload()
{
	State = EKar98kState::Idle;

	CurrentBullets = MagazineSize;
	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}

	PlayIdle();
}

void AKar98kWeapon::EjectCasing()
{
	USkeletalMeshComponent* GunMesh = GetFirstPersonMesh();
	if (!GunMesh || !CasingClass)
	{
		return;
	}

	if (!GunMesh->DoesSocketExist(EjectBone))
	{
		return;
	}

	const FTransform EjectTransform = GunMesh->GetSocketTransform(EjectBone);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.Owner = this;

	AKar98kShellCasing* Casing = GetWorld()->SpawnActor<AKar98kShellCasing>(CasingClass, EjectTransform, SpawnParams);
	if (Casing)
	{
		// throw it out of the right side of the gun, slightly up and back
		const FVector Right = GunMesh->GetRightVector();
		const FVector Up = GunMesh->GetUpVector();
		const FVector Back = -GunMesh->GetForwardVector();
		const FVector LaunchDir = (Right * FMath::FRandRange(0.6f, 1.0f) + Up * FMath::FRandRange(0.5f, 0.9f) + Back * FMath::FRandRange(0.0f, 0.35f)).GetSafeNormal();

		Casing->Launch(LaunchDir, CasingSpeed);
	}
}

// ---------------------------------------------------------------- sound helpers

void AKar98kWeapon::ScheduleSound(const FKar98kSoundEvent& Event)
{
	if (!Event.Sound)
	{
		return;
	}

	FTimerHandle Handle;
	FTimerDelegate Delegate = FTimerDelegate::CreateWeakLambda(this, [this, Event]()
	{
		PlaySoundEvent(Event);
	});

	GetWorldTimerManager().SetTimer(Handle, Delegate, FMath::Max(Event.Time, 0.0f), false);
	SoundTimers.Add(Handle);
}

void AKar98kWeapon::PlaySoundEvent(const FKar98kSoundEvent& Event)
{
	if (!Event.Sound)
	{
		return;
	}

	const float Pitch = FMath::FRandRange((float)Event.PitchRange.X, (float)Event.PitchRange.Y);
	UGameplayStatics::PlaySound2D(this, Event.Sound, Event.Volume, Pitch);
}

void AKar98kWeapon::ClearSoundTimers()
{
	if (UWorld* World = GetWorld())
	{
		for (FTimerHandle& Handle : SoundTimers)
		{
			World->GetTimerManager().ClearTimer(Handle);
		}
	}

	SoundTimers.Reset();
}
