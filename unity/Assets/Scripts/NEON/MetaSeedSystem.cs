// Last Neon - MetaSeedSystem.cs
// METASEEDY: rdzenny seed NEON-a i swiata oraz populacja seedow potomnych.
// Decyzja Wiktora (2026-12-13): "Metaseedy stworz i seed meta rdzenny neona
// i swiata - on sie uczy, a swiat autonomicznie ewoluuje".
//
// Model (lustro rdzenia NEON-a metaseed_seeds.py):
// - Rdzenny seed (core seed): seed-genom NEON-a i swiata - progi emergencji,
//   budzet i cel entropii, parametry ewolucji gatunkow (skale mutacji,
//   hamulec lidera, straznik niszy), wagi METASeed, prog SCI, parametry
//   Q-BRAIN. Wersjonowany pokoleniami, z historia do rollbacku.
// - METASeedy: populacja wariantow rdzenia (mutacje). Kazdy kandydat jest
//   testowany lokalna symulacja (projekcja stabilnosci regionow/gatunkow +
//   roznorodnosc lancuchow emergentnych) i lokalna weryfikacja SCI
//   (twierdzenie o poprawie fitness vs wynik symulacji). Zwyciezca selekcji
//   staje sie nowym rdzeniem - seed ewoluuje.
// - Uczenie: fitness swiata (roznorodnosc zdarzen, stabilnosc, aktywnosc
//   gracza, rownowaga entropii) mierzony co cykl; slabe skladowe powoduja
//   male, ograniczone korekty genow rdzenia (dziennik uczenia).
// - Autonomia: ewolucja seeda dziala lokalnie (offline) i synchronizuje sie
//   z rdzeniem NEON-a (NeonCoreClient: /metaseed/seeds/*). Online rdzen
//   NEON-a jest zrodlem prawdy; offline klient ewoluuje seed lokalnie.
// - Genom rdzenia steruje EmergentSystem (progi lancuchow, budzet entropii).
//
// Granice uczciwosci: obliczeniowy system ewolucji parametrow gry
// (algorytm genetyczny na parametrach NEON-a), nie swiadomosc ani AGI.
using System;
using System.Collections.Generic;
using System.Text;
using UnityEngine;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.NEON
{
    [Serializable]
    public class MetaSeedCandidate
    {
        public string id;
        public string origin;          // elite_core_clone / mutation / random_immigrant
        public string status;          // candidate / selected / rejected
        public float[] genome;         // 18 genow (MetaSeedSystem.GeneNames)
        public float simulatedFitness;
        public string sciVerdict;      // supported / partially_supported / refuted
        public string mutationsSummary;
    }

    [Serializable]
    public class MetaSeedCoreSnapshot
    {
        public int generation;
        public float[] genome;
        public float fitness;
        public string origin;
    }

    public class MetaSeedSystem : MonoBehaviour
    {
        public static MetaSeedSystem Instance { get; private set; }

        // Kolejnosc genow zgodna z rdzeniem NEON-a (metaseed_seeds.GENOME_SPEC).
        public static readonly string[] GeneNames =
        {
            "emergent_chain_threshold", "emergent_chain_sustain", "emergent_chain_decay",
            "emergent_max_new_chains", "entropy_budget", "entropy_target",
            "mutation_scale_gentle", "mutation_scale_balanced", "mutation_scale_bold",
            "leader_brake", "niche_guard_bonus", "seismic_caution",
            "story_adaptivity", "evolution_boldness", "reputation_trust",
            "sci_confidence_threshold", "qbrain_projection_horizon", "qbrain_risk_threshold"
        };
        public const int GeneCount = 18;
        private static readonly float[] GeneDefaults =
            { 0.35f, 0.22f, 0.82f, 8f, 0.5f, 0.5f, 0.04f, 0.09f, 0.18f, 0.45f, 0.015f, 0.5f, 0.5f, 0.5f, 0.5f, 0.6f, 5f, 0.7f };
        private static readonly float[] GeneMin =
            { 0.20f, 0.10f, 0.60f, 2f, 0f, 0.2f, 0.01f, 0.03f, 0.08f, 0.20f, 0f, 0f, 0f, 0f, 0f, 0.4f, 3f, 0.4f };
        private static readonly float[] GeneMax =
            { 0.60f, 0.45f, 0.95f, 12f, 1f, 0.8f, 0.10f, 0.20f, 0.35f, 0.90f, 0.06f, 1f, 1f, 1f, 1f, 0.85f, 10f, 0.95f };
        private static readonly bool[] GeneIsInt =
            { false, false, false, true, false, false, false, false, false, false, false, false, false, false, false, false, true, false };

        public const float SelectionMargin = 0.005f;
        public const int MaxHistory = 40;

        [Header("METASeedy")]
        public int populationSize = 6;
        public float autonomousIntervalSeconds = 600f; // autonomiczny krok seeda co 10 min gry
        public bool autonomousEvolution = true;

        public int CoreGeneration { get; private set; }
        public float[] CoreGenome { get; private set; } = DefaultGenome();
        public float CoreFitness { get; private set; }
        public bool Frozen { get; private set; }
        public int EvolutionCount { get; private set; }
        public bool FromCore { get; private set; }

        private readonly List<MetaSeedCandidate> _population = new List<MetaSeedCandidate>();
        public IReadOnlyList<MetaSeedCandidate> Population { get { return _population; } }
        private readonly List<MetaSeedCoreSnapshot> _history = new List<MetaSeedCoreSnapshot>();
        public IReadOnlyList<MetaSeedCoreSnapshot> History { get { return _history; } }
        private readonly List<string> _learningLog = new List<string>();
        public IReadOnlyList<string> LearningLog { get { return _learningLog; } }

        private int _nextSeq = 1;
        private float _timer;
        private System.Random _rng = new System.Random(7919);

        public event Action OnCoreSeedChanged;
        public event Action<MetaSeedCandidate> OnSeedSelected;

        public string CoreId { get { return "CORE-G" + CoreGeneration; } }

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            CoreFitness = WorldFitness(CoreGenome, out _, out _, out _, out _);
            ApplyGenomeToSystems();
        }

        private void OnEnable()
        {
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnMetaSeeds += OnCoreSeedsResponse;
        }

        private void OnDisable()
        {
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnMetaSeeds -= OnCoreSeedsResponse;
        }

        private void Update()
        {
            if (!autonomousEvolution || Frozen) return;
            _timer += Time.deltaTime;
            if (_timer < autonomousIntervalSeconds) return;
            _timer = 0f;
            EvolveSeeds(force: false); // swiat ewoluuje autonomicznie
        }

        // ------------------------------------------------------------------
        // Genom
        // ------------------------------------------------------------------

        public static float[] DefaultGenome()
        {
            return (float[])GeneDefaults.Clone();
        }

        public static float[] NormalizeGenome(float[] genome)
        {
            var result = DefaultGenome();
            if (genome == null) return result;
            for (int i = 0; i < GeneCount && i < genome.Length; i++)
                result[i] = ClampGene(i, genome[i]);
            return result;
        }

        private static float ClampGene(int index, float value)
        {
            float clamped = Mathf.Clamp(value, GeneMin[index], GeneMax[index]);
            return GeneIsInt[index] ? Mathf.Round(clamped) : clamped;
        }

        public float Gene(string name)
        {
            int index = Array.IndexOf(GeneNames, name);
            return index >= 0 ? CoreGenome[index] : 0f;
        }

        private float[] MutateGenome(float[] genome, float strength, out string summary)
        {
            var mutated = NormalizeGenome(genome);
            var changes = new List<string>();
            for (int i = 0; i < GeneCount; i++)
            {
                if (_rng.NextDouble() < 0.45)
                {
                    float span = (GeneMax[i] - GeneMin[i]) * 0.12f * strength;
                    float delta = (float)(_rng.NextDouble() * 2.0 - 1.0) * span;
                    float next = ClampGene(i, mutated[i] + delta);
                    if (Mathf.Abs(next - mutated[i]) > 0.0001f)
                    {
                        changes.Add(GeneNames[i] + " " + mutated[i].ToString("0.###") + "->" + next.ToString("0.###"));
                        mutated[i] = next;
                    }
                }
            }
            if (changes.Count == 0)
            {
                int i = _rng.Next(GeneCount);
                float next = ClampGene(i, mutated[i] + (float)(_rng.NextDouble() * 2.0 - 1.0) * (GeneMax[i] - GeneMin[i]) * 0.08f * strength);
                changes.Add(GeneNames[i] + " " + mutated[i].ToString("0.###") + "->" + next.ToString("0.###"));
                mutated[i] = next;
            }
            summary = string.Join(", ", changes);
            return mutated;
        }

        private float[] RandomGenome()
        {
            var genome = new float[GeneCount];
            for (int i = 0; i < GeneCount; i++)
                genome[i] = ClampGene(i, GeneMin[i] + (float)_rng.NextDouble() * (GeneMax[i] - GeneMin[i]));
            return genome;
        }

        // ------------------------------------------------------------------
        // Fitness swiata i symulacja kandydata
        // ------------------------------------------------------------------

        /// <summary>Mierzalny fitness swiata: roznorodnosc, stabilnosc, aktywnosc, entropia.</summary>
        public float WorldFitness(float[] genome, out float diversity, out float stability,
            out float activity, out float entropyBalance)
        {
            genome = NormalizeGenome(genome);
            var emergent = EmergentSystem.Instance;
            var rules = new HashSet<string>();
            if (emergent != null)
                foreach (var chain in emergent.ActiveChains) rules.Add(chain.ruleId);
            diversity = Mathf.Clamp01(rules.Count / 10f);

            stability = 0.5f;
            var map = FindObjectOfType<WorldMap>();
            if (map != null && map.Regions.Count > 0)
            {
                float dangerSum = 0f;
                foreach (var region in map.Regions.Values) dangerSum += region.dangerLevel;
                float avgDanger = dangerSum / map.Regions.Count; // 0..1
                stability = Mathf.Clamp01(1f - avgDanger * 0.7f);
            }

            activity = emergent != null ? Mathf.Clamp01(emergent.ActiveChains.Count / 8f) : 0.2f;

            float entropy = rules.Count > 1 ? Mathf.Clamp01(rules.Count / 10f) : 0.1f;
            entropyBalance = Mathf.Clamp01(1f - Mathf.Abs(entropy - genome[5])); // entropy_target

            return 0.25f * diversity + 0.30f * stability + 0.20f * 0.5f
                 + 0.15f * activity + 0.10f * entropyBalance;
        }

        /// <summary>Symulacja kandydata: projekcja stabilnosci i roznorodnosci dla genomu.</summary>
        public float SimulateCandidate(float[] genome)
        {
            genome = NormalizeGenome(genome);
            float fitness = WorldFitness(genome, out float diversity, out float stability, out float activity, out float entropyBalance);
            // Projekcja: nizszy prog emergencji i wyzszy budzet entropii zwiekszaja
            // roznorodnosc; lagodniejsze mutacje i silniejszy hamulec lidera stabilizuja swiat.
            float threshold = Mathf.Clamp(genome[0] - (genome[4] - 0.5f) * 0.08f, 0.15f, 0.70f);
            float diversityPred = Mathf.Clamp01(diversity + (0.35f - threshold) * 0.8f + genome[4] * 0.15f);
            float boldness = genome[13];
            float scale = genome[7] * (1f - boldness) + genome[8] * boldness;
            float stabilityPred = Mathf.Clamp01(stability + (0.09f - scale) * 0.6f + (0.45f - genome[9]) * 0.2f + genome[10] * 2f);
            float activityPred = Mathf.Clamp01(activity * (0.7f + 0.6f * genome[12]));
            float predictionPred = Mathf.Clamp01(0.5f + (genome[15] - 0.6f) * 0.15f - Mathf.Max(0f, genome[17] - 0.7f) * 0.1f);
            return 0.25f * diversityPred + 0.30f * stabilityPred + 0.20f * predictionPred
                 + 0.15f * activityPred + 0.10f * entropyBalance;
        }

        /// <summary>Lokalna weryfikacja SCI: twierdzenie o poprawie vs wynik symulacji.</summary>
        private string VerifyCandidateSci(MetaSeedCandidate candidate, float coreFitness)
        {
            if (candidate == null || candidate.genome == null) return "refuted";
            float resimulated = SimulateCandidate(candidate.genome);
            if (Mathf.Abs(resimulated - candidate.simulatedFitness) > 0.05f) return "refuted";
            if (candidate.simulatedFitness > coreFitness + SelectionMargin) return "supported";
            if (candidate.simulatedFitness >= coreFitness - 0.02f) return "partially_supported";
            return "refuted";
        }

        // ------------------------------------------------------------------
        // Ewolucja seeda: mutacja -> symulacja -> SCI -> selekcja -> uczenie
        // ------------------------------------------------------------------

        public bool EvolveSeeds(bool force = false)
        {
            if (Frozen && !force) return false;
            float coreFitness = WorldFitness(CoreGenome, out _, out _, out _, out _);
            CoreFitness = coreFitness;
            _population.Clear();

            AddCandidate(CoreGenome, "elite_core_clone", "");
            float[] strengths = { 0.6f, 1.0f, 1.4f, 0.8f, 1.2f, 1.8f };
            int mutants = Mathf.Max(1, populationSize - 2);
            for (int i = 0; i < mutants; i++)
            {
                var genome = MutateGenome(CoreGenome, strengths[i % strengths.Length], out string summary);
                AddCandidate(genome, "mutation", summary);
            }
            AddCandidate(RandomGenome(), "random_immigrant", "losowy genom");

            MetaSeedCandidate winner = null;
            foreach (var candidate in _population)
            {
                candidate.simulatedFitness = SimulateCandidate(candidate.genome);
                candidate.sciVerdict = VerifyCandidateSci(candidate, coreFitness);
                if (candidate.origin == "elite_core_clone") continue;
                if (candidate.sciVerdict == "refuted") continue;
                if (winner == null || candidate.simulatedFitness > winner.simulatedFitness)
                    winner = candidate;
            }

            EvolutionCount++;
            bool selected = false;
            if (winner != null && winner.simulatedFitness > coreFitness + SelectionMargin)
            {
                _history.Add(new MetaSeedCoreSnapshot
                {
                    generation = CoreGeneration,
                    genome = (float[])CoreGenome.Clone(),
                    fitness = coreFitness,
                    origin = CoreId
                });
                if (_history.Count > MaxHistory) _history.RemoveAt(0);
                CoreGeneration++;
                CoreGenome = NormalizeGenome(winner.genome);
                winner.status = "selected";
                selected = true;
                ApplyGenomeToSystems();
                OnSeedSelected?.Invoke(winner);
            }
            foreach (var candidate in _population)
                if (candidate.status == "candidate") candidate.status = "rejected";

            LearningNudges();
            CoreFitness = WorldFitness(CoreGenome, out _, out _, out _, out _);
            OnCoreSeedChanged?.Invoke();

            // Synchronizacja z rdzeniem NEON-a (online rdzen jest zrodlem prawdy).
            if (NeonCoreClient.Instance != null && NeonCoreClient.Instance.IsOnline)
                NeonCoreClient.Instance.EvolveMetaSeeds(force: true, populationSize: populationSize);
            return selected;
        }

        private void AddCandidate(float[] genome, string origin, string summary)
        {
            _population.Add(new MetaSeedCandidate
            {
                id = "SEED-L" + (_nextSeq++).ToString("0000"),
                origin = origin,
                status = "candidate",
                genome = NormalizeGenome(genome),
                mutationsSummary = summary
            });
        }

        /// <summary>Uczenie rdzenia: male korekty genow na podstawie slabych skladowych fitness.</summary>
        private void LearningNudges()
        {
            WorldFitness(CoreGenome, out float diversity, out float stability, out _, out float entropyBalance);
            if (diversity < 0.35f)
            {
                Nudge(4, 0.03f, "niska roznorodnosc: budzet entropii w gore");
                Nudge(0, -0.01f, "niska roznorodnosc: prog emergencji w dol");
            }
            if (stability < 0.35f)
            {
                Nudge(8, -0.01f, "niska stabilnosc: lagodniejsze mutacje odwazne");
                Nudge(9, -0.02f, "niska stabilnosc: silniejszy hamulec lidera");
            }
            if (entropyBalance < 0.6f)
                Nudge(4, 0.02f, "entropia odbiega od celu: korekta budzetu entropii");
        }

        private void Nudge(int geneIndex, float delta, string reason)
        {
            float old = CoreGenome[geneIndex];
            float next = ClampGene(geneIndex, old + delta);
            if (Mathf.Abs(next - old) < 0.0001f) return;
            CoreGenome[geneIndex] = next;
            _learningLog.Add(GeneNames[geneIndex] + " " + old.ToString("0.###") + "->" + next.ToString("0.###")
                + " (" + reason + ")");
            if (_learningLog.Count > 120) _learningLog.RemoveAt(0);
            ApplyGenomeToSystems();
        }

        // ------------------------------------------------------------------
        // Kontrola admina
        // ------------------------------------------------------------------

        public bool RollbackSeed(int generation = -1)
        {
            if (_history.Count == 0) return false;
            MetaSeedCoreSnapshot target = null;
            if (generation >= 0)
            {
                for (int i = _history.Count - 1; i >= 0; i--)
                    if (_history[i].generation == generation) { target = _history[i]; break; }
                if (target == null) return false;
            }
            else target = _history[_history.Count - 1];

            _history.Add(new MetaSeedCoreSnapshot
            {
                generation = CoreGeneration,
                genome = (float[])CoreGenome.Clone(),
                fitness = CoreFitness,
                origin = CoreId
            });
            CoreGeneration++;
            CoreGenome = NormalizeGenome(target.genome);
            ApplyGenomeToSystems();
            CoreFitness = WorldFitness(CoreGenome, out _, out _, out _, out _);
            OnCoreSeedChanged?.Invoke();
            if (NeonCoreClient.Instance != null && NeonCoreClient.Instance.IsOnline)
                NeonCoreClient.Instance.RollbackMetaSeed(generation);
            return true;
        }

        public void FreezeSeed(bool frozen)
        {
            Frozen = frozen;
            OnCoreSeedChanged?.Invoke();
            if (NeonCoreClient.Instance != null && NeonCoreClient.Instance.IsOnline)
                NeonCoreClient.Instance.FreezeMetaSeed(frozen);
        }

        // ------------------------------------------------------------------
        // Stosowanie genomu i synchronizacja z rdzeniem
        // ------------------------------------------------------------------

        /// <summary>Genom rdzenia steruje progami emergencji i budzetem entropii.</summary>
        public void ApplyGenomeToSystems()
        {
            var emergent = EmergentSystem.Instance;
            if (emergent == null) return;
            float entropyBudget = CoreGenome[4];
            emergent.chainThreshold = Mathf.Clamp(CoreGenome[0] - (entropyBudget - 0.5f) * 0.08f, 0.15f, 0.70f);
            emergent.chainSustain = CoreGenome[1];
            emergent.chainDecayPerTick = CoreGenome[2];
            emergent.maxNewChainsPerEvaluation = Mathf.RoundToInt(CoreGenome[3]);
        }

        public void SyncWithCore()
        {
            NeonCoreClient.Instance?.FetchMetaSeeds();
        }

        private void OnCoreSeedsResponse(MetaSeedSeedsResponse resp)
        {
            if (resp == null || !resp.ok || resp.core == null) return;
            // Online: rdzen NEON-a jest zrodlem prawdy dla seeda.
            CoreGeneration = resp.core.generation;
            CoreGenome = GenomeFromDto(resp.core.genome);
            CoreFitness = resp.core.fitness;
            Frozen = resp.frozen;
            EvolutionCount = resp.evolution_count;
            FromCore = true;
            _population.Clear();
            if (resp.population != null)
            {
                foreach (var dto in resp.population)
                {
                    _population.Add(new MetaSeedCandidate
                    {
                        id = dto.id,
                        origin = dto.origin,
                        status = dto.status,
                        simulatedFitness = dto.simulated_fitness,
                        sciVerdict = dto.sci != null ? dto.sci.verdict : "",
                        mutationsSummary = dto.genome_hash
                    });
                }
            }
            ApplyGenomeToSystems();
            OnCoreSeedChanged?.Invoke();
        }

        public static float[] GenomeFromDto(MetaSeedGenomeDto dto)
        {
            if (dto == null) return DefaultGenome();
            return NormalizeGenome(new[]
            {
                dto.emergent_chain_threshold, dto.emergent_chain_sustain, dto.emergent_chain_decay,
                dto.emergent_max_new_chains, dto.entropy_budget, dto.entropy_target,
                dto.mutation_scale_gentle, dto.mutation_scale_balanced, dto.mutation_scale_bold,
                dto.leader_brake, dto.niche_guard_bonus, dto.seismic_caution,
                dto.story_adaptivity, dto.evolution_boldness, dto.reputation_trust,
                dto.sci_confidence_threshold, dto.qbrain_projection_horizon, dto.qbrain_risk_threshold
            });
        }

        // ------------------------------------------------------------------
        // Panel admina i zapis
        // ------------------------------------------------------------------

        public string AdminText()
        {
            float fitness = WorldFitness(CoreGenome, out float diversity, out float stability,
                out float activity, out float entropyBalance);
            var sb = new StringBuilder();
            sb.AppendLine("METASeedy — rdzenny seed NEON-a i świata: " + CoreId
                + (Frozen ? " (ewolucja ZAMROŻONA)" : " (ewolucja autonomiczna)")
                + (FromCore ? " [rdzeń NEON-a]" : " [lokalny]"));
            sb.AppendLine("Fitness świata: " + fitness.ToString("0.000")
                + " (różnorodność " + diversity.ToString("0.00")
                + ", stabilność " + stability.ToString("0.00")
                + ", aktywność " + activity.ToString("0.00")
                + ", równowaga entropii " + entropyBalance.ToString("0.00") + ")");
            sb.AppendLine("Genom: próg emergencji " + CoreGenome[0].ToString("0.00")
                + ", budżet entropii " + CoreGenome[4].ToString("0.00")
                + ", mutacje " + CoreGenome[6].ToString("0.00") + "/" + CoreGenome[7].ToString("0.00")
                + "/" + CoreGenome[8].ToString("0.00")
                + ", próg SCI " + CoreGenome[15].ToString("0.00")
                + ", horyzont Q-BRAIN " + CoreGenome[16].ToString("0"));
            sb.AppendLine("Populacja: " + _population.Count + " METASeedów, cykli ewolucji: "
                + EvolutionCount + ", historia generacji: " + _history.Count);
            foreach (var candidate in _population)
                sb.AppendLine("- " + candidate.id + " (" + candidate.origin + ", " + candidate.status
                    + "): fitness " + candidate.simulatedFitness.ToString("0.000")
                    + ", SCI " + candidate.sciVerdict);
            if (_learningLog.Count > 0)
                sb.AppendLine("Ostatnia korekta uczenia: " + _learningLog[_learningLog.Count - 1]);
            return sb.ToString();
        }

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.metaseedCoreGeneration = CoreGeneration;
            save.metaseedGenome = (float[])CoreGenome.Clone();
            save.metaseedFrozen = Frozen;
            save.metaseedEvolutionCount = EvolutionCount;
            save.metaseedHistoryGenerations = new int[_history.Count];
            save.metaseedHistoryGenomes = new float[_history.Count * GeneCount];
            for (int i = 0; i < _history.Count; i++)
            {
                save.metaseedHistoryGenerations[i] = _history[i].generation;
                var genome = NormalizeGenome(_history[i].genome);
                for (int g = 0; g < GeneCount; g++)
                    save.metaseedHistoryGenomes[i * GeneCount + g] = genome[g];
            }
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            _history.Clear();
            _population.Clear();
            if (save == null) return;
            CoreGeneration = save.metaseedCoreGeneration;
            CoreGenome = NormalizeGenome(save.metaseedGenome);
            Frozen = save.metaseedFrozen;
            EvolutionCount = save.metaseedEvolutionCount;
            if (save.metaseedHistoryGenerations != null && save.metaseedHistoryGenomes != null)
            {
                for (int i = 0; i < save.metaseedHistoryGenerations.Length; i++)
                {
                    var genome = new float[GeneCount];
                    for (int g = 0; g < GeneCount; g++)
                    {
                        int index = i * GeneCount + g;
                        genome[g] = index < save.metaseedHistoryGenomes.Length
                            ? save.metaseedHistoryGenomes[index] : GeneDefaults[g];
                    }
                    _history.Add(new MetaSeedCoreSnapshot
                    {
                        generation = save.metaseedHistoryGenerations[i],
                        genome = NormalizeGenome(genome),
                        origin = "CORE-G" + save.metaseedHistoryGenerations[i]
                    });
                }
            }
            ApplyGenomeToSystems();
            CoreFitness = WorldFitness(CoreGenome, out _, out _, out _, out _);
            OnCoreSeedChanged?.Invoke();
        }
    }
}
