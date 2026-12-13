#include "METASeed/MetaSeedCoreSubsystem.h"
#include "NeonWorldSubsystem.h"
#include "Emergent/EmergentSubsystem.h"
#include "HttpModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	constexpr float SelectionMargin = 0.005f;

	float ClampGene(float Value, float Min, float Max)
	{
		return FMath::Clamp(Value, Min, Max);
	}
}

void UMetaSeedCoreSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SeedState.bAvailable = true;
	SeedState.Genome = NormalizeGenome(SeedState.Genome);
	SeedState.CoreFitness = WorldFitnessLocally(SeedState.Genome);
	SeedState.WorldFitness = SeedState.CoreFitness;
	RequestSeeds();
}

UNeonWorldSubsystem* UMetaSeedCoreSubsystem::GetNeon() const
{
	return GetGameInstance() ? GetGameInstance()->GetSubsystem<UNeonWorldSubsystem>() : nullptr;
}

FString UMetaSeedCoreSubsystem::GetCoreEndpoint() const
{
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		return Neon->NeonCoreEndpoint;
	}
	return FString();
}

void UMetaSeedCoreSubsystem::SendGet(const FString& Path, void (UMetaSeedCoreSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UMetaSeedCoreSubsystem::SendPostJson(const FString& Path, const FString& Body, void (UMetaSeedCoreSubsystem::*Callback)(FHttpRequestPtr, FHttpResponsePtr, bool))
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(GetCoreEndpoint() + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->OnProcessRequestComplete().BindUObject(this, Callback);
	Request->ProcessRequest();
}

void UMetaSeedCoreSubsystem::RequestSeeds()
{
	if (GetCoreEndpoint().IsEmpty())
	{
		OnCoreSeedUpdated.Broadcast(SeedState);
		return;
	}
	SendGet(TEXT("/metaseed/seeds"), &UMetaSeedCoreSubsystem::OnSeedsResponse);
}

void UMetaSeedCoreSubsystem::EvolveSeeds(bool bForce, int32 PopulationSize)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		EvolveSeedsLocally();
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetNumberField(TEXT("population_size"), FMath::Clamp(PopulationSize, 2, 12));
	Payload->SetBoolField(TEXT("force"), bForce);
	Payload->SetNumberField(TEXT("generations"), SeedState.Genome.QBRAINProjectionHorizon);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/metaseed/seeds/evolve"), Body, &UMetaSeedCoreSubsystem::OnSeedsResponse);
}

void UMetaSeedCoreSubsystem::RollbackSeed(int32 Generation)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		if (LocalHistoryGenomes.Num() == 0)
		{
			OnCoreSeedUpdated.Broadcast(SeedState);
			return;
		}
		int32 Index = LocalHistoryGenomes.Num() - 1;
		if (Generation >= 0)
		{
			Index = INDEX_NONE;
			for (int32 i = 0; i < SeedState.HistoryGenerations.Num(); ++i)
			{
				if (SeedState.HistoryGenerations[i] == Generation)
				{
					Index = i;
					break;
				}
			}
			if (Index == INDEX_NONE)
			{
				OnCoreSeedUpdated.Broadcast(SeedState);
				return;
			}
		}
		LocalHistoryGenomes.Add(SeedState.Genome);
		SeedState.HistoryGenerations.Add(SeedState.CoreGeneration);
		SeedState.CoreGeneration++;
		SeedState.CoreId = FString::Printf(TEXT("CORE-G%d"), SeedState.CoreGeneration);
		SeedState.Genome = NormalizeGenome(LocalHistoryGenomes[Index]);
		SeedState.CoreFitness = WorldFitnessLocally(SeedState.Genome);
		SeedState.WorldFitness = SeedState.CoreFitness;
		ApplyGenomeLocally();
		OnCoreSeedUpdated.Broadcast(SeedState);
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetNumberField(TEXT("generation"), Generation);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/metaseed/seeds/rollback"), Body, &UMetaSeedCoreSubsystem::OnSeedsResponse);
}

void UMetaSeedCoreSubsystem::FreezeSeed(bool bFrozen)
{
	if (GetCoreEndpoint().IsEmpty())
	{
		SeedState.bFrozen = bFrozen;
		OnCoreSeedUpdated.Broadcast(SeedState);
		return;
	}
	TSharedPtr<FJsonObject> Payload = MakeShareable(new FJsonObject());
	Payload->SetBoolField(TEXT("frozen"), bFrozen);
	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Payload.ToSharedRef(), Writer);
	SendPostJson(TEXT("/metaseed/seeds/freeze"), Body, &UMetaSeedCoreSubsystem::OnSeedsResponse);
}

FMetaSeedGenome UMetaSeedCoreSubsystem::NormalizeGenome(const FMetaSeedGenome& Genome)
{
	FMetaSeedGenome Result = Genome;
	Result.EmergentChainThreshold = ClampGene(Result.EmergentChainThreshold, 0.20f, 0.60f);
	Result.EmergentChainSustain = ClampGene(Result.EmergentChainSustain, 0.10f, 0.45f);
	Result.EmergentChainDecay = ClampGene(Result.EmergentChainDecay, 0.60f, 0.95f);
	Result.EmergentMaxNewChains = FMath::Clamp(Result.EmergentMaxNewChains, 2, 12);
	Result.EntropyBudget = ClampGene(Result.EntropyBudget, 0.0f, 1.0f);
	Result.EntropyTarget = ClampGene(Result.EntropyTarget, 0.2f, 0.8f);
	Result.MutationScaleGentle = ClampGene(Result.MutationScaleGentle, 0.01f, 0.10f);
	Result.MutationScaleBalanced = ClampGene(Result.MutationScaleBalanced, 0.03f, 0.20f);
	Result.MutationScaleBold = ClampGene(Result.MutationScaleBold, 0.08f, 0.35f);
	Result.LeaderBrake = ClampGene(Result.LeaderBrake, 0.20f, 0.90f);
	Result.NicheGuardBonus = ClampGene(Result.NicheGuardBonus, 0.0f, 0.06f);
	Result.SeismicCaution = ClampGene(Result.SeismicCaution, 0.0f, 1.0f);
	Result.StoryAdaptivity = ClampGene(Result.StoryAdaptivity, 0.0f, 1.0f);
	Result.EvolutionBoldness = ClampGene(Result.EvolutionBoldness, 0.0f, 1.0f);
	Result.ReputationTrust = ClampGene(Result.ReputationTrust, 0.0f, 1.0f);
	Result.SciConfidenceThreshold = ClampGene(Result.SciConfidenceThreshold, 0.4f, 0.85f);
	Result.QBRAINProjectionHorizon = FMath::Clamp(Result.QBRAINProjectionHorizon, 3, 10);
	Result.QBRAINRiskThreshold = ClampGene(Result.QBRAINRiskThreshold, 0.4f, 0.95f);
	return Result;
}

FMetaSeedGenome UMetaSeedCoreSubsystem::ParseGenome(const TSharedPtr<FJsonObject>& GenomeObject)
{
	FMetaSeedGenome Parsed;
	if (GenomeObject.IsValid())
	{
		double Number = 0.0;
		if (GenomeObject->TryGetNumberField(TEXT("emergent_chain_threshold"), Number)) Parsed.EmergentChainThreshold = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("emergent_chain_sustain"), Number)) Parsed.EmergentChainSustain = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("emergent_chain_decay"), Number)) Parsed.EmergentChainDecay = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("emergent_max_new_chains"), Number)) Parsed.EmergentMaxNewChains = static_cast<int32>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("entropy_budget"), Number)) Parsed.EntropyBudget = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("entropy_target"), Number)) Parsed.EntropyTarget = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("mutation_scale_gentle"), Number)) Parsed.MutationScaleGentle = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("mutation_scale_balanced"), Number)) Parsed.MutationScaleBalanced = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("mutation_scale_bold"), Number)) Parsed.MutationScaleBold = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("leader_brake"), Number)) Parsed.LeaderBrake = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("niche_guard_bonus"), Number)) Parsed.NicheGuardBonus = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("seismic_caution"), Number)) Parsed.SeismicCaution = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("story_adaptivity"), Number)) Parsed.StoryAdaptivity = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("evolution_boldness"), Number)) Parsed.EvolutionBoldness = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("reputation_trust"), Number)) Parsed.ReputationTrust = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("sci_confidence_threshold"), Number)) Parsed.SciConfidenceThreshold = static_cast<float>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("qbrain_projection_horizon"), Number)) Parsed.QBRAINProjectionHorizon = static_cast<int32>(Number);
		if (GenomeObject->TryGetNumberField(TEXT("qbrain_risk_threshold"), Number)) Parsed.QBRAINRiskThreshold = static_cast<float>(Number);
	}
	return NormalizeGenome(Parsed);
}

void UMetaSeedCoreSubsystem::ParseSeedsResponse(const TSharedPtr<FJsonObject>& Root)
{
	if (!Root.IsValid())
	{
		return;
	}
	bool bOk = false;
	Root->TryGetBoolField(TEXT("ok"), bOk);
	if (!bOk)
	{
		return;
	}
	SeedState.bAvailable = true;
	SeedState.bFromCore = true;
	Root->TryGetBoolField(TEXT("frozen"), SeedState.bFrozen);
	double Number = 0.0;
	if (Root->TryGetNumberField(TEXT("evolution_count"), Number))
	{
		SeedState.EvolutionCount = static_cast<int32>(Number);
	}
	FString DecisionId;
	if (Root->TryGetStringField(TEXT("decision_id"), DecisionId) && !DecisionId.IsEmpty())
	{
		SeedState.LastDecisionId = DecisionId;
	}

	const TSharedPtr<FJsonObject>* CoreObject = nullptr;
	if (Root->TryGetObjectField(TEXT("core"), CoreObject) && CoreObject && CoreObject->IsValid())
	{
		const TSharedPtr<FJsonObject>& Core = *CoreObject;
		Core->TryGetStringField(TEXT("id"), SeedState.CoreId);
		if (Core->TryGetNumberField(TEXT("generation"), Number))
		{
			SeedState.CoreGeneration = static_cast<int32>(Number);
		}
		Core->TryGetStringField(TEXT("genome_hash"), SeedState.GenomeHash);
		if (Core->TryGetNumberField(TEXT("fitness"), Number))
		{
			SeedState.CoreFitness = static_cast<float>(Number);
			SeedState.WorldFitness = SeedState.CoreFitness;
		}
		FString CoreDecision;
		if (Core->TryGetStringField(TEXT("decision_id"), CoreDecision) && !CoreDecision.IsEmpty())
		{
			SeedState.LastDecisionId = CoreDecision;
		}
		const TSharedPtr<FJsonObject>* GenomeObject = nullptr;
		if (Core->TryGetObjectField(TEXT("genome"), GenomeObject) && GenomeObject && GenomeObject->IsValid())
		{
			SeedState.Genome = ParseGenome(*GenomeObject);
		}
	}

	SeedState.Population.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Population = nullptr;
	if (Root->TryGetArrayField(TEXT("population"), Population) && Population)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Population)
		{
			const TSharedPtr<FJsonObject> CandidateObject = Value->AsObject();
			if (!CandidateObject.IsValid())
			{
				continue;
			}
			FMetaSeedCandidate Candidate;
			CandidateObject->TryGetStringField(TEXT("id"), Candidate.Id);
			CandidateObject->TryGetStringField(TEXT("origin"), Candidate.Origin);
			CandidateObject->TryGetStringField(TEXT("status"), Candidate.Status);
			if (CandidateObject->TryGetNumberField(TEXT("simulated_fitness"), Number))
			{
				Candidate.SimulatedFitness = static_cast<float>(Number);
			}
			CandidateObject->TryGetStringField(TEXT("genome_hash"), Candidate.MutationsSummary);
			const TSharedPtr<FJsonObject>* GenomeObject = nullptr;
			if (CandidateObject->TryGetObjectField(TEXT("genome"), GenomeObject) && GenomeObject && GenomeObject->IsValid())
			{
				Candidate.Genome = ParseGenome(*GenomeObject);
			}
			const TSharedPtr<FJsonObject>* SciObject = nullptr;
			if (CandidateObject->TryGetObjectField(TEXT("sci"), SciObject) && SciObject && SciObject->IsValid())
			{
				(*SciObject)->TryGetStringField(TEXT("verdict"), Candidate.SciVerdict);
				(*SciObject)->TryGetStringField(TEXT("claim_id"), Candidate.SciClaimId);
			}
			SeedState.Population.Add(Candidate);
		}
	}

	SeedState.HistoryGenerations.Reset();
	const TArray<TSharedPtr<FJsonValue>>* History = nullptr;
	if (Root->TryGetArrayField(TEXT("history_generations"), History) && History)
	{
		for (const TSharedPtr<FJsonValue>& Value : *History)
		{
			SeedState.HistoryGenerations.Add(static_cast<int32>(Value->AsNumber()));
		}
	}

	const TSharedPtr<FJsonObject>* SelectionObject = nullptr;
	if (Root->TryGetObjectField(TEXT("selection"), SelectionObject) && SelectionObject && SelectionObject->IsValid())
	{
		FString WinnerId;
		if ((*SelectionObject)->TryGetStringField(TEXT("winner_id"), WinnerId) && !WinnerId.IsEmpty())
		{
			SeedState.LastSelectionWinnerId = WinnerId;
			OnSelectionCompleted.Broadcast(WinnerId, SeedState.CoreId);
		}
	}
	ApplyGenomeLocally();
	OnCoreSeedUpdated.Broadcast(SeedState);
}

void UMetaSeedCoreSubsystem::OnSeedsResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid())
	{
		OnCoreSeedUpdated.Broadcast(SeedState);
		return;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
	{
		ParseSeedsResponse(Root);
		return;
	}
	OnCoreSeedUpdated.Broadcast(SeedState);
}

float UMetaSeedCoreSubsystem::WorldFitnessLocally(const FMetaSeedGenome& Genome) const
{
	float Diversity = 0.2f;
	float Stability = 0.5f;
	float Activity = 0.2f;
	if (UNeonWorldSubsystem* Neon = GetNeon())
	{
		if (Neon->Species.Num() > 0)
		{
			float MinFitness = TNumericLimits<float>::Max();
			float Sum = 0.0f;
			for (const FNeonSpeciesState& Species : Neon->Species)
			{
				MinFitness = FMath::Min(MinFitness, Species.Fitness);
				Sum += Species.Fitness;
			}
			const float Mean = Sum / Neon->Species.Num();
			float Variance = 0.0f;
			for (const FNeonSpeciesState& Species : Neon->Species)
			{
				Variance += FMath::Square(Species.Fitness - Mean);
			}
			Variance /= Neon->Species.Num();
			Stability = FMath::Clamp(0.6f * FMath::Clamp(MinFitness / 1.2f, 0.0f, 1.0f)
				+ 0.4f * FMath::Clamp(1.0f - Variance * 2.0f, 0.0f, 1.0f), 0.0f, 1.0f);
		}
		if (Neon->Regions.Num() > 0)
		{
			float DangerSum = 0.0f;
			for (const FNeonRegionState& Region : Neon->Regions)
			{
				DangerSum += static_cast<float>(Region.Danger) / 10.0f;
			}
			Stability = FMath::Clamp(Stability * 0.7f + (1.0f - DangerSum / Neon->Regions.Num()) * 0.3f, 0.0f, 1.0f);
		}
	}
	if (UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr)
	{
		if (UEmergentSubsystem* Emergent = World->GetSubsystem<UEmergentSubsystem>())
		{
			TSet<FString> Rules;
			for (const FEmergentChain& Chain : Emergent->GetActiveChains())
			{
				Rules.Add(Chain.RuleId);
			}
			Diversity = FMath::Clamp(Rules.Num() / 10.0f, 0.0f, 1.0f);
			Activity = FMath::Clamp(Emergent->GetActiveChains().Num() / 8.0f, 0.0f, 1.0f);
		}
	}
	const float Entropy = Diversity;
	const float EntropyBalance = FMath::Clamp(1.0f - FMath::Abs(Entropy - Genome.EntropyTarget), 0.0f, 1.0f);
	return 0.25f * Diversity + 0.30f * Stability + 0.20f * 0.5f + 0.15f * Activity + 0.10f * EntropyBalance;
}

float UMetaSeedCoreSubsystem::SimulateCandidateLocally(const FMetaSeedGenome& Genome) const
{
	const float Base = WorldFitnessLocally(Genome);
	const float Threshold = FMath::Clamp(Genome.EmergentChainThreshold - (Genome.EntropyBudget - 0.5f) * 0.08f, 0.15f, 0.70f);
	const float Scale = Genome.MutationScaleBalanced * (1.0f - Genome.EvolutionBoldness)
		+ Genome.MutationScaleBold * Genome.EvolutionBoldness;
	float Predicted = Base
		+ (0.35f - Threshold) * 0.10f
		+ (0.09f - Scale) * 0.15f
		+ (0.45f - Genome.LeaderBrake) * 0.04f
		+ Genome.NicheGuardBonus * 0.8f
		+ (Genome.SciConfidenceThreshold - 0.6f) * 0.03f
		+ (Genome.StoryAdaptivity - 0.5f) * 0.03f;
	return FMath::Clamp(Predicted, 0.0f, 1.0f);
}

FMetaSeedGenome UMetaSeedCoreSubsystem::MutateGenome(const FMetaSeedGenome& Genome, FRandomStream& Rng, float Strength, FString& OutSummary)
{
	FMetaSeedGenome Mutated = NormalizeGenome(Genome);
	TArray<FString> Changes;
	auto MutateGene = [&](float& Gene, float Min, float Max, const TCHAR* Name)
	{
		if (Rng.FRand() < 0.45f)
		{
			const float Span = (Max - Min) * 0.12f * Strength;
			const float Next = ClampGene(Gene + Rng.FRandRange(-Span, Span), Min, Max);
			if (FMath::Abs(Next - Gene) > 0.0001f)
			{
				Changes.Add(FString::Printf(TEXT("%s %.3f->%.3f"), Name, Gene, Next));
				Gene = Next;
			}
		}
	};
	MutateGene(Mutated.EmergentChainThreshold, 0.20f, 0.60f, TEXT("emergent_chain_threshold"));
	MutateGene(Mutated.EmergentChainSustain, 0.10f, 0.45f, TEXT("emergent_chain_sustain"));
	MutateGene(Mutated.EmergentChainDecay, 0.60f, 0.95f, TEXT("emergent_chain_decay"));
	MutateGene(Mutated.EntropyBudget, 0.0f, 1.0f, TEXT("entropy_budget"));
	MutateGene(Mutated.EntropyTarget, 0.2f, 0.8f, TEXT("entropy_target"));
	MutateGene(Mutated.MutationScaleGentle, 0.01f, 0.10f, TEXT("mutation_scale_gentle"));
	MutateGene(Mutated.MutationScaleBalanced, 0.03f, 0.20f, TEXT("mutation_scale_balanced"));
	MutateGene(Mutated.MutationScaleBold, 0.08f, 0.35f, TEXT("mutation_scale_bold"));
	MutateGene(Mutated.LeaderBrake, 0.20f, 0.90f, TEXT("leader_brake"));
	MutateGene(Mutated.NicheGuardBonus, 0.0f, 0.06f, TEXT("niche_guard_bonus"));
	MutateGene(Mutated.SeismicCaution, 0.0f, 1.0f, TEXT("seismic_caution"));
	MutateGene(Mutated.StoryAdaptivity, 0.0f, 1.0f, TEXT("story_adaptivity"));
	MutateGene(Mutated.EvolutionBoldness, 0.0f, 1.0f, TEXT("evolution_boldness"));
	MutateGene(Mutated.ReputationTrust, 0.0f, 1.0f, TEXT("reputation_trust"));
	MutateGene(Mutated.SciConfidenceThreshold, 0.4f, 0.85f, TEXT("sci_confidence_threshold"));
	MutateGene(Mutated.QBRAINRiskThreshold, 0.4f, 0.95f, TEXT("qbrain_risk_threshold"));
	if (Changes.Num() == 0)
	{
		const float Next = ClampGene(Mutated.EntropyBudget + Rng.FRandRange(-0.05f, 0.05f), 0.0f, 1.0f);
		Changes.Add(FString::Printf(TEXT("entropy_budget %.3f->%.3f"), Mutated.EntropyBudget, Next));
		Mutated.EntropyBudget = Next;
	}
	OutSummary = FString::Join(Changes, TEXT(", "));
	return NormalizeGenome(Mutated);
}

FMetaSeedCoreState UMetaSeedCoreSubsystem::EvolveSeedsLocally()
{
	if (SeedState.bFrozen)
	{
		OnCoreSeedUpdated.Broadcast(SeedState);
		return SeedState;
	}
	const float CoreFitness = WorldFitnessLocally(SeedState.Genome);
	SeedState.CoreFitness = CoreFitness;
	FRandomStream Rng(SeedState.CoreGeneration * 7919 + LocalNextSeq * 104729);
	SeedState.Population.Reset();

	auto AddCandidate = [&](const FMetaSeedGenome& Genome, const FString& Origin, const FString& Summary)
	{
		FMetaSeedCandidate Candidate;
		Candidate.Id = FString::Printf(TEXT("SEED-L%04d"), LocalNextSeq++);
		Candidate.Origin = Origin;
		Candidate.Status = TEXT("candidate");
		Candidate.Genome = NormalizeGenome(Genome);
		Candidate.SimulatedFitness = SimulateCandidateLocally(Candidate.Genome);
		Candidate.MutationsSummary = Summary;
		// Lokalna weryfikacja SCI: twierdzenie o poprawie vs symulacja.
		if (Candidate.SimulatedFitness > CoreFitness + SelectionMargin)
		{
			Candidate.SciVerdict = TEXT("supported");
		}
		else if (Candidate.SimulatedFitness >= CoreFitness - 0.02f)
		{
			Candidate.SciVerdict = TEXT("partially_supported");
		}
		else
		{
			Candidate.SciVerdict = TEXT("refuted");
		}
		SeedState.Population.Add(Candidate);
	};

	AddCandidate(SeedState.Genome, TEXT("elite_core_clone"), TEXT(""));
	const float Strengths[5] = {0.6f, 1.0f, 1.4f, 0.8f, 1.2f};
	for (int32 Index = 0; Index < 4; ++Index)
	{
		FString Summary;
		AddCandidate(MutateGenome(SeedState.Genome, Rng, Strengths[Index], Summary), TEXT("mutation"), Summary);
	}
	FMetaSeedGenome Immigrant;
	Immigrant.EmergentChainThreshold = Rng.FRandRange(0.20f, 0.60f);
	Immigrant.EntropyBudget = Rng.FRandRange(0.0f, 1.0f);
	Immigrant.MutationScaleBold = Rng.FRandRange(0.08f, 0.35f);
	Immigrant.EvolutionBoldness = Rng.FRandRange(0.0f, 1.0f);
	AddCandidate(Immigrant, TEXT("random_immigrant"), TEXT("losowy genom"));

	FMetaSeedCandidate* Winner = nullptr;
	for (FMetaSeedCandidate& Candidate : SeedState.Population)
	{
		if (Candidate.Origin == TEXT("elite_core_clone") || Candidate.SciVerdict == TEXT("refuted"))
		{
			continue;
		}
		if (!Winner || Candidate.SimulatedFitness > Winner->SimulatedFitness)
		{
			Winner = &Candidate;
		}
	}
	SeedState.EvolutionCount++;
	if (Winner && Winner->SimulatedFitness > CoreFitness + SelectionMargin)
	{
		LocalHistoryGenomes.Add(SeedState.Genome);
		SeedState.HistoryGenerations.Add(SeedState.CoreGeneration);
		if (LocalHistoryGenomes.Num() > 40)
		{
			LocalHistoryGenomes.RemoveAt(0);
			SeedState.HistoryGenerations.RemoveAt(0);
		}
		SeedState.CoreGeneration++;
		SeedState.CoreId = FString::Printf(TEXT("CORE-G%d"), SeedState.CoreGeneration);
		SeedState.Genome = Winner->Genome;
		Winner->Status = TEXT("selected");
		SeedState.LastSelectionWinnerId = Winner->Id;
		OnSelectionCompleted.Broadcast(Winner->Id, SeedState.CoreId);
	}
	for (FMetaSeedCandidate& Candidate : SeedState.Population)
	{
		if (Candidate.Status == TEXT("candidate"))
		{
			Candidate.Status = TEXT("rejected");
		}
	}
	LearningNudgesLocally();
	SeedState.CoreFitness = WorldFitnessLocally(SeedState.Genome);
	SeedState.WorldFitness = SeedState.CoreFitness;
	ApplyGenomeLocally();
	OnCoreSeedUpdated.Broadcast(SeedState);
	return SeedState;
}

void UMetaSeedCoreSubsystem::LearningNudgesLocally()
{
	// Uczenie: słabe składowe fitness powodują małe korekty genów rdzenia.
	const float Fitness = WorldFitnessLocally(SeedState.Genome);
	if (Fitness < 0.45f)
	{
		SeedState.Genome.EntropyBudget = ClampGene(SeedState.Genome.EntropyBudget + 0.03f, 0.0f, 1.0f);
		SeedState.Genome.EmergentChainThreshold = ClampGene(SeedState.Genome.EmergentChainThreshold - 0.01f, 0.20f, 0.60f);
	}
	SeedState.Genome = NormalizeGenome(SeedState.Genome);
}

void UMetaSeedCoreSubsystem::ApplyGenomeLocally()
{
	// Genom rdzenia steruje progami emergencji przez GetEffectiveEmergentThreshold;
	// wagi METASeed synchronizuje UMetaSeedSubsystem przy kolejnym cyklu poznawczym.
	SeedState.Genome = NormalizeGenome(SeedState.Genome);
}

float UMetaSeedCoreSubsystem::GetEffectiveEmergentThreshold() const
{
	return FMath::Clamp(SeedState.Genome.EmergentChainThreshold
		- (SeedState.Genome.EntropyBudget - 0.5f) * 0.08f, 0.15f, 0.70f);
}

FString UMetaSeedCoreSubsystem::GetAdminSeedsText() const
{
	FString Text = FString::Printf(TEXT("METASeedy — rdzenny seed NEON-a i świata: %s (generacja %d)%s%s\n"),
		*SeedState.CoreId, SeedState.CoreGeneration,
		SeedState.bFrozen ? TEXT(" [ewolucja ZAMROŻONA]") : TEXT(" [ewolucja autonomiczna]"),
		SeedState.bFromCore ? TEXT(" [rdzeń NEON-a]") : TEXT(" [lokalny offline]"));
	Text += FString::Printf(TEXT("Fitness świata: %.3f; cykli ewolucji seeda: %d; historia generacji: %d\n"),
		SeedState.WorldFitness, SeedState.EvolutionCount, SeedState.HistoryGenerations.Num());
	Text += FString::Printf(TEXT("Genom: próg emergencji %.2f (efektywny %.2f), budżet entropii %.2f, mutacje %.2f/%.2f/%.2f, próg SCI %.2f, horyzont Q-BRAIN %d\n"),
		SeedState.Genome.EmergentChainThreshold, GetEffectiveEmergentThreshold(),
		SeedState.Genome.EntropyBudget,
		SeedState.Genome.MutationScaleGentle, SeedState.Genome.MutationScaleBalanced,
		SeedState.Genome.MutationScaleBold, SeedState.Genome.SciConfidenceThreshold,
		SeedState.Genome.QBRAINProjectionHorizon);
	Text += FString::Printf(TEXT("Populacja METASeedów: %d kandydatów\n"), SeedState.Population.Num());
	for (const FMetaSeedCandidate& Candidate : SeedState.Population)
	{
		Text += FString::Printf(TEXT("  - %s (%s, %s): fitness %.3f, SCI %s\n"),
			*Candidate.Id, *Candidate.Origin, *Candidate.Status,
			Candidate.SimulatedFitness, *Candidate.SciVerdict);
	}
	if (!SeedState.LastSelectionWinnerId.IsEmpty())
	{
		Text += FString::Printf(TEXT("Ostatnia selekcja: %s -> %s (decyzja %s)"),
			*SeedState.LastSelectionWinnerId, *SeedState.CoreId, *SeedState.LastDecisionId);
	}
	return Text;
}
