#include "NPC/NPCPsychologyComponent.h"
#include "FateComponent.h"
#include "Misc/Crc.h"

namespace
{
	// Wzmocnienie wkładów pamięci w ocenie: wagi czynów z FateComponent
	// (-14 za krzywdę ocalałego) są skalibrowane na prawdę o graczu,
	// a NPC reaguje mocniej na to, co widział sam. Pojedynczy wkład jest
	// przycinany, więc jedna widziana krzywda (-14 x 2.2 = -30.8) sama
	// nie robi jeszcze winnego — dopiero kilka czynów daje ścieżkę Guilty.
	constexpr float WitnessedScale = 2.2f;
	constexpr float RumorScale = 1.3f;
	constexpr float RumorBaseFactor = 0.6f;
	constexpr float WitnessedPerMemoryCap = 28.0f;
	constexpr float RumorPerMemoryCap = 18.0f;
	constexpr double WitnessedDecayDays = 90.0;
	constexpr double RumorDecayDays = 30.0;
	constexpr int32 MaxMemories = 64;
}

UNPCPsychologyComponent::UNPCPsychologyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f; // zanikanie emocji raz na sekundę
}

void UNPCPsychologyComponent::BeginPlay()
{
	Super::BeginPlay();

	// NPC ustawiony w edytorze (NPCId/Role z Blueprint) inicjalizuje się sam;
	// NPC spawnowany z kodu woła InitializePersonality przez NPCCharacter.
	if (!bPersonalityInitialized && !NPCId.IsNone())
	{
		InitializePersonality(NPCId, Role);
	}
}

double UNPCPsychologyComponent::GetWorldTimeDays()
{
	// Czwarty wymiar: czas świata = czas rzeczywisty. Q-BRAIN 4D traktuje
	// t jako zmienną obliczeniową — zanikanie pamięci liczy się od t.
	return static_cast<double>(FDateTime::Now().ToUnixTimestamp()) / 86400.0;
}

void UNPCPsychologyComponent::InitializePersonality(FName InNPCId, ENPCRole InRole)
{
	NPCId = InNPCId;
	Role = InRole;

	// Seed deterministyczny z NPCId: ten sam NPC ma tę samą osobowość
	// w każdej sesji, bez zapisu (zapis nadpisuje ją tylko po zmianach).
	const int32 Seed = static_cast<int32>(FCrc::StrCrc32(*InNPCId.ToString()));
	FRandomStream Stream(Seed);

	Personality.Courage = Stream.FRandRange(0.25f, 0.75f);
	Personality.Empathy = Stream.FRandRange(0.25f, 0.75f);
	Personality.Greed = Stream.FRandRange(0.2f, 0.7f);
	Personality.Loyalty = Stream.FRandRange(0.25f, 0.75f);
	Personality.Fearfulness = Stream.FRandRange(0.2f, 0.7f);
	Personality.Justice = Stream.FRandRange(0.25f, 0.75f);

	// Presety ról: cechy kluczowe dla roli są stałe, reszta zostaje losowa.
	switch (Role)
	{
	case ENPCRole::Guard:
		Personality.Justice = 0.9f;
		Personality.Courage = 0.8f;
		Personality.Loyalty = FMath::Max(Personality.Loyalty, 0.7f);
		Personality.Fearfulness = FMath::Min(Personality.Fearfulness, 0.35f);
		break;
	case ENPCRole::BountyHunter:
		Personality.Courage = 0.9f;
		Personality.Empathy = 0.2f;
		Personality.Greed = 0.6f;
		Personality.Justice = FMath::Max(Personality.Justice, 0.6f);
		Personality.Fearfulness = FMath::Min(Personality.Fearfulness, 0.3f);
		break;
	case ENPCRole::Trader:
		Personality.Greed = 0.7f;
		Personality.Courage = FMath::Min(Personality.Courage, 0.55f);
		break;
	case ENPCRole::Healer:
		Personality.Empathy = 0.9f;
		Personality.Justice = FMath::Max(Personality.Justice, 0.6f);
		break;
	case ENPCRole::Elder:
		Personality.Justice = 0.8f;
		Personality.Loyalty = 0.8f;
		Personality.Empathy = FMath::Max(Personality.Empathy, 0.6f);
		break;
	case ENPCRole::Survivor:
	default:
		break; // ocalały: osobowość w pełni losowa z seeda
	}

	Emotions = GetEmotionBaseline();
	bPersonalityInitialized = true;
}

FNPCEmotions UNPCPsychologyComponent::GetEmotionBaseline() const
{
	FNPCEmotions Baseline;
	Baseline.Fear = Personality.Fearfulness * 0.3f;
	Baseline.Trust = Personality.Empathy * 0.3f;
	Baseline.Anger = (1.0f - Personality.Empathy) * 0.08f + Personality.Justice * 0.05f;
	Baseline.Gratitude = 0.0f;
	return Baseline;
}

void UNPCPsychologyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Emocje zanikają ku poziomowi bazowemu osobowości (Tick co 1 s).
	const FNPCEmotions Baseline = GetEmotionBaseline();
	const float DecayRate = 0.02f; // ~2% różnicy na sekundę: strach po ataku trzyma minuty, nie godziny
	Emotions.Fear = FMath::Clamp(FMath::Lerp(Emotions.Fear, Baseline.Fear, DecayRate), 0.0f, 1.0f);
	Emotions.Trust = FMath::Clamp(FMath::Lerp(Emotions.Trust, Baseline.Trust, DecayRate * 0.5f), 0.0f, 1.0f);
	Emotions.Anger = FMath::Clamp(FMath::Lerp(Emotions.Anger, Baseline.Anger, DecayRate), 0.0f, 1.0f);
	Emotions.Gratitude = FMath::Clamp(FMath::Lerp(Emotions.Gratitude, Baseline.Gratitude, DecayRate * 0.5f), 0.0f, 1.0f);
}

void UNPCPsychologyComponent::ApplyEmotionDelta(float FearDelta, float TrustDelta, float AngerDelta, float GratitudeDelta)
{
	Emotions.Fear = FMath::Clamp(Emotions.Fear + FearDelta, 0.0f, 1.0f);
	Emotions.Trust = FMath::Clamp(Emotions.Trust + TrustDelta, 0.0f, 1.0f);
	Emotions.Anger = FMath::Clamp(Emotions.Anger + AngerDelta, 0.0f, 1.0f);
	Emotions.Gratitude = FMath::Clamp(Emotions.Gratitude + GratitudeDelta, 0.0f, 1.0f);
}

void UNPCPsychologyComponent::ApplyDeedEmotions(float Weight, bool bPersonal, float Strength)
{
	// Czyn widziany na własne oczy uderza w emocje mocniej niż plotka.
	const float PersonalFactor = bPersonal ? 1.0f : 0.45f;
	const float Magnitude = FMath::Clamp(FMath::Abs(Weight) / 20.0f, 0.0f, 1.0f) * Strength * PersonalFactor;

	if (Weight < 0.0f)
	{
		// Krzywda: strach (strachliwi mocniej, odważni słabiej) i gniew (sprawiedliwi mocniej).
		const float FearGain = Magnitude * (0.35f + Personality.Fearfulness * 0.6f) * (1.1f - Personality.Courage * 0.5f);
		const float AngerGain = Magnitude * (0.2f + Personality.Justice * 0.55f) * (0.6f + Personality.Courage * 0.4f);
		ApplyEmotionDelta(FearGain, -Magnitude * 0.3f, AngerGain, 0.0f);
	}
	else if (Weight > 0.0f)
	{
		// Pomoc: zaufanie i wdzięczność (empatyczni reagują mocniej).
		const float TrustGain = Magnitude * (0.3f + Personality.Empathy * 0.5f);
		const float GratitudeGain = Magnitude * (0.25f + Personality.Empathy * 0.45f);
		ApplyEmotionDelta(-Magnitude * 0.2f, TrustGain, -Magnitude * 0.15f, GratitudeGain);
	}
}

bool UNPCPsychologyComponent::HasRumor(int64 RumorId) const
{
	if (RumorId < 0)
	{
		return false;
	}
	for (const FNPCDeedMemory& Memory : Memories)
	{
		if (Memory.RumorId == RumorId)
		{
			return true;
		}
	}
	return false;
}

void UNPCPsychologyComponent::AddMemory(const FNPCDeedMemory& Memory)
{
	Memories.Add(Memory);

	// Limit pamięci: wypadają najsłabsze wspomnienia (siła x świeżość),
	// czyny widziane osobiście chroni wyższa efektywna siła.
	while (Memories.Num() > MaxMemories)
	{
		const double NowDays = GetWorldTimeDays();
		int32 WeakestIndex = 0;
		float WeakestScore = FLT_MAX;
		for (int32 Index = 0; Index < Memories.Num(); ++Index)
		{
			const FNPCDeedMemory& Candidate = Memories[Index];
			const double AgeDays = FMath::Max(0.0, NowDays - Candidate.WorldTimeDays);
			const double Tau = Candidate.bWitnessedPersonally ? WitnessedDecayDays : RumorDecayDays;
			float Score = Candidate.Strength * FMath::Exp(static_cast<float>(-AgeDays / Tau));
			if (Candidate.bWitnessedPersonally)
			{
				Score *= 2.0f;
			}
			if (Score < WeakestScore)
			{
				WeakestScore = Score;
				WeakestIndex = Index;
			}
		}
		Memories.RemoveAt(WeakestIndex);
	}
}

void UNPCPsychologyComponent::ObserveDeed(const FString& PlayerName, ELastNeonDeed Deed, bool bPersonal, float Strength, ELastNeonRegion Region, int64 RumorId)
{
	if (PlayerName.IsEmpty() || HasRumor(RumorId))
	{
		return;
	}

	FNPCDeedMemory Memory;
	Memory.PlayerName = PlayerName;
	Memory.Deed = Deed;
	Memory.Weight = UFateComponent::GetDeedWeight(Deed);
	Memory.bWitnessedPersonally = bPersonal;
	Memory.SourceName = bPersonal ? FString() : TEXT("Świadek w pobliżu");
	Memory.Region = Region;
	Memory.WorldTimeDays = GetWorldTimeDays();
	Memory.Strength = FMath::Clamp(Strength, 0.0f, 1.0f);
	Memory.RumorId = RumorId;
	AddMemory(Memory);

	ApplyDeedEmotions(Memory.Weight, bPersonal, Memory.Strength);
}

void UNPCPsychologyComponent::HearRumor(const FString& PlayerName, ELastNeonDeed Deed, float Strength, ELastNeonRegion Region, const FString& SourceName, int64 RumorId)
{
	if (PlayerName.IsEmpty() || HasRumor(RumorId))
	{
		return; // ta sama plotka słyszana drugi raz nie wzmacnia oceny
	}

	FNPCDeedMemory Memory;
	Memory.PlayerName = PlayerName;
	Memory.Deed = Deed;
	Memory.Weight = UFateComponent::GetDeedWeight(Deed);
	Memory.bWitnessedPersonally = false;
	Memory.SourceName = SourceName;
	Memory.Region = Region;
	Memory.WorldTimeDays = GetWorldTimeDays();
	Memory.Strength = FMath::Clamp(Strength, 0.0f, 1.0f);
	Memory.RumorId = RumorId;
	AddMemory(Memory);

	ApplyDeedEmotions(Memory.Weight, false, Memory.Strength);
}

FNPCPlayerJudgment UNPCPsychologyComponent::EvaluatePlayer(const FString& PlayerName) const
{
	FNPCPlayerJudgment Judgment;
	if (PlayerName.IsEmpty())
	{
		return Judgment;
	}

	const double NowDays = GetWorldTimeDays();
	float Sum = 0.0f;
	float WitnessedEvidence = 0.0f;
	float RumorEvidence = 0.0f;

	for (const FNPCDeedMemory& Memory : Memories)
	{
		if (Memory.PlayerName != PlayerName)
		{
			continue;
		}
		Judgment.KnownDeedCount++;

		const double AgeDays = FMath::Max(0.0, NowDays - Memory.WorldTimeDays);
		if (Memory.bWitnessedPersonally)
		{
			Judgment.WitnessedDeedCount++;
			const float Decay = FMath::Exp(static_cast<float>(-AgeDays / WitnessedDecayDays));
			float Contribution = Memory.Weight * WitnessedScale * Memory.Strength * Decay;
			Contribution = FMath::Clamp(Contribution, -WitnessedPerMemoryCap, WitnessedPerMemoryCap);
			Sum += Contribution;
			WitnessedEvidence += Memory.Strength * Decay;
		}
		else
		{
			const float Decay = FMath::Exp(static_cast<float>(-AgeDays / RumorDecayDays));
			float Contribution = Memory.Weight * RumorBaseFactor * RumorScale * Memory.Strength * Decay;
			Contribution = FMath::Clamp(Contribution, -RumorPerMemoryCap, RumorPerMemoryCap);
			Sum += Contribution;
			RumorEvidence += Memory.Strength * Decay;
		}
	}

	Judgment.PerceivedMorality = FMath::Clamp(Sum, -100.0f, 100.0f);
	Judgment.PerceivedPath = GetFatePathFromMorality(Judgment.PerceivedMorality);

	// Pewność rośnie z dowodami: czyn widziany osobiście waży ~3x plotkę.
	Judgment.Confidence = FMath::Clamp(
		1.0f - FMath::Exp(-(WitnessedEvidence * 0.7f + RumorEvidence * 0.25f)), 0.0f, 1.0f);
	if (Judgment.KnownDeedCount == 0)
	{
		Judgment.Confidence = 0.0f;
	}
	return Judgment;
}

ENPCReaction UNPCPsychologyComponent::DecideReaction(const FString& PlayerName) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);

	switch (Judgment.PerceivedPath)
	{
	case EFatePath::Pure:
		// Czysty: empatyczny albo ufający NPC pomaga; handlarz wita rabatem.
		if (Personality.Empathy >= 0.6f || Emotions.Trust >= 0.5f)
		{
			return ENPCReaction::TrustHelp;
		}
		return ENPCReaction::Welcome;

	case EFatePath::Guilty:
	{
		// Winny: kolejność macierzy = priorytet psychologii NPC.
		if (Role == ENPCRole::BountyHunter && Judgment.Confidence >= 0.4f)
		{
			return ENPCReaction::HuntBounty;
		}
		// Skrajny strach łamie nawet odważnego (emocje chwilowe > cechy),
		// poza łowcą nagród, który poluje z zawodu.
		if (Emotions.Fear >= 0.85f && Role != ENPCRole::BountyHunter)
		{
			return ENPCReaction::FearAvoid;
		}
		if (Personality.Courage >= 0.7f && Personality.Justice >= 0.6f)
		{
			return ENPCReaction::Confront;
		}
		if (Personality.Loyalty >= 0.7f)
		{
			return ENPCReaction::AlertGuards;
		}
		if (Role == ENPCRole::Trader && Personality.Greed >= 0.6f)
		{
			return ENPCReaction::GreedyTrade;
		}
		if (Personality.Fearfulness >= 0.5f)
		{
			return ENPCReaction::FearAvoid;
		}
		return ENPCReaction::RefuseTrade;
	}

	case EFatePath::Neutral:
	default:
		// Neutralny: handlarz handluje normalnie, reszta uprzejma ostrożność.
		if (Role == ENPCRole::Trader)
		{
			return ENPCReaction::Welcome;
		}
		return ENPCReaction::PoliteCaution;
	}
}

float UNPCPsychologyComponent::GetPriceMultiplierForPlayer(const FString& PlayerName) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);
	const ENPCReaction Reaction = DecideReaction(PlayerName);

	switch (Judgment.PerceivedPath)
	{
	case EFatePath::Pure:
		// Czysty: 0.9 -> 0.8 wraz z empatią NPC; wdzięczność pogłębia rabat o maks. 0.03.
		return FMath::Clamp(0.9f - Personality.Empathy * 0.1f - Emotions.Gratitude * 0.03f, 0.8f, 0.9f);
	case EFatePath::Guilty:
		if (Reaction == ENPCReaction::GreedyTrade)
		{
			return 1.6f;
		}
		// Pozostałe reakcje na winnego blokują handel (CanTradeWithPlayer),
		// mnożnik jest tylko informacyjny dla UI cen.
		return 1.35f;
	case EFatePath::Neutral:
	default:
		return 1.0f;
	}
}

bool UNPCPsychologyComponent::CanTradeWithPlayer(const FString& PlayerName) const
{
	switch (DecideReaction(PlayerName))
	{
	case ENPCReaction::Welcome:
	case ENPCReaction::TrustHelp:
	case ENPCReaction::PoliteCaution:
	case ENPCReaction::GreedyTrade:
		return true;
	case ENPCReaction::FearAvoid:
	case ENPCReaction::RefuseTrade:
	case ENPCReaction::Confront:
	case ENPCReaction::AlertGuards:
	case ENPCReaction::HuntBounty:
	default:
		return false;
	}
}

bool UNPCPsychologyComponent::OffersShelter(const FString& PlayerName) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);
	return Judgment.PerceivedPath == EFatePath::Pure && Personality.Empathy >= 0.5f;
}

bool UNPCPsychologyComponent::OffersTrustQuest(const FString& PlayerName) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);
	return Judgment.PerceivedPath == EFatePath::Pure && Judgment.Confidence >= 0.3f;
}

bool UNPCPsychologyComponent::OffersRedemptionQuest(const FString& PlayerName) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);
	return Judgment.PerceivedPath == EFatePath::Guilty && Personality.Empathy >= 0.4f;
}

int32 UNPCPsychologyComponent::PickDialogueVariant(int32 VariantCount, bool bGreeting) const
{
	if (VariantCount <= 1)
	{
		return 0;
	}
	// Deterministycznie z NPCId i dnia świata: ten sam NPC mówi dziś to samo,
	// jutro może inaczej (bez losowości per wywołanie).
	const int32 DayBucket = static_cast<int32>(GetWorldTimeDays());
	const uint32 Hash = FCrc::StrCrc32(*NPCId.ToString())
		+ static_cast<uint32>(DayBucket * 2654435761u)
		+ (bGreeting ? 97u : 193u);
	return static_cast<int32>(Hash % static_cast<uint32>(VariantCount));
}

FString UNPCPsychologyComponent::GetDialogueLine(const FString& PlayerName, bool bGreeting) const
{
	const FNPCPlayerJudgment Judgment = EvaluatePlayer(PlayerName);
	const ENPCReaction Reaction = DecideReaction(PlayerName);

	TArray<FString> Lines;

	if (Judgment.PerceivedPath == EFatePath::Pure)
	{
		if (Reaction == ENPCReaction::TrustHelp)
		{
			Lines.Add(TEXT("NEON mówi, że masz czyste ręce. Wejdź, ogrzej się."));
			Lines.Add(TEXT("Widziałem, jak pomagasz ludziom. Usiądź przy ogniu — jesteś wśród swoich."));
			Lines.Add(TEXT("Czysty los widać z daleka. Jeśli czegoś potrzebujesz, powiedz."));
			if (Role == ENPCRole::Healer)
			{
				Lines.Add(TEXT("Twoje ręce leczą, nie ranią. Pokaż rany — opatrzę cię bez zapłaty."));
			}
		}
		else
		{
			Lines.Add(TEXT("Witaj, wędrowcze. Ludzie dobrze o tobie mówią."));
			Lines.Add(TEXT("Czyste ręce, spokojne oczy. Zapraszam — dla takich jak ty ceny są łagodniejsze."));
			Lines.Add(TEXT("NEON cię zna i nie odwraca wzroku. To rzadkie. Wejdź."));
		}
	}
	else if (Judgment.PerceivedPath == EFatePath::Guilty)
	{
		switch (Reaction)
		{
		case ENPCReaction::FearAvoid:
			Lines.Add(TEXT("Znam twoje czyny… proszę, odejdź."));
			Lines.Add(TEXT("Nie zbliżaj się! Wiem, co zrobiłeś ludziom."));
			Lines.Add(TEXT("Zostaw mnie… nie mam nic, co mógłbyś zabrać."));
			break;
		case ENPCReaction::Confront:
			Lines.Add(TEXT("Stój! Ludzie widzieli, co zrobiłeś."));
			Lines.Add(TEXT("Winny i nieczysty — tak mówi o tobie ten region. Wynoś się stąd."));
			Lines.Add(TEXT("Jeden krok bliżej, a pożałujesz. Straż już wie o tobie."));
			break;
		case ENPCReaction::AlertGuards:
			Lines.Add(TEXT("Straż! To ten, o którym mówią plotki!"));
			Lines.Add(TEXT("Nie uciekniesz od tego, co zrobiłeś. Strażnicy już idą."));
			Lines.Add(TEXT("Ludzie cię rozpoznali. Lepiej odejdź, zanim przyjdą strażnicy."));
			break;
		case ENPCReaction::HuntBounty:
			Lines.Add(TEXT("Za twoją głowę płacą w tym regionie. Nic osobistego."));
			Lines.Add(TEXT("NEON pokazał mi twoje czyny. Nagroda jest moja."));
			Lines.Add(TEXT("Uciekaj albo walcz — cena za ciebie już ustalona."));
			break;
		case ENPCReaction::GreedyTrade:
			Lines.Add(TEXT("Handel z tobą to ryzyko, przyjacielu. A ryzyko kosztuje. Dużo."));
			Lines.Add(TEXT("Nikt inny ci nie sprzeda. Moje ceny znasz — płacisz albo głodujesz."));
			Lines.Add(TEXT("Winni płacą podwójnie. Takie są zasady ruin."));
			break;
		case ENPCReaction::RefuseTrade:
		default:
			Lines.Add(TEXT("Z tobą nie handluję. Odejdź."));
			Lines.Add(TEXT("Moje drzwi są zamknięte dla ludzi z twoimi czynami."));
			Lines.Add(TEXT("Nie. Nie dla ciebie. Szukaj szczęścia gdzie indziej."));
			break;
		}

		// Empatyczny NPC zostawia winnemu furtkę odkupienia.
		if (OffersRedemptionQuest(PlayerName))
		{
			Lines.Add(TEXT("…Widzę w tobie winę, ale też szansę. Zwróć ludziom to, co zabrałeś, a świat zmieni o tobie zdanie."));
		}
	}
	else
	{
		// Neutralny: uprzejma ostrożność (handlarz: zwykłe powitanie handlowe).
		if (Role == ENPCRole::Trader)
		{
			Lines.Add(TEXT("Witaj. Ceny jak dla wszystkich — uczciwe i stałe."));
			Lines.Add(TEXT("Rozglądaj się. Płacić trzeba z góry, bez wyjątków."));
			Lines.Add(TEXT("Dzień dobry. Handel idzie, świat się kręci."));
		}
		else
		{
			Lines.Add(TEXT("Dzień dobry. Nie znam cię jeszcze — czas pokaże, kim jesteś."));
			Lines.Add(TEXT("Witaj w ruinach. Bądź ostrożny, ludzie tu najpierw patrzą, potem ufają."));
			Lines.Add(TEXT("NEON jeszcze o tobie milczy. To znaczy, że twój los dopiero się pisze."));
		}
	}

	if (Lines.IsEmpty())
	{
		return TEXT("Witaj w Meta Universum.");
	}
	return Lines[PickDialogueVariant(Lines.Num(), bGreeting)];
}

FNPCSaveState UNPCPsychologyComponent::GetSaveState() const
{
	FNPCSaveState State;
	State.NPCId = NPCId;
	State.Personality = Personality;
	State.Emotions = Emotions;
	State.Memories = Memories;
	return State;
}

void UNPCPsychologyComponent::RestoreSaveState(const FNPCSaveState& State)
{
	NPCId = State.NPCId;
	Personality = State.Personality;
	Emotions = State.Emotions;
	Memories = State.Memories;
	bPersonalityInitialized = true;
}
