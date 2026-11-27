// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ShooterWeapon.h"
#include "ARC9Weapon.generated.h"

class USoundBase;
class UStaticMesh;
class USkeletalMesh;
class UAnimSequence;
class UNiagaraSystem;
class UStaticMeshComponent;
class USkeletalMeshComponent;

/** One scheduled foley event, timed from the start of the reload animation */
USTRUCT(BlueprintType)
struct FARC9SoundEvent
{
	GENERATED_BODY()

	/** Sound to play */
	UPROPERTY(EditAnywhere, Category="Sound")
	TObjectPtr<USoundBase> Sound = nullptr;

	/** Seconds after the start of the action */
	UPROPERTY(EditAnywhere, Category="Sound", meta = (ClampMin = 0.0, Units = "s"))
	float Time = 0.0f;

	/** Playback volume */
	UPROPERTY(EditAnywhere, Category="Sound", meta = (ClampMin = 0.0, ClampMax = 4.0))
	float Volume = 1.0f;

	/** Random pitch range */
	UPROPERTY(EditAnywhere, Category="Sound")
	FVector2D PitchRange = FVector2D(1.0f, 1.0f);
};

/** What the weapon is currently doing. Only Idle can fire. */
UENUM(BlueprintType)
enum class EARC9ActionState : uint8
{
	Idle,
	Cycling,
	Reloading
};

/**
 *  Data driven ARC9 viewmodel weapon (bolt action, semi auto pistol, ...).
 *  Uses the native ARC9 viewmodel: the gun mesh (and its own anim sequences) is attached to the
 *  character's ik_hand_gun bone, and the first person character plays the arm animations baked onto
 *  the UE Mannequin so the hands stay on the gun.
 *  Fire -> play the action animation -> the trigger is live again after FireLockTime (or the whole
 *  animation for bolt action weapons) -> reload when the clip runs dry.
 */
UCLASS()
class THEWALKINGDEAD_API AARC9Weapon : public AShooterWeapon
{
	GENERATED_BODY()

public:

	/** Constructor */
	AARC9Weapon();

	/** Re-applies the first person rig and the idle pose */
	virtual void ActivateWeapon(const FName& OwnerTag) override;

	/** Puts the owner's first person mesh back the way it was */
	virtual void DeactivateWeapon() override;

	/** Starts a shot, or the bolt action / reload if we are busy */
	virtual void StartFiring() override;

	/** Stops the trigger hold */
	virtual void StopFiring() override;

	/** Turns the suppressor on or off (changes sounds and the muzzle flash) */
	UFUNCTION(BlueprintCallable, Category="ARC9")
	void SetSuppressed(bool bInSuppressed);

	/** Is the suppressor fitted? */
	UFUNCTION(BlueprintPure, Category="ARC9")
	bool IsSuppressed() const { return bSuppressed; }

	/** Current state of the action */
	UFUNCTION(BlueprintPure, Category="ARC9")
	EARC9ActionState GetActionState() const { return State; }

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Drives the procedural recoil kick on the gun mesh */
	virtual void Tick(float DeltaSeconds) override;

	/** Fires one round. Does not touch ammo: Fire() owns the clip. */
	virtual void FireProjectile(const FVector& TargetLocation) override;

	/** Fires a shot: projectile, sound, flash, recoil, then the bolt cycle */
	virtual void Fire();

	// ---- rig ----

	/** Swaps the owner's first person mesh to the arms, re-parents the gun onto ik_hand_gun */
	void SetupFirstPersonRig();

	/** Restores the owner's first person mesh */
	void RestoreFirstPersonRig();

	/** Attaches or removes the suppressor mesh */
	void RefreshSuppressor();

	// ---- animation ----

	/** Plays the idle pose on the arms and the gun */
	void PlayIdle();

	/** Plays a one-shot action on the arms and the gun at the same time */
	void PlayAction(UAnimSequence* ArmsAnim, UAnimSequence* GunAnim);

	/** Plays a one-shot animation on one mesh */
	void PlayOn(USkeletalMeshComponent* Mesh, UAnimSequence* Anim, bool bLoop) const;

	// ---- action flow ----

	/** Starts the bolt cycle, wants the trigger held or not */
	void StartCycle();

	/** Action animation finished */
	void FinishCycle();

	/** Re-enables the trigger while the recoil animation keeps playing */
	void UnlockFiring();

	/** Starts the reload sequence */
	void StartReload();

	/** Reload finished */
	void FinishReload();

	/** Shell leaves the ejection port */
	void EjectCasing();

	/** Plays one scheduled sound from a list */
	void PlaySoundEvent(const FARC9SoundEvent& Event);

	/** Schedules one foley event */
	void ScheduleSound(const FARC9SoundEvent& Event);

	/** Cancels every scheduled foley event */
	void ClearSoundTimers();

	/** Plays the shot sound layers and spawns the muzzle effects */
	void PlayShotFx();

	/** Current state of the action */
	EARC9ActionState State = EARC9ActionState::Idle;

	/** Timer that ends the current action */
	FTimerHandle ActionTimer;

	/** Timer that ejects the casing mid-cycle */
	FTimerHandle EjectTimer;

	/** Timer that re-enables the trigger before the action animation has finished */
	FTimerHandle FireLockTimer;

	/** Timers for the scheduled foley sounds */
	TArray<FTimerHandle> SoundTimers;

	/** Seconds from trigger to the end of the action animation */
	UPROPERTY(EditAnywhere, Category="Timing", meta = (ClampMin = 0.1, Units = "s"))
	float CycleTime = 1.2333f;

	/** Seconds from trigger until the weapon can fire again. Negative means the whole action must finish (bolt action) */
	UPROPERTY(EditAnywhere, Category="Timing", meta = (ClampMin = -1.0, Units = "s"))
	float FireLockTime = -1.0f;

	/** Seconds from the start of the reload to the clip being full */
	UPROPERTY(EditAnywhere, Category="Timing", meta = (ClampMin = 0.1, Units = "s"))
	float ReloadTime = 3.9f;

	/** Seconds into the cycle when the casing comes out */
	UPROPERTY(EditAnywhere, Category="Timing", meta = (ClampMin = 0.0, Units = "s"))
	float EjectTime = 0.45f;

	/** Delay before the empty-click / dry fire anim plays */
	UPROPERTY(EditAnywhere, Category="Timing", meta = (ClampMin = 0.0, Units = "s"))
	float DryFireTime = 0.3f;

	// ---- rig properties ----

	/** Arms-only mesh used for the first person character while this weapon is held */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	TObjectPtr<USkeletalMesh> FirstPersonArmsMesh;

	/** Bone the gun mesh is parented to on the character */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	FName AttachBone = FName("ik_hand_gun");

	/** Scale applied to the gun mesh, ARC9 arm to Mannequin arm */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	float RigScale = 1.2796f;

	/** Bone the flash and the projectile come from, on the gun mesh */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	FName MuzzleBone = FName("tag_flash");

	/** Bone the casing comes from, on the gun mesh */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	FName EjectBone = FName("tag_brass");

	/** Bone the suppressor mesh is parented to, on the gun mesh */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	FName SilencerBone = FName("tag_silencer");

	/** Procedural kick distance of the gun along its own -X */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig", meta = (ClampMin = 0.0, Units = "cm"))
	float RecoilDistance = 1.6f;

	/** Procedural kick pitch of the gun */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig")
	float RecoilPitch = 4.0f;

	/** How long the procedural kick takes to settle */
	UPROPERTY(EditAnywhere, Category="ARC9|Rig", meta = (ClampMin = 0.01, Units = "s"))
	float RecoilDuration = 0.22f;

	/** Remaining kick, counted down in Tick */
	float RecoilTime = 0.0f;

	// ---- animation properties ----

	/** First person arms idle pose */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> ArmsIdle;

	/** First person arms bolt cycle */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> ArmsCycle;

	/** First person arms reload */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> ArmsReload;

	/** Gun idle pose */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> GunIdle;

	/** Gun bolt cycle */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> GunCycle;

	/** Gun reload */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> GunReload;

	/** Gun dry fire (empty click) */
	UPROPERTY(EditAnywhere, Category="ARC9|Animation")
	TObjectPtr<UAnimSequence> GunDryFire;

	// ---- sound properties ----

	/** Uns<suppressed shot body */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TArray<TObjectPtr<USoundBase>> FireSounds;

	/** Unsuppressed shot tail / reflection layer */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TArray<TObjectPtr<USoundBase>> FireTailSounds;

	/** Suppressed shot body */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TArray<TObjectPtr<USoundBase>> SuppressedFireSounds;

	/** Suppressed shot tail */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TArray<TObjectPtr<USoundBase>> SuppressedFireTailSounds;

	/** Random pitch range for the shot */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	FVector2D FirePitchRange = FVector2D(0.8f, 1.1f);

	/** Bolt handle opening, during the cycle */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TObjectPtr<USoundBase> BoltOpenSound;

	/** Glove / cloth during the cycle */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TObjectPtr<USoundBase> BoltClothSound;

	/** Bolt closing, during the cycle */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TObjectPtr<USoundBase> BoltCloseSound;

	/** Foley scheduled across the reload */
	UPROPERTY(EditAnywhere, Category="ARC9|Sound")
	TArray<FARC9SoundEvent> ReloadSounds;

	// ---- effect properties ----

	/** Muzzle flash */
	UPROPERTY(EditAnywhere, Category="ARC9|FX")
	TObjectPtr<UNiagaraSystem> MuzzleFlashSystem;

	/** Barrel smoke that hangs after the shot */
	UPROPERTY(EditAnywhere, Category="ARC9|FX")
	TObjectPtr<UNiagaraSystem> BarrelSmokeSystem;

	/** Casing actor spawned on eject */
	UPROPERTY(EditAnywhere, Category="ARC9|FX")
	TSubclassOf<AActor> CasingClass;

	/** Speed the casing is thrown at */
	UPROPERTY(EditAnywhere, Category="ARC9|FX", meta = (ClampMin = 0.0))
	float CasingSpeed = 220.0f;

	// ---- attachment properties ----

	/** Suppressor fitted? */
	UPROPERTY(EditAnywhere, Category="ARC9|Attachments")
	bool bSuppressed = false;

	/** Suppressor mesh, parented to the SilencerBone on the gun */
	UPROPERTY(EditAnywhere, Category="ARC9|Attachments")
	TObjectPtr<UStaticMesh> SuppressorMesh;

	/** Optional suppressor static mesh component */
	UPROPERTY(VisibleAnywhere, Category="ARC9|Attachments")
	TObjectPtr<UStaticMeshComponent> SuppressorComponent;

	// ---- cached owner state, restored on deactivate ----

	/** The owner's first person mesh component */
	TWeakObjectPtr<USkeletalMeshComponent> OwnerFirstPersonMesh;

	/** Mesh the owner had before we swapped in the arms */
	TWeakObjectPtr<USkeletalMesh> CachedOwnerMesh;

	/** Anim class the owner had before */
	TSubclassOf<UAnimInstance> CachedOwnerAnimClass;

	/** Animation mode the owner had before */
	uint8 CachedOwnerAnimationMode = 0;
};
