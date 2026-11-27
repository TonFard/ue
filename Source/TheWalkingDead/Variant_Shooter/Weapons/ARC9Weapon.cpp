// Copyright Epic Games, Inc. All Rights Reserved.

#include "ARC9Weapon.h"
#include "ARC9ShellCasing.h"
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

AARC9Weapon::AARC9Weapon()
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

void AARC9Weapon::BeginPlay()
{
	Super::BeginPlay();
}

void AARC9Weapon::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	ClearSoundTimers();
	RestoreFirstPersonRig();

	Super::EndPlay(EndPlayReason);
}

void AARC9Weapon::ActivateWeapon(const FName& OwnerTag)
{
	Super::ActivateWeapon(OwnerTag);

	SetupFirstPersonRig();
	RefreshSuppressor();
	PlayIdle();
}

void AARC9Weapon::DeactivateWeapon()
{
	State = EARC9ActionState::Idle;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ActionTimer);
		World->GetTimerManager().ClearTimer(EjectTimer);
		World->GetTimerManager().ClearTimer(FireLockTimer);
	}
	ClearSoundTimers();

	RestoreFirstPersonRig();

	Super::DeactivateWeapon();
}

void AARC9Weapon::Tick(float DeltaSeconds)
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

void AARC9Weapon::SetupFirstPersonRig()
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

void AARC9Weapon::RestoreFirstPersonRig()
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

void AARC9Weapon::RefreshSuppressor()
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

void AARC9Weapon::SetSuppressed(bool bInSuppressed)
{
	bSuppressed = bInSuppressed;
	RefreshSuppressor();
}

// ---------------------------------------------------------------- animation

void AARC9Weapon::PlayOn(USkeletalMeshComponent* Mesh, UAnimSequence* Anim, bool bLoop) const
{
	if (!Mesh || !Anim)
	{
		return;
	}

	Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Mesh->PlayAnimation(Anim, bLoop);
}

void AARC9Weapon::PlayIdle()
{
	PlayOn(OwnerFirstPersonMesh.Get(), ArmsIdle, false);
	PlayOn(GetFirstPersonMesh(), GunIdle, false);
}

void AARC9Weapon::PlayAction(UAnimSequence* ArmsAnim, UAnimSequence* GunAnim)
{
	PlayOn(OwnerFirstPersonMesh.Get(), ArmsAnim, false);
	PlayOn(GetFirstPersonMesh(), GunAnim, false);
}

// ---------------------------------------------------------------- firing

void AARC9Weapon::StartFiring()
{
	bIsFiring = true;

	if (!WeaponOwner || IsHidden())
	{
		return;
	}

	// still working the bolt or reloading
	if (State != EARC9ActionState::Idle)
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

void AARC9Weapon::StopFiring()
{
	bIsFiring = false;
}

void AARC9Weapon::Fire()
{
	if (!WeaponOwner || State != EARC9ActionState::Idle || CurrentBullets <= 0)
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

void AARC9Weapon::FireProjectile(const FVector& TargetLocation)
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

void AARC9Weapon::PlayShotFx()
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

void AARC9Weapon::StartCycle()
{
	State = EARC9ActionState::Cycling;

	PlayAction(ArmsCycle, GunCycle);

	// bolt foley, timed like the ARC9 cycle animation
	FARC9SoundEvent BoltOpen;
	BoltOpen.Sound = BoltOpenSound;
	BoltOpen.Time = 0.22f;
	ScheduleSound(BoltOpen);

	FARC9SoundEvent Cloth;
	Cloth.Sound = BoltClothSound;
	Cloth.Time = 0.35f;
	ScheduleSound(Cloth);

	FARC9SoundEvent BoltClose;
	BoltClose.Sound = BoltCloseSound;
	BoltClose.Time = 0.60f;
	ScheduleSound(BoltClose);

	// casing out of the port
	GetWorldTimerManager().SetTimer(EjectTimer, this, &AARC9Weapon::EjectCasing, EjectTime, false);

	// semi auto weapons can fire again before the recoil animation has played out
	const float Lock = FireLockTime >= 0.0f ? FireLockTime : CycleTime;
	if (Lock < CycleTime)
	{
		GetWorldTimerManager().SetTimer(FireLockTimer, this, &AARC9Weapon::UnlockFiring, FMath::Max(Lock, 0.01f), false);
	}

	// end of the action animation
	GetWorldTimerManager().SetTimer(ActionTimer, this, &AARC9Weapon::FinishCycle, FMath::Max(CycleTime, 0.1f), false);
}

void AARC9Weapon::UnlockFiring()
{
	// the recoil animation keeps playing, the trigger is just live again
	if (State == EARC9ActionState::Cycling)
	{
		State = EARC9ActionState::Idle;
	}
}

void AARC9Weapon::FinishCycle()
{
	State = EARC9ActionState::Idle;
	PlayIdle();

	// out of ammo: reload on its own, the character has no reload input yet
	if (CurrentBullets <= 0)
	{
		StartReload();
	}
}

void AARC9Weapon::StartReload()
{
	if (!WeaponOwner || State == EARC9ActionState::Reloading)
	{
		return;
	}

	State = EARC9ActionState::Reloading;

	PlayAction(ArmsReload, GunReload);

	for (const FARC9SoundEvent& Event : ReloadSounds)
	{
		ScheduleSound(Event);
	}

	GetWorldTimerManager().SetTimer(ActionTimer, this, &AARC9Weapon::FinishReload, FMath::Max(ReloadTime, 0.1f), false);
}

void AARC9Weapon::FinishReload()
{
	State = EARC9ActionState::Idle;

	CurrentBullets = MagazineSize;
	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}

	PlayIdle();
}

void AARC9Weapon::EjectCasing()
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

	AARC9ShellCasing* Casing = GetWorld()->SpawnActor<AARC9ShellCasing>(CasingClass, EjectTransform, SpawnParams);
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

void AARC9Weapon::ScheduleSound(const FARC9SoundEvent& Event)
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

void AARC9Weapon::PlaySoundEvent(const FARC9SoundEvent& Event)
{
	if (!Event.Sound)
	{
		return;
	}

	const float Pitch = FMath::FRandRange((float)Event.PitchRange.X, (float)Event.PitchRange.Y);
	UGameplayStatics::PlaySound2D(this, Event.Sound, Event.Volume, Pitch);
}

void AARC9Weapon::ClearSoundTimers()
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
