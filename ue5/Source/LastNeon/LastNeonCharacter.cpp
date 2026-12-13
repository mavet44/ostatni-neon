#include "LastNeonCharacter.h"
#include "World/GuildHideoutActor.h"
#include "World/BountyBoardActor.h"
#include "ContractComponent.h"
#include "KarmaComponent.h"
#include "WeaponComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "SurvivalComponent.h"
#include "ProgressionComponent.h"
#include "FateComponent.h"
#include "InventoryComponent.h"
#include "DestructionComponent.h"
#include "QuestComponent.h"
#include "CraftingComponent.h"
#include "BuildingComponent.h"
#include "Seismic/SurvivorRubbleActor.h"
#include "Seismic/TerrainCrackActor.h"

ALastNeonCharacter::ALastNeonCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Movement->JumpZVelocity = 600.0f;
	Movement->AirControl = 0.35f;
	Movement->MaxWalkSpeed = WalkSpeed;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 420.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetActive(false);

	IsoBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("IsoBoom"));
	IsoBoom->SetupAttachment(RootComponent);
	IsoBoom->TargetArmLength = 1300.0f;
	IsoBoom->SetRelativeRotation(FRotator(-55.0f, -45.0f, 0.0f));
	IsoBoom->bDoCollisionTest = false;

	IsoCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("IsoCamera"));
	IsoCamera->SetupAttachment(IsoBoom, USpringArmComponent::SocketName);
	IsoCamera->SetProjectionMode(ECameraProjectionMode::Orthographic);
	IsoCamera->OrthoWidth = 1600.0f;
	IsoCamera->SetActive(false);

	SurvivalComponent = CreateDefaultSubobject<USurvivalComponent>(TEXT("SurvivalComponent"));
	ProgressionComponent = CreateDefaultSubobject<UProgressionComponent>(TEXT("ProgressionComponent"));
	FateComponent = CreateDefaultSubobject<UFateComponent>(TEXT("FateComponent"));
	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	QuestComponent = CreateDefaultSubobject<UQuestComponent>(TEXT("QuestComponent"));
	CraftingComponent = CreateDefaultSubobject<UCraftingComponent>(TEXT("CraftingComponent"));
	BuildingComponent = CreateDefaultSubobject<UBuildingComponent>(TEXT("BuildingComponent"));
	WeaponComponent = CreateDefaultSubobject<UWeaponComponent>(TEXT("WeaponComponent"));
	KarmaComponent = CreateDefaultSubobject<UKarmaComponent>(TEXT("KarmaComponent"));
	ContractComponent = CreateDefaultSubobject<UContractComponent>(TEXT("ContractComponent"));

	// --- Enhanced Input: akcje i mapowania tworzone w kodzie ---
	MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("MoveAction"));
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LookAction = CreateDefaultSubobject<UInputAction>(TEXT("LookAction"));
	LookAction->ValueType = EInputActionValueType::Axis2D;
	JumpAction = CreateDefaultSubobject<UInputAction>(TEXT("JumpAction"));
	JumpAction->ValueType = EInputActionValueType::Boolean;
	SprintAction = CreateDefaultSubobject<UInputAction>(TEXT("SprintAction"));
	SprintAction->ValueType = EInputActionValueType::Boolean;
	CameraAction = CreateDefaultSubobject<UInputAction>(TEXT("CameraAction"));
	CameraAction->ValueType = EInputActionValueType::Boolean;
	InteractAction = CreateDefaultSubobject<UInputAction>(TEXT("InteractAction"));
	InteractAction->ValueType = EInputActionValueType::Boolean;
	AttackAction = CreateDefaultSubobject<UInputAction>(TEXT("AttackAction"));
	AttackAction->ValueType = EInputActionValueType::Boolean;
	SpellAction = CreateDefaultSubobject<UInputAction>(TEXT("SpellAction"));
	SpellAction->ValueType = EInputActionValueType::Boolean;
	StealthAction = CreateDefaultSubobject<UInputAction>(TEXT("StealthAction"));
	StealthAction->ValueType = EInputActionValueType::Boolean;

	DefaultMappingContext = CreateDefaultSubobject<UInputMappingContext>(TEXT("DefaultMappingContext"));

	auto AddSwizzleNegate = [this](FEnhancedActionKeyMapping& Mapping, bool bSwizzle, bool bNegateX, bool bNegateY)
	{
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(this);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegateX || bNegateY)
		{
			UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(this);
			Negate->bX = bNegateX;
			Negate->bY = bNegateY;
			Mapping.Modifiers.Add(Negate);
		}
	};

	// Ruch: W/S = przód/tył (oś Y po swizzle), A/D = lewo/prawo (oś X).
	AddSwizzleNegate(DefaultMappingContext->MapKey(MoveAction, EKeys::W), true, false, false);
	AddSwizzleNegate(DefaultMappingContext->MapKey(MoveAction, EKeys::S), true, false, true);
	AddSwizzleNegate(DefaultMappingContext->MapKey(MoveAction, EKeys::A), false, true, false);
	DefaultMappingContext->MapKey(MoveAction, EKeys::D);
	DefaultMappingContext->MapKey(MoveAction, EKeys::Gamepad_Left2D);

	// Rozglądanie: mysz i prawy stick (odwrócona oś Y = pitch w górę).
	AddSwizzleNegate(DefaultMappingContext->MapKey(LookAction, EKeys::MouseXY), false, false, true);
	AddSwizzleNegate(DefaultMappingContext->MapKey(LookAction, EKeys::Gamepad_Right2D), false, false, true);

	DefaultMappingContext->MapKey(JumpAction, EKeys::SpaceBar);
	DefaultMappingContext->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	DefaultMappingContext->MapKey(SprintAction, EKeys::LeftShift);
	DefaultMappingContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	DefaultMappingContext->MapKey(CameraAction, EKeys::C);
	DefaultMappingContext->MapKey(CameraAction, EKeys::Gamepad_RightThumbstick);
	DefaultMappingContext->MapKey(InteractAction, EKeys::E);
	DefaultMappingContext->MapKey(InteractAction, EKeys::Gamepad_FaceButton_Left);
	DefaultMappingContext->MapKey(StealthAction, EKeys::C);
	DefaultMappingContext->MapKey(StealthAction, EKeys::Gamepad_RightThumbstick);
	DefaultMappingContext->MapKey(AttackAction, EKeys::LeftMouseButton);
	DefaultMappingContext->MapKey(AttackAction, EKeys::F);
	DefaultMappingContext->MapKey(AttackAction, EKeys::Gamepad_RightTrigger);
	DefaultMappingContext->MapKey(SpellAction, EKeys::Q);
	DefaultMappingContext->MapKey(SpellAction, EKeys::Gamepad_RightShoulder);
}

void ALastNeonCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}

	ApplyCameraMode();

	// Postęp zadań zbierania liczony z przyrostów zasobów w ekwipunku.
	LastKnownResources = InventoryComponent->Resources;
	InventoryComponent->OnInventoryChanged.AddDynamic(this, &ALastNeonCharacter::HandleInventoryChanged);
}

void ALastNeonCharacter::HandleInventoryChanged()
{
	if (!QuestComponent || !InventoryComponent)
	{
		return;
	}
	for (const TPair<ELastNeonResource, int32>& Pair : InventoryComponent->Resources)
	{
		const int32 Previous = LastKnownResources.FindRef(Pair.Key);
		if (Pair.Value > Previous)
		{
			QuestComponent->NotifyResourceCollected(Pair.Key, Pair.Value - Previous);
		}
	}
	LastKnownResources = InventoryComponent->Resources;

	// Hotbar = broń: wybrany slot ekwipuje broń o tym indeksie (WeaponComponent).
	if (WeaponComponent)
	{
		const TArray<FOwnedWeapon> Owned = WeaponComponent->GetOwnedWeapons();
		const int32 Slot = InventoryComponent->SelectedHotbarIndex;
		if (Owned.IsValidIndex(Slot))
		{
			WeaponComponent->EquipWeapon(Owned[Slot].WeaponId);
		}
	}
}

void ALastNeonCharacter::DamageDestructible(UDestructionComponent* Destruction, float Damage, AActor* HitActor)
{
	if (!Destruction || !HitActor)
	{
		return;
	}
	const bool bWasDestroyed = Destruction->IsDestroyed();
	Destruction->ApplyDestructionDamage(Damage, this);
	if (!bWasDestroyed && Destruction->IsDestroyed() && QuestComponent)
	{
		const FName TargetName = Destruction->QuestTargetName != NAME_None
			? Destruction->QuestTargetName
			: FName(*HitActor->GetClass()->GetName());
		QuestComponent->NotifyObjectDestroyed(TargetName);
	}
}

void ALastNeonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ALastNeonCharacter::Move);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ALastNeonCharacter::Look);
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &ALastNeonCharacter::StartSprint);
		EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &ALastNeonCharacter::StopSprint);
		EIC->BindAction(CameraAction, ETriggerEvent::Started, this, &ALastNeonCharacter::CycleCamera);
		EIC->BindAction(InteractAction, ETriggerEvent::Started, this, &ALastNeonCharacter::Interact);
		EIC->BindAction(StealthAction, ETriggerEvent::Started, this, &ALastNeonCharacter::ToggleStealth);
		EIC->BindAction(AttackAction, ETriggerEvent::Started, this, &ALastNeonCharacter::Attack);
		EIC->BindAction(SpellAction, ETriggerEvent::Started, this, &ALastNeonCharacter::CastSpell);
	}
}

void ALastNeonCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Sprint zużywa energię; bez energii postać wraca do marszu.
	if (bSprinting && GetVelocity().SizeSquared() > 100.0f)
	{
		if (!SurvivalComponent->SpendEnergy(6.0f * DeltaTime))
		{
			StopSprint();
		}
	}
}

void ALastNeonCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	AddMovementInput(GetCameraForward(), Input.Y);
	AddMovementInput(GetCameraRight(), Input.X);
}

void ALastNeonCharacter::Look(const FInputActionValue& Value)
{
	if (CameraMode == ELastNeonCameraMode::Isometric)
	{
		return; // kamera izometryczna ma stały kąt
	}
	const FVector2D Input = Value.Get<FVector2D>();
	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}

void ALastNeonCharacter::StartSprint()
{
	bSprinting = true;
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
}

void ALastNeonCharacter::StopSprint()
{
	bSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void ALastNeonCharacter::CycleCamera()
{
	switch (CameraMode)
	{
	case ELastNeonCameraMode::FirstPerson:
		CameraMode = ELastNeonCameraMode::ThirdPerson;
		break;
	case ELastNeonCameraMode::ThirdPerson:
		CameraMode = ELastNeonCameraMode::Isometric;
		break;
	case ELastNeonCameraMode::Isometric:
		CameraMode = ELastNeonCameraMode::FirstPerson;
		break;
	}
	ApplyCameraMode();
}

void ALastNeonCharacter::ApplyCameraMode()
{
	FollowCamera->SetActive(CameraMode == ELastNeonCameraMode::ThirdPerson);
	FirstPersonCamera->SetActive(CameraMode == ELastNeonCameraMode::FirstPerson);
	IsoCamera->SetActive(CameraMode == ELastNeonCameraMode::Isometric);

	const bool bFirstPerson = CameraMode == ELastNeonCameraMode::FirstPerson;
	bUseControllerRotationYaw = bFirstPerson;
	GetCharacterMovement()->bOrientRotationToMovement = !bFirstPerson;
}

FVector ALastNeonCharacter::GetCameraForward() const
{
	if (CameraMode == ELastNeonCameraMode::Isometric)
	{
		FRotator YawRot(0.0f, IsoBoom->GetComponentRotation().Yaw, 0.0f);
		return YawRot.Vector();
	}
	FRotator YawRot(0.0f, GetControlRotation().Yaw, 0.0f);
	return YawRot.Vector();
}

FVector ALastNeonCharacter::GetCameraRight() const
{
	if (CameraMode == ELastNeonCameraMode::Isometric)
	{
		FRotator YawRot(0.0f, IsoBoom->GetComponentRotation().Yaw, 0.0f);
		return FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	}
	FRotator YawRot(0.0f, GetControlRotation().Yaw, 0.0f);
	return FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
}

bool ALastNeonCharacter::TraceForward(FHitResult& OutHit) const
{
	const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	const FVector End = Start + GetCameraForward() * InteractRange;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	return GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);
}

void ALastNeonCharacter::Interact()
{
	FHitResult Hit;
	if (!TraceForward(Hit) || !Hit.GetActor())
	{
		return;
	}

	// Gruzowisko po trzęsieniu: E ratuje ocalałego (plądrowanie = zniszczenie gruzu atakiem).
	if (ASurvivorRubbleActor* Rubble = Cast<ASurvivorRubbleActor>(Hit.GetActor()))
	{
		Rubble->RescueSurvivor(this);
		return;
	}

	// Tablica ogłoszeń łowców: E otwiera kontrakty kariery.
	if (ABountyBoardActor* Board = Cast<ABountyBoardActor>(Hit.GetActor()))
	{
		Board->Interact(this);
		return;
	}

	// Kryjówka gildii zabójców: E otwiera tajne zlecenia i trucizny.
	if (AGuildHideoutActor* Hideout = Cast<AGuildHideoutActor>(Hit.GetActor()))
	{
		Hideout->Interact(this);
		return;
	}

	// Pojmanie winnego żywcem (łowca nagród): E przy obezwładnionym celu kontraktu.
	if (ContractComponent && ContractComponent->CaptureGuiltyAlive(Hit.GetActor()))
	{
		return;
	}

	// Runiczna szczelina terenu: E zbiera pył runiczny.
	if (ATerrainCrackActor* Crack = Cast<ATerrainCrackActor>(Hit.GetActor()))
	{
		Crack->CollectRuneDust(this);
		return;
	}

	// Zbieranie/destrukcja: zasoby bez XP.
	if (UDestructionComponent* Destruction = Hit.GetActor()->FindComponentByClass<UDestructionComponent>())
	{
		DamageDestructible(Destruction, MeleeDamage, Hit.GetActor());
	}
}

void ALastNeonCharacter::Attack()
{
	FHitResult Hit;
	if (!TraceForward(Hit) || !Hit.GetActor())
	{
		return;
	}

	// Broń wyekwipowana (hotbar): atak bronią — zasięg, amunicja, żywioł,
	// trucizna i skradanie rozlicza WeaponComponent (TakeDamage celu).
	if (WeaponComponent && WeaponComponent->GetEquippedWeaponId() != NAME_None)
	{
		const FWeaponAttackResult Result = WeaponComponent->TryAttack(Hit.GetActor());
		if (Result.bHit)
		{
			if (UDestructionComponent* Destruction = Hit.GetActor()->FindComponentByClass<UDestructionComponent>())
			{
				if (Destruction->IsDestroyed() && QuestComponent)
				{
					const FName TargetName = Destruction->QuestTargetName != NAME_None
						? Destruction->QuestTargetName
						: FName(*Hit.GetActor()->GetClass()->GetName());
					QuestComponent->NotifyObjectDestroyed(TargetName);
				}
			}
			return;
		}
		// Broń nie dosięgła celu (zasięg/amunicja): fallback wręcz poniżej.
	}

	const float ArtifactBonus = CraftingComponent ? CraftingComponent->GetMeleeDamageBonus() : 0.0f;
	const float Damage = (MeleeDamage + ArtifactBonus) * ProgressionComponent->GetPhysicalPowerMultiplier();
	if (UDestructionComponent* Destruction = Hit.GetActor()->FindComponentByClass<UDestructionComponent>())
	{
		DamageDestructible(Destruction, Damage, Hit.GetActor());
	}
	else if (USurvivalComponent* TargetSurvival = Hit.GetActor()->FindComponentByClass<USurvivalComponent>())
	{
		TargetSurvival->ApplyDamage(Damage);
	}
}

void ALastNeonCharacter::ToggleStealth()
{
	if (!WeaponComponent)
	{
		return;
	}
	const bool bNewStealth = !WeaponComponent->IsStealth();
	WeaponComponent->SetStealth(bNewStealth);
	// Skradanie: wolny, cichy ruch (ataki bez świadków są ciche,
	// ale NEON jako karma zna prawdę o każdym zabójstwie).
	GetCharacterMovement()->MaxWalkSpeed = bNewStealth ? WalkSpeed * 0.45f : WalkSpeed;
}

void ALastNeonCharacter::CastSpell()
{
	// Runa uderzenia: koszt many, obrażenia skalowane intelektem. Efekt wizualny: Niagara w Blueprint.
	if (!SurvivalComponent->SpendMana(15.0f))
	{
		return;
	}

	FHitResult Hit;
	if (TraceForward(Hit) && Hit.GetActor())
	{
		const float MagicBonus = CraftingComponent ? CraftingComponent->GetMagicBonus() : 0.0f;
		const float Damage = (30.0f + MagicBonus) * ProgressionComponent->GetMagicPowerMultiplier();
		if (UDestructionComponent* Destruction = Hit.GetActor()->FindComponentByClass<UDestructionComponent>())
		{
			DamageDestructible(Destruction, Damage, Hit.GetActor());
		}
		else if (USurvivalComponent* TargetSurvival = Hit.GetActor()->FindComponentByClass<USurvivalComponent>())
		{
			TargetSurvival->ApplyDamage(Damage);
		}
	}
}

void ALastNeonCharacter::EatFood()
{
	if (InventoryComponent->ConsumeResource(ELastNeonResource::Food, 1))
	{
		SurvivalComponent->Eat(35.0f);
		SurvivalComponent->Heal(5.0f);
	}
}
