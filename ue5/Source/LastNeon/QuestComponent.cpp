#include "QuestComponent.h"
#include "InventoryComponent.h"
#include "ProgressionComponent.h"
#include "FateComponent.h"
#include "SurvivalComponent.h"
#include "NeonWorldSubsystem.h"
#include "Kismet/GameplayStatics.h"

UQuestComponent::UQuestComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f; // wystarczy do wykrycia świtu
	BuildCatalog();
}

void UQuestComponent::BeginPlay()
{
	Super::BeginPlay();

	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	UNeonWorldSubsystem* Neon = GameInstance ? GameInstance->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
	if (!Neon)
	{
		return;
	}

	// Zadania wspólne — identyczne dla wszystkich graczy.
	for (const FLastNeonQuestState& Shared : Neon->GetSharedQuests())
	{
		AcceptQuest(Shared.QuestId);
	}

	// Zadanie losu dopasowane do czynów gracza.
	float MoralityScore = 0.0f;
	if (AActor* Owner = GetOwner())
	{
		if (UFateComponent* Fate = Owner->FindComponentByClass<UFateComponent>())
		{
			MoralityScore = Fate->MoralityScore;
		}
	}
	const FLastNeonQuestState FateState = Neon->GetFateQuestForPlayer(MoralityScore);
	if (!Definitions.Contains(FateState.QuestId))
	{
		// NEON może zwrócić zadanie spoza katalogu — budujemy definicję dynamicznie.
		Definitions.Add(FateState.QuestId, BuildDynamicFateDefinition(FateState));
	}
	AcceptQuest(FateState.QuestId);

	// Pierwsze zadanie fabularne otwiera główną opowieść.
	AcceptQuest(TEXT("Story_FirstNeon"));

	bWasNight = Neon->IsNight();
}

void UQuestComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	CheckSurviveNightObjective();
}

void UQuestComponent::CheckSurviveNightObjective()
{
	if (!IsQuestActive(TEXT("Shared_SurviveNight")))
	{
		return;
	}
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	UNeonWorldSubsystem* Neon = GameInstance ? GameInstance->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
	if (!Neon)
	{
		return;
	}

	const bool bIsNight = Neon->IsNight();
	if (bWasNight && !bIsNight)
	{
		// Świt: zadanie zaliczone tylko, gdy gracz przeżył noc.
		bool bAlive = true;
		if (AActor* Owner = GetOwner())
		{
			if (USurvivalComponent* Survival = Owner->FindComponentByClass<USurvivalComponent>())
			{
				bAlive = Survival->IsAlive();
			}
		}
		if (bAlive)
		{
			AdvanceObjectives(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, TEXT("Dawn"), 1);
		}
	}
	bWasNight = bIsNight;
}

void UQuestComponent::BuildCatalog()
{
	auto MakeObjective = [](EQuestObjectiveType Type, ELastNeonResource Resource, const TCHAR* TargetName, int32 RequiredCount)
	{
		FQuestObjective Objective;
		Objective.Type = Type;
		Objective.TargetResource = Resource;
		Objective.TargetName = FName(TargetName);
		Objective.RequiredCount = RequiredCount;
		return Objective;
	};

	auto AddQuest = [this](FQuestDefinition Definition)
	{
		Definitions.Add(Definition.QuestId, Definition);
	};

	// --- Zadania wspólne (zgodne z NeonWorldSubsystem::GetSharedQuests) ---

	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Shared_FirstSteps");
		Q.Title = TEXT("Pierwsze kroki");
		Q.Description = TEXT("Zbierz 5 drewna i zbuduj ognisko.");
		Q.Kind = EQuestKind::Shared;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CollectResource, ELastNeonResource::Wood, TEXT(""), 5));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::BuildStructure, ELastNeonResource::Wood, TEXT("Campfire"), 1));
		Q.RewardXP = 50;
		Q.RewardResources.Add(ELastNeonResource::Coins, 10);
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Shared_NeonHouse");
		Q.Title = TEXT("Dom NEON-a");
		Q.Description = TEXT("Odwiedź Dom NEON-a koło Bielska-Białej.");
		Q.Kind = EQuestKind::Shared;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, TEXT("NeonHouse"), 1));
		Q.RewardXP = 80;
		Q.RewardResources.Add(ELastNeonResource::NeonShard, 2);
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Shared_SurviveNight");
		Q.Title = TEXT("Przetrwaj noc");
		Q.Description = TEXT("Przeżyj pierwszą noc w Meta Universum.");
		Q.Kind = EQuestKind::Shared;
		// Cel specjalny: zaliczany w Tick przy przejściu noc -> świt.
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, TEXT("Dawn"), 1));
		Q.RewardXP = 100;
		Q.RewardResources.Add(ELastNeonResource::Food, 3);
		Q.RewardResources.Add(ELastNeonResource::Medicine, 1);
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Shared_BuildShelter");
		Q.Title = TEXT("Schronienie");
		Q.Description = TEXT("Zbuduj fundament i ścianę swojego schronienia.");
		Q.Kind = EQuestKind::Shared;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::BuildStructure, ELastNeonResource::Wood, TEXT("Foundation"), 1));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::BuildStructure, ELastNeonResource::Wood, TEXT("Wall"), 1));
		Q.RewardXP = 90;
		Q.RewardResources.Add(ELastNeonResource::Coins, 15);
		AddQuest(Q);
	}

	// --- Zadania losu (zgodne z NeonWorldSubsystem::GetFateQuestForPlayer) ---

	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Fate_Pure_Guardian");
		Q.Title = TEXT("Strażnik czystych");
		Q.Description = TEXT("NEON powierza ci ochronę ocalałych. Pomóż 3 ocalałym.");
		Q.Kind = EQuestKind::Fate;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, TEXT(""), 3));
		Q.RewardXP = 150;
		Q.RewardResources.Add(ELastNeonResource::Coins, 25);
		Q.DeedOnComplete = ELastNeonDeed::SavedLife;
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Fate_Guilty_Redemption");
		Q.Title = TEXT("Droga odkupienia");
		Q.Description = TEXT("NEON daje ci szansę: zwróć to, co zabrałeś, i pomóż ocalałym.");
		Q.Kind = EQuestKind::Fate;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, TEXT(""), 2));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CollectResource, ELastNeonResource::Food, TEXT(""), 5));
		Q.RewardXP = 150;
		Q.DeedOnComplete = ELastNeonDeed::HelpedSurvivor;
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Fate_Neutral_Path");
		Q.Title = TEXT("Ścieżka losu");
		Q.Description = TEXT("Twoje wybory zdecydują o losie. Pomagaj albo bierz — NEON patrzy.");
		Q.Kind = EQuestKind::Fate;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CollectResource, ELastNeonResource::NeonShard, TEXT(""), 2));
		Q.RewardXP = 60;
		AddQuest(Q);
	}

	// --- Zadania fabularne ---

	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Story_FirstNeon");
		Q.Title = TEXT("Pierwszy neon");
		Q.Description = TEXT("Zbierz 3 odłamki neonu — światło dawnego świata wciąż w nich żyje.");
		Q.Kind = EQuestKind::Story;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CollectResource, ELastNeonResource::NeonShard, TEXT(""), 3));
		Q.RewardXP = 120;
		Q.RewardResources.Add(ELastNeonResource::RuneDust, 2);
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Story_Redemption");
		Q.Title = TEXT("Odkupienie");
		Q.Description = TEXT("Uratuj ocalałego i zanieś mu wieść do Domu NEON-a.");
		Q.Kind = EQuestKind::Story;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, TEXT(""), 1));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, TEXT("NeonHouse"), 1));
		Q.RewardXP = 200;
		Q.RewardResources.Add(ELastNeonResource::Coins, 40);
		Q.DeedOnComplete = ELastNeonDeed::HelpedSurvivor;
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Story_WolfHunt");
		Q.Title = TEXT("Neonowe wilki");
		Q.Description = TEXT("Stado neonowych wilków poluje nocą. Pokonaj 3 z nich.");
		Q.Kind = EQuestKind::Story;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::KillCreature, ELastNeonResource::Wood, TEXT("Neonowy wilk"), 3));
		Q.RewardXP = 150;
		Q.RewardResources.Add(ELastNeonResource::Coins, 30);
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Story_RuneAwakening");
		Q.Title = TEXT("Przebudzenie run");
		Q.Description = TEXT("Runy znów pulsują magią. Wytwórz amulet światła i zniszcz 2 kamienie runiczne.");
		Q.Kind = EQuestKind::Story;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CraftArtifact, ELastNeonResource::Wood, TEXT("LightCharm"), 1));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::DestroyObject, ELastNeonResource::Wood, TEXT("RuneStone"), 2));
		Q.RewardXP = 180;
		Q.RewardResources.Add(ELastNeonResource::RuneDust, 3);
		Q.DeedOnComplete = ELastNeonDeed::OfferedToNeon;
		AddQuest(Q);
	}

	// --- Zadania sejsmiczne (przyznaje SeismicSubsystem po wstrząsach >= 5) ---

	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("Seismic_RescueSurvivors");
		Q.Title = TEXT("Ratunek spod gruzów");
		Q.Description = TEXT("Trzęsienie ziemi zawaliło ruiny regionu. Uratuj 2 ocalałych spod gruzowisk (klawisz E przy gruzach) — albo zostaw ich losowi i plądruj.");
		Q.Kind = EQuestKind::Shared;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, TEXT(""), 2));
		Q.RewardXP = 120;
		Q.RewardResources.Add(ELastNeonResource::Medicine, 1);
		Q.DeedOnComplete = ELastNeonDeed::RescuedFromRubble;
		Q.bRepeatable = true; // każdy silniejszy wstrząs może przynieść nowych ocalałych
		AddQuest(Q);
	}

	// --- Zadania NPC (etap 7: oferuje je NPCCharacter::Interact wg psychologii) ---

	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("NPC_Trust_Escort");
		Q.Title = TEXT("Zaufanie ocalałych");
		Q.Description = TEXT("NPC ufają twoim czystym rękom. Uratuj 2 ocalałych, a wspólnota otworzy przed tobą drzwi.");
		Q.Kind = EQuestKind::Fate;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, TEXT(""), 2));
		Q.RewardXP = 160;
		Q.RewardResources.Add(ELastNeonResource::Medicine, 2);
		Q.DeedOnComplete = ELastNeonDeed::SavedLife;
		AddQuest(Q);
	}
	{
		FQuestDefinition Q;
		Q.QuestId = TEXT("NPC_Redemption_Return");
		Q.Title = TEXT("Zwrot długu");
		Q.Description = TEXT("Empatyczny NPC daje ci szansę odkupienia: zbierz 5 żywności dla potrzebujących i odwiedź Dom NEON-a.");
		Q.Kind = EQuestKind::Fate;
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::CollectResource, ELastNeonResource::Food, TEXT(""), 5));
		Q.Objectives.Add(MakeObjective(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, TEXT("NeonHouse"), 1));
		Q.RewardXP = 140;
		Q.DeedOnComplete = ELastNeonDeed::HelpedSurvivor;
		Q.bRepeatable = true; // odkupienie to droga, nie jednorazowy gest
		AddQuest(Q);
	}
}

FQuestDefinition UQuestComponent::BuildDynamicFateDefinition(const FLastNeonQuestState& State) const
{
	FQuestDefinition Q;
	Q.QuestId = State.QuestId;
	Q.Title = State.Title;
	Q.Description = State.Objective;
	Q.Kind = EQuestKind::Fate;
	// Zadania losu spoza katalogu sprowadzamy do pomocy ocalałym —
	// to oś, na której NEON waży czysty i winny los.
	FQuestObjective Objective;
	Objective.Type = EQuestObjectiveType::RescueSurvivor;
	Objective.RequiredCount = 1;
	Q.Objectives.Add(Objective);
	Q.RewardXP = 80;
	Q.DeedOnComplete = ELastNeonDeed::HelpedSurvivor;
	return Q;
}

bool UQuestComponent::AcceptQuest(FName QuestId)
{
	const FQuestDefinition* Definition = Definitions.Find(QuestId);
	if (!Definition || IsQuestActive(QuestId))
	{
		return false;
	}
	if (!Definition->bRepeatable && CompletedQuestIds.Contains(QuestId))
	{
		return false;
	}

	FQuestProgress Progress;
	Progress.QuestId = QuestId;
	Progress.Objectives = Definition->Objectives; // kopie z zerowym postępem
	ActiveQuests.Add(Progress);
	OnQuestUpdated.Broadcast(QuestId);
	return true;
}

int32 UQuestComponent::FailQuestsFromNPC(FName NPCId)
{
	if (NPCId == NAME_None)
	{
		return 0;
	}
	TArray<FName> ToFail;
	for (const FQuestProgress& Progress : ActiveQuests)
	{
		if (Progress.bCompleted || Progress.bFailed)
		{
			continue;
		}
		FQuestDefinition Definition;
		const bool bFromNPC = (GetQuestDefinition(Progress.QuestId, Definition) && Definition.GiverNPCId == NPCId)
			|| Progress.QuestId.ToString().Contains(NPCId.ToString());
		if (bFromNPC)
		{
			ToFail.Add(Progress.QuestId);
		}
	}
	for (const FName QuestId : ToFail)
	{
		FailQuest(QuestId);
	}
	return ToFail.Num();
}

void UQuestComponent::FailQuest(FName QuestId)
{
	FQuestProgress* Progress = FindActiveQuest(QuestId);
	if (!Progress)
	{
		return;
	}
	Progress->bFailed = true;
	ActiveQuests.RemoveAll([QuestId](const FQuestProgress& P) { return P.QuestId == QuestId; });

	if (AActor* Owner = GetOwner())
	{
		if (UFateComponent* Fate = Owner->FindComponentByClass<UFateComponent>())
		{
			Fate->RegisterDeed(ELastNeonDeed::FailedQuest);
		}
	}
	OnQuestUpdated.Broadcast(QuestId);
}

bool UQuestComponent::IsQuestActive(FName QuestId) const
{
	return FindActiveQuest(QuestId) != nullptr;
}

bool UQuestComponent::IsQuestCompleted(FName QuestId) const
{
	return CompletedQuestIds.Contains(QuestId);
}

bool UQuestComponent::GetQuestDefinition(FName QuestId, FQuestDefinition& OutDefinition) const
{
	const FQuestDefinition* Definition = Definitions.Find(QuestId);
	if (!Definition)
	{
		return false;
	}
	OutDefinition = *Definition;
	return true;
}

TArray<FQuestDefinition> UQuestComponent::GetAllDefinitions() const
{
	TArray<FQuestDefinition> Result;
	Definitions.GenerateValueArray(Result);
	return Result;
}

TArray<FLastNeonQuestState> UQuestComponent::GetTrackerStates() const
{
	TArray<FLastNeonQuestState> States;
	for (const FQuestProgress& Progress : ActiveQuests)
	{
		const FQuestDefinition* Definition = Definitions.Find(Progress.QuestId);
		if (Definition)
		{
			States.Add(ToTrackerState(*Definition, Progress));
		}
	}
	return States;
}

FQuestProgress* UQuestComponent::FindActiveQuest(FName QuestId)
{
	for (FQuestProgress& Progress : ActiveQuests)
	{
		if (Progress.QuestId == QuestId)
		{
			return &Progress;
		}
	}
	return nullptr;
}

const FQuestProgress* UQuestComponent::FindActiveQuest(FName QuestId) const
{
	for (const FQuestProgress& Progress : ActiveQuests)
	{
		if (Progress.QuestId == QuestId)
		{
			return &Progress;
		}
	}
	return nullptr;
}

void UQuestComponent::AdvanceObjectives(EQuestObjectiveType Type, ELastNeonResource Resource, FName TargetName, int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}

	TArray<FName> QuestsToComplete;
	for (FQuestProgress& Progress : ActiveQuests)
	{
		bool bChanged = false;
		for (FQuestObjective& Objective : Progress.Objectives)
		{
			if (Objective.bCompleted || Objective.Type != Type)
			{
				continue;
			}
			if (Type == EQuestObjectiveType::CollectResource && Objective.TargetResource != Resource)
			{
				continue;
			}
			if (!Objective.TargetName.IsNone() && !TargetName.IsNone() && Objective.TargetName != TargetName)
			{
				continue;
			}

			Objective.CurrentCount = FMath::Min(Objective.RequiredCount, Objective.CurrentCount + Amount);
			Objective.bCompleted = Objective.CurrentCount >= Objective.RequiredCount;
			bChanged = true;
		}

		if (bChanged)
		{
			OnQuestUpdated.Broadcast(Progress.QuestId);
			bool bAllDone = true;
			for (const FQuestObjective& Objective : Progress.Objectives)
			{
				bAllDone &= Objective.bCompleted;
			}
			if (bAllDone)
			{
				QuestsToComplete.Add(Progress.QuestId);
			}
		}
	}

	// Ukończenie po pętli — CompleteQuest modyfikuje ActiveQuests.
	for (const FName QuestId : QuestsToComplete)
	{
		CompleteQuest(QuestId);
	}
}

void UQuestComponent::CompleteQuest(FName QuestId)
{
	FQuestProgress* Progress = FindActiveQuest(QuestId);
	const FQuestDefinition* Definition = Definitions.Find(QuestId);
	if (!Progress || !Definition)
	{
		return;
	}
	Progress->bCompleted = true;
	const FQuestDefinition DefinitionCopy = *Definition;
	ActiveQuests.RemoveAll([QuestId](const FQuestProgress& P) { return P.QuestId == QuestId; });
	if (!DefinitionCopy.bRepeatable)
	{
		CompletedQuestIds.AddUnique(QuestId);
	}

	if (AActor* Owner = GetOwner())
	{
		if (DefinitionCopy.RewardXP > 0)
		{
			if (UProgressionComponent* Progression = Owner->FindComponentByClass<UProgressionComponent>())
			{
				Progression->AddXP(DefinitionCopy.RewardXP);
			}
		}
		if (UInventoryComponent* Inventory = Owner->FindComponentByClass<UInventoryComponent>())
		{
			for (const TPair<ELastNeonResource, int32>& Reward : DefinitionCopy.RewardResources)
			{
				Inventory->AddResource(Reward.Key, Reward.Value);
			}
		}
		if (UFateComponent* Fate = Owner->FindComponentByClass<UFateComponent>())
		{
			Fate->RegisterDeed(DefinitionCopy.DeedOnComplete);
		}
	}

	OnQuestCompleted.Broadcast(QuestId);
	OnQuestUpdated.Broadcast(QuestId);
}

void UQuestComponent::NotifyResourceCollected(ELastNeonResource Resource, int32 Amount)
{
	AdvanceObjectives(EQuestObjectiveType::CollectResource, Resource, NAME_None, Amount);
}

void UQuestComponent::NotifyObjectDestroyed(FName TargetName)
{
	AdvanceObjectives(EQuestObjectiveType::DestroyObject, ELastNeonResource::Wood, TargetName, 1);
}

void UQuestComponent::NotifyCreatureKilled(FName SpeciesName)
{
	AdvanceObjectives(EQuestObjectiveType::KillCreature, ELastNeonResource::Wood, SpeciesName, 1);
}

void UQuestComponent::NotifyLocationVisited(FName LocationName)
{
	AdvanceObjectives(EQuestObjectiveType::VisitLocation, ELastNeonResource::Wood, LocationName, 1);
}

void UQuestComponent::NotifySurvivorRescued()
{
	AdvanceObjectives(EQuestObjectiveType::RescueSurvivor, ELastNeonResource::Wood, NAME_None, 1);
}

void UQuestComponent::NotifyStructureBuilt(FName PieceName)
{
	AdvanceObjectives(EQuestObjectiveType::BuildStructure, ELastNeonResource::Wood, PieceName, 1);
}

void UQuestComponent::NotifyArtifactCrafted(FName ArtifactName)
{
	AdvanceObjectives(EQuestObjectiveType::CraftArtifact, ELastNeonResource::Wood, ArtifactName, 1);
}

TArray<FQuestProgress> UQuestComponent::GetSaveProgress() const
{
	TArray<FQuestProgress> Saved = ActiveQuests;
	for (const FName QuestId : CompletedQuestIds)
	{
		FQuestProgress Done;
		Done.QuestId = QuestId;
		Done.bCompleted = true;
		if (const FQuestDefinition* Definition = Definitions.Find(QuestId))
		{
			Done.Objectives = Definition->Objectives;
			for (FQuestObjective& Objective : Done.Objectives)
			{
				Objective.CurrentCount = Objective.RequiredCount;
				Objective.bCompleted = true;
			}
		}
		Saved.Add(Done);
	}
	return Saved;
}

void UQuestComponent::RestoreProgress(const TArray<FQuestProgress>& SavedProgress)
{
	ActiveQuests.Reset();
	CompletedQuestIds.Reset();

	for (const FQuestProgress& Saved : SavedProgress)
	{
		if (Saved.bCompleted)
		{
			CompletedQuestIds.AddUnique(Saved.QuestId);
			continue;
		}
		if (Saved.bFailed)
		{
			continue;
		}
		if (!Definitions.Contains(Saved.QuestId))
		{
			// Definicja dynamiczna (np. zadanie losu) — odtwarzamy ją z zapisu,
			// żeby tracker HUD miał tytuł i cele.
			FQuestDefinition Placeholder;
			Placeholder.QuestId = Saved.QuestId;
			Placeholder.Title = Saved.QuestId.ToString();
			Placeholder.Objectives = Saved.Objectives;
			Definitions.Add(Saved.QuestId, Placeholder);
		}
		ActiveQuests.Add(Saved);
	}

	// Po wczytaniu zapisu zadania startowe z BeginPlay nie dublują się:
	// AcceptQuest odrzuca aktywne i ukończone niepowtarzalne.
	for (const FQuestProgress& Progress : ActiveQuests)
	{
		OnQuestUpdated.Broadcast(Progress.QuestId);
	}
}
