// Last Neon — NEON core HTTP client + defensive bridge to Core/Player/World track.
// NEON is the world god: a local HTTP server at http://127.0.0.1:8777.
// All calls are fire-and-forget coroutines with an offline fallback: when the
// server is unreachable the game keeps running on local state and retries later.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using System.Text;
using UnityEngine;
using UnityEngine.Networking;

namespace LastNeon.NEON
{
    // ---------------------------------------------------------------- DTOs
    [Serializable]
    public class DeedRequest
    {
        public string player = "Marcus";
        public string deedType = "Neutral";   // DeedType name from LastNeon.Core.GameTypes
        public string region = "BielskoBiala";
        public float severity = 1f;
        public string description = "";
        public long timestampUnix;
    }

    [Serializable]
    public class DeedResponse
    {
        public bool ok;
        public string fatePath = "Neutral";   // Clean / Neutral / Guilty
        public float guilt;
        public string neonReaction = "";
        public string questHint = "";
    }

    [Serializable]
    public class WorldStateResponse
    {
        public bool ok;
        public float timeOfDay;               // 0..24
        public string weather = "Clear";
        public string season = "Spring";
        public int generation;
        public float globalGuilt;
        public string activeEvent = "";
    }

    [Serializable]
    public class EvolveRequest
    {
        public string species = "NeonWolf";
        public int generations = 1;
    }

    [Serializable]
    public class EvolveResponse
    {
        public bool ok;
        public string species = "";
        public int generation;
        public float fitness;
        public string mutation = "";
        public string selfCritique = "";
    }

    [Serializable]
    public class EarthquakeRequest
    {
        public string region = "Krakow";
        public float magnitude = 5f;
        public bool adminTriggered;
    }

    [Serializable]
    public class EarthquakeResponse
    {
        public bool ok;
        public string region = "";
        public float magnitude;
        public bool blockedByQpyField;        // BielskoBiala / Wroclaw are protected
        public string warning = "";
    }

    [Serializable]
    public class QBrainTimelineEntry
    {
        public string label = "";
        public float timeOffsetDays;
        public string eventText = "";
        public float probability;
    }

    [Serializable]
    public class QBrainTimelineResponse
    {
        public bool ok;
        public QBrainTimelineEntry[] entries = Array.Empty<QBrainTimelineEntry>();
    }

    [Serializable]
    public class QBrainProjectRequest
    {
        public string subject = "NeonWolf";
        public int generationsAhead = 5;
        public string variant = "baseline";
    }

    [Serializable]
    public class QBrainProjectResponse
    {
        public bool ok;
        public string subject = "";
        public string projection = "";
        public float confidence;
    }

    [Serializable]
    public class QBrainForecastResponse
    {
        public bool ok;
        public string seismicRiskRegion = "";
        public float seismicRisk;
        public string migrationSpecies = "";
        public string migrationDirection = "";
        public string summary = "";
    }

    [Serializable]
    public class QpyNode
    {
        public string id = "";
        public string region = "";
        public string kind = "Ward";          // Ward / Amplifier / Sensor / Anchor
        public float x;
        public float y;
        public float z;
        public float radius = 50f;
        public float strength = 1f;
    }

    [Serializable]
    public class QpyProgramResponse
    {
        public bool ok;
        public QpyNode[] nodes = Array.Empty<QpyNode>();
        public string[] edges = Array.Empty<string>();   // "nodeA->nodeB"
        public string summary = "";
    }

    [Serializable]
    public class QpyEvaluateRequest
    {
        public string region = "BielskoBiala";
        public string effect = "SeismicShield";
    }

    [Serializable]
    public class QpyEvaluateResponse
    {
        public bool ok;
        public string region = "";
        public float fieldStrength;
        public bool shieldActive;
        public string verdict = "";
    }

    [Serializable]
    public class SciClaim
    {
        public string id = "";
        public string claim = "";
        public float confidence;
        public string status = "Unverified";  // Unverified / Verified / Corrected / Refuted
        public string evidence = "";
        public string correction = "";
    }

    [Serializable]
    public class SciClaimsResponse
    {
        public bool ok;
        public SciClaim[] claims = Array.Empty<SciClaim>();
    }

    [Serializable]
    public class SciErrorEntry
    {
        public string claimId = "";
        public string error = "";
        public string fix = "";
        public long timestampUnix;
    }

    [Serializable]
    public class SciErrorsResponse
    {
        public bool ok;
        public SciErrorEntry[] errors = Array.Empty<SciErrorEntry>();
        public string selfCritiqueSentence = "";
    }

    [Serializable]
    public class MetaSeedLayer
    {
        public string name = "";              // Perception/Memory/Learning/Reasoning/Planning/WorldModel/Reflection
        public float activity;
        public string lastOutput = "";
    }

    [Serializable]
    public class MetaSeedStateResponse
    {
        public bool ok;
        public MetaSeedLayer[] layers = Array.Empty<MetaSeedLayer>();
        public int cycleCount;
        public string currentFocus = "";
    }

    [Serializable]
    public class ResponsibilityDecision
    {
        public string id = "";
        public string decision = "";
        public string premises = "";
        public string expectedEffect = "";
        public string actualEffect = "";
        public string error = "";
        public string hash = "";
    }

    [Serializable]
    public class ResponsibilityDecisionsResponse
    {
        public bool ok;
        public ResponsibilityDecision[] decisions = Array.Empty<ResponsibilityDecision>();
    }

    [Serializable]
    public class ResponsibilityAuditResponse
    {
        public bool ok;
        public bool chainIntact;
        public int tamperedEntries;
        public string verdict = "";
    }

    [Serializable]
    public class ReputationResponse
    {
        public bool ok;
        public string player = "";
        public float reputation;              // -100..100 as NPCs believe it
        public float trueFateScore;           // NEON knows the truth
        public string fatePath = "Neutral";
    }

    [Serializable]
    public class WitnessRequest
    {
        public string player = "Marcus";
        public string witnessId = "";
        public string deedType = "Neutral";
        public string region = "BielskoBiala";
        public float observedSeverity = 1f;
        public bool directSight = true;
    }

    [Serializable]
    public class WitnessResponse
    {
        public bool ok;
        public float newReputation;
        public string rumourStarted = "";
    }

    [Serializable]
    public class AdminMessage
    {
        public string from = "NEON";
        public string text = "";
        public long timestampUnix;
    }

    [Serializable]
    public class AdminMessagesResponse
    {
        public bool ok;
        public AdminMessage[] messages = Array.Empty<AdminMessage>();
    }

    [Serializable]
    public class EmergentScopeDto
    {
        public string region = "";
        public bool global;
    }

    [Serializable]
    public class EmergentChainDto
    {
        public string id = "";
        public string rule_id = "";
        public string name_pl = "";
        public EmergentScopeDto scope = new EmergentScopeDto();
        public float intensity;
        public string narrative = "";
        public string decision_id = "";
        public string sci_claim_id = "";
    }

    [Serializable]
    public class EmergentResponse
    {
        public bool ok;
        public string model = "";
        public int generation;
        public EmergentChainDto[] active_chains = Array.Empty<EmergentChainDto>();
        public EmergentChainDto[] new_chains = Array.Empty<EmergentChainDto>();
        public string[] decisions_registered = Array.Empty<string>();
    }

    [Serializable]
    public class EmergentEvaluateRequest
    {
        public bool apply_effects = true;
        public bool register = true;
    }

    // --- METASeedy: rdzenny seed NEON-a i swiata (metaseed_seeds.py) ---
    [Serializable]
    public class MetaSeedGenomeDto
    {
        public float emergent_chain_threshold = 0.35f;
        public float emergent_chain_sustain = 0.22f;
        public float emergent_chain_decay = 0.82f;
        public int emergent_max_new_chains = 8;
        public float entropy_budget = 0.5f;
        public float entropy_target = 0.5f;
        public float mutation_scale_gentle = 0.04f;
        public float mutation_scale_balanced = 0.09f;
        public float mutation_scale_bold = 0.18f;
        public float leader_brake = 0.45f;
        public float niche_guard_bonus = 0.015f;
        public float seismic_caution = 0.5f;
        public float story_adaptivity = 0.5f;
        public float evolution_boldness = 0.5f;
        public float reputation_trust = 0.5f;
        public float sci_confidence_threshold = 0.6f;
        public int qbrain_projection_horizon = 5;
        public float qbrain_risk_threshold = 0.7f;
    }

    [Serializable]
    public class MetaSeedFitnessDto
    {
        public float total;
        public float diversity;
        public float stability;
        public float prediction_accuracy;
        public float player_activity;
        public float entropy_balance;
        public float entropy;
    }

    [Serializable]
    public class MetaSeedCoreDto
    {
        public string id = "CORE-G0";
        public int generation;
        public MetaSeedGenomeDto genome = new MetaSeedGenomeDto();
        public string genome_hash = "";
        public float fitness;
        public string parent_id = "";
        public string origin = "initial";
        public string decision_id = "";
    }

    [Serializable]
    public class MetaSeedSciDto
    {
        public string verdict = "";
        public string status = "";
        public string claim_id = "";
        public float confidence;
        public string summary = "";
    }

    [Serializable]
    public class MetaSeedCandidateDto
    {
        public string id = "";
        public string origin = "";
        public string status = "";
        public float simulated_fitness;
        public string genome_hash = "";
        public MetaSeedSciDto sci = new MetaSeedSciDto();
    }

    [Serializable]
    public class MetaSeedSelectionDto
    {
        public string winner_id = "";
        public string new_core_id = "";
        public int new_core_generation;
        public string previous_core_id = "";
        public float core_fitness_before;
        public float simulated_fitness;
        public string decision_id = "";
        public string reason = "";
    }

    [Serializable]
    public class MetaSeedSeedsResponse
    {
        public bool ok;
        public string model = "";
        public string version = "";
        public int generation;
        public bool frozen;
        public MetaSeedCoreDto core = new MetaSeedCoreDto();
        public MetaSeedCandidateDto[] population = Array.Empty<MetaSeedCandidateDto>();
        public int[] history_generations = Array.Empty<int>();
        public int evolution_count;
        public MetaSeedSelectionDto selection = new MetaSeedSelectionDto();
        public string decision_id = "";
        public string error = "";
    }

    [Serializable]
    public class MetaSeedEvolveRequest
    {
        public int population_size = 6;
        public bool force;
        public int generations = 5;
    }

    [Serializable]
    public class MetaSeedRollbackRequest
    {
        public int generation = -1; // -1 = poprzednia generacja rdzenia
    }

    [Serializable]
    public class MetaSeedFreezeRequest
    {
        public bool frozen = true;
    }

    [Serializable]
    public class AdminMessageRequest
    {
        public string from = "Marcus";
        public string text = "";
    }

    // ------------------------------------------------------------ client
    /// <summary>
    /// HTTP client for the NEON core server. Singleton MonoBehaviour.
    /// Offline fallback: failed calls raise OnOfflineFallback and return a
    /// locally synthesised response so gameplay never blocks on the network.
    /// </summary>
    public class NeonCoreClient : MonoBehaviour
    {
        public static NeonCoreClient Instance { get; private set; }

        [Header("NEON core server")]
        public string baseUrl = "http://127.0.0.1:8777";
        public float requestTimeoutSeconds = 4f;
        public float worldStatePollSeconds = 15f;
        public string playerName = "Marcus";

        public bool IsOnline { get; private set; }
        public WorldStateResponse LastWorldState { get; private set; }
        public ReputationResponse LastReputation { get; private set; }
        public EmergentResponse LastEmergent { get; private set; }
        public MetaSeedSeedsResponse LastMetaSeeds { get; private set; }

        public event Action<DeedResponse> OnDeedJudged;
        public event Action<WorldStateResponse> OnWorldState;
        public event Action<EvolveResponse> OnEvolved;
        public event Action<EarthquakeResponse> OnEarthquake;
        public event Action<QBrainForecastResponse> OnForecast;
        public event Action<QpyProgramResponse> OnQpyProgram;
        public event Action<ReputationResponse> OnReputation;
        public event Action<EmergentResponse> OnEmergent;
        public event Action<MetaSeedSeedsResponse> OnMetaSeeds;
        public event Action<string> OnOfflineFallback;   // endpoint that fell back
        public event Action<bool> OnConnectionChanged;

        private readonly Queue<Action> _pendingRetries = new Queue<Action>();

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
        }

        private void Start()
        {
            StartCoroutine(PollWorldState());
        }

        private IEnumerator PollWorldState()
        {
            while (true)
            {
                FetchWorldState();
                yield return new WaitForSeconds(worldStatePollSeconds);
            }
        }

        private void SetOnline(bool online)
        {
            if (IsOnline == online) return;
            IsOnline = online;
            OnConnectionChanged?.Invoke(online);
            if (online) FlushRetries();
        }

        private void FlushRetries()
        {
            while (_pendingRetries.Count > 0) _pendingRetries.Dequeue()?.Invoke();
        }

        // ------------------------------------------------ generic transport
        private IEnumerator GetJson<T>(string path, Action<T> onOk, Func<T> offlineFallback) where T : class
        {
            using (var req = UnityWebRequest.Get(baseUrl + path))
            {
                req.timeout = Mathf.CeilToInt(requestTimeoutSeconds);
                yield return req.SendWebRequest();
                if (req.result == UnityWebRequest.Result.Success)
                {
                    SetOnline(true);
                    T parsed = SafeParse<T>(req.downloadHandler.text);
                    if (parsed != null) { onOk?.Invoke(parsed); yield break; }
                }
                SetOnline(false);
                OnOfflineFallback?.Invoke(path);
                if (offlineFallback != null) onOk?.Invoke(offlineFallback());
            }
        }

        private IEnumerator PostJson<TReq, TRes>(string path, TReq body, Action<TRes> onOk, Func<TRes> offlineFallback)
            where TRes : class
        {
            string json = JsonUtility.ToJson(body);
            using (var req = new UnityWebRequest(baseUrl + path, UnityWebRequest.kHttpVerbPOST))
            {
                req.uploadHandler = new UploadHandlerRaw(Encoding.UTF8.GetBytes(json));
                req.downloadHandler = new DownloadHandlerBuffer();
                req.SetRequestHeader("Content-Type", "application/json");
                req.timeout = Mathf.CeilToInt(requestTimeoutSeconds);
                yield return req.SendWebRequest();
                if (req.result == UnityWebRequest.Result.Success)
                {
                    SetOnline(true);
                    TRes parsed = SafeParse<TRes>(req.downloadHandler.text);
                    if (parsed != null) { onOk?.Invoke(parsed); yield break; }
                }
                SetOnline(false);
                OnOfflineFallback?.Invoke(path);
                _pendingRetries.Enqueue(() => StartCoroutine(PostJson(path, body, onOk, offlineFallback)));
                if (offlineFallback != null) onOk?.Invoke(offlineFallback());
            }
        }

        private static T SafeParse<T>(string text) where T : class
        {
            if (string.IsNullOrEmpty(text)) return null;
            try { return JsonUtility.FromJson<T>(text); }
            catch (Exception e) { Debug.LogWarning("[NEON] JSON parse failed: " + e.Message); return null; }
        }

        private static long NowUnix() => DateTimeOffset.UtcNow.ToUnixTimeSeconds();

        // ------------------------------------------------ endpoints
        public void ReportDeed(string deedType, string region, float severity, string description = "")
        {
            var body = new DeedRequest
            {
                player = playerName,
                deedType = deedType,
                region = region,
                severity = severity,
                description = description,
                timestampUnix = NowUnix()
            };
            StartCoroutine(PostJson<DeedRequest, DeedResponse>("/deed", body,
                r => OnDeedJudged?.Invoke(r),
                () => new DeedResponse { ok = false, fatePath = CoreBridge.GetFatePathName(), neonReaction = "NEON milczy (offline). Los zapisany lokalnie." }));
        }

        public void FetchWorldState()
        {
            StartCoroutine(GetJson<WorldStateResponse>("/world-state",
                r => { LastWorldState = r; OnWorldState?.Invoke(r); },
                () => new WorldStateResponse { ok = false, timeOfDay = CoreBridge.GetTimeOfDay(), weather = CoreBridge.GetWeatherName() }));
        }

        public void RequestEvolve(string species, int generations = 1, Action<EvolveResponse> cb = null)
        {
            StartCoroutine(PostJson<EvolveRequest, EvolveResponse>("/evolve",
                new EvolveRequest { species = species, generations = generations },
                r => { OnEvolved?.Invoke(r); cb?.Invoke(r); },
                () => new EvolveResponse { ok = false, species = species, mutation = "Brak połączenia — ewolucja odroczona." }));
        }

        public void RequestEarthquake(string region, float magnitude, bool adminTriggered = false, Action<EarthquakeResponse> cb = null)
        {
            StartCoroutine(PostJson<EarthquakeRequest, EarthquakeResponse>("/earthquake",
                new EarthquakeRequest { region = region, magnitude = magnitude, adminTriggered = adminTriggered },
                r => { OnEarthquake?.Invoke(r); cb?.Invoke(r); },
                () => new EarthquakeResponse
                {
                    ok = false,
                    region = region,
                    magnitude = magnitude,
                    blockedByQpyField = CoreBridge.IsRegionSeismicallySafe(region),
                    warning = "NEON offline — sejsmika lokalna."
                }));
        }

        public void FetchQBrainTimeline(Action<QBrainTimelineResponse> cb)
        {
            StartCoroutine(GetJson<QBrainTimelineResponse>("/qbrain/timeline", cb,
                () => new QBrainTimelineResponse { ok = false }));
        }

        public void ProjectQBrain(string subject, int generationsAhead, string variant, Action<QBrainProjectResponse> cb)
        {
            StartCoroutine(PostJson<QBrainProjectRequest, QBrainProjectResponse>("/qbrain/project",
                new QBrainProjectRequest { subject = subject, generationsAhead = generationsAhead, variant = variant },
                cb,
                () => new QBrainProjectResponse { ok = false, subject = subject, projection = "Q-BRAIN offline." }));
        }

        public void FetchQBrainForecast(Action<QBrainForecastResponse> cb = null)
        {
            StartCoroutine(GetJson<QBrainForecastResponse>("/qbrain/forecast",
                r => { OnForecast?.Invoke(r); cb?.Invoke(r); },
                () => new QBrainForecastResponse { ok = false, summary = "Prognoza niedostępna offline." }));
        }

        public void FetchQpyProgram(Action<QpyProgramResponse> cb = null)
        {
            StartCoroutine(GetJson<QpyProgramResponse>("/qpy/program",
                r => { OnQpyProgram?.Invoke(r); cb?.Invoke(r); },
                () => new QpyProgramResponse { ok = false, summary = "Program QPY niedostępny offline." }));
        }

        public void EvaluateQpy(string region, string effect, Action<QpyEvaluateResponse> cb)
        {
            StartCoroutine(PostJson<QpyEvaluateRequest, QpyEvaluateResponse>("/qpy/evaluate",
                new QpyEvaluateRequest { region = region, effect = effect }, cb,
                () => new QpyEvaluateResponse
                {
                    ok = false,
                    region = region,
                    shieldActive = CoreBridge.IsRegionSeismicallySafe(region),
                    fieldStrength = CoreBridge.IsRegionSeismicallySafe(region) ? 1f : 0f,
                    verdict = "Ocena lokalna (offline)."
                }));
        }

        public void FetchSciClaims(Action<SciClaimsResponse> cb)
        {
            StartCoroutine(GetJson<SciClaimsResponse>("/sci/claims", cb,
                () => new SciClaimsResponse { ok = false }));
        }

        public void FetchSciErrors(Action<SciErrorsResponse> cb)
        {
            StartCoroutine(GetJson<SciErrorsResponse>("/sci/errors", cb,
                () => new SciErrorsResponse { ok = false, selfCritiqueSentence = "SCI offline — brak samokrytyki." }));
        }

        public void FetchMetaSeedState(Action<MetaSeedStateResponse> cb)
        {
            StartCoroutine(GetJson<MetaSeedStateResponse>("/metaseed/state", cb,
                () => new MetaSeedStateResponse { ok = false, currentFocus = "offline" }));
        }

        public void RunMetaSeedCycle(Action<MetaSeedStateResponse> cb)
        {
            StartCoroutine(PostJson<AdminMessageRequest, MetaSeedStateResponse>("/metaseed/cycle",
                new AdminMessageRequest { from = playerName, text = "cycle" }, cb,
                () => new MetaSeedStateResponse { ok = false, currentFocus = "offline" }));
        }

        public void FetchResponsibilityDecisions(Action<ResponsibilityDecisionsResponse> cb)
        {
            StartCoroutine(GetJson<ResponsibilityDecisionsResponse>("/responsibility/decisions", cb,
                () => new ResponsibilityDecisionsResponse { ok = false }));
        }

        public void FetchResponsibilityAudit(Action<ResponsibilityAuditResponse> cb)
        {
            StartCoroutine(GetJson<ResponsibilityAuditResponse>("/responsibility/audit", cb,
                () => new ResponsibilityAuditResponse { ok = false, verdict = "Audyt niedostępny offline." }));
        }

        public void FetchReputation(string player = null, Action<ReputationResponse> cb = null)
        {
            string p = string.IsNullOrEmpty(player) ? playerName : player;
            StartCoroutine(GetJson<ReputationResponse>("/reputation?player=" + UnityWebRequest.EscapeURL(p),
                r => { LastReputation = r; OnReputation?.Invoke(r); cb?.Invoke(r); },
                () => new ReputationResponse { ok = false, player = p, fatePath = CoreBridge.GetFatePathName() }));
        }

        public void ReportWitness(string witnessId, string deedType, string region, float severity, bool directSight, Action<WitnessResponse> cb = null)
        {
            StartCoroutine(PostJson<WitnessRequest, WitnessResponse>("/witness",
                new WitnessRequest
                {
                    player = playerName,
                    witnessId = witnessId,
                    deedType = deedType,
                    region = region,
                    observedSeverity = severity,
                    directSight = directSight
                }, cb,
                () => new WitnessResponse { ok = false, rumourStarted = "Plotka lokalna (offline)." }));
        }

        /// <summary>Emergencja: pobiera aktywne lancuchy interakcji systemow z rdzenia.</summary>
        public void FetchEmergent(Action<EmergentResponse> cb = null)
        {
            StartCoroutine(GetJson<EmergentResponse>("/emergent",
                r => { LastEmergent = r; OnEmergent?.Invoke(r); cb?.Invoke(r); },
                () => new EmergentResponse { ok = false, model = "Emergencja NEON-a (offline)" }));
        }

        /// <summary>Emergencja: prosi rdzen o ewaluacje lancuchow (ksiega decyzji + SCI po stronie rdzenia).</summary>
        public void ReportEmergentEvaluation(Action<EmergentResponse> cb = null)
        {
            StartCoroutine(PostJson<EmergentEvaluateRequest, EmergentResponse>("/emergent/evaluate",
                new EmergentEvaluateRequest(),
                r => { LastEmergent = r; OnEmergent?.Invoke(r); cb?.Invoke(r); },
                () => new EmergentResponse { ok = false, model = "Emergencja NEON-a (offline)" }));
        }

        /// <summary>METASeedy: pobiera rdzenny seed i populacje seedow potomnych z rdzenia.</summary>
        public void FetchMetaSeeds(Action<MetaSeedSeedsResponse> cb = null)
        {
            StartCoroutine(GetJson<MetaSeedSeedsResponse>("/metaseed/seeds",
                r => { LastMetaSeeds = r; OnMetaSeeds?.Invoke(r); cb?.Invoke(r); },
                () => new MetaSeedSeedsResponse { ok = false, model = "METASeedy (offline)" }));
        }

        /// <summary>METASeedy: wymusza cykl ewolucji seeda (mutacja + symulacja + SCI + selekcja).</summary>
        public void EvolveMetaSeeds(bool force = true, int populationSize = 6, Action<MetaSeedSeedsResponse> cb = null)
        {
            StartCoroutine(PostJson<MetaSeedEvolveRequest, MetaSeedSeedsResponse>("/metaseed/seeds/evolve",
                new MetaSeedEvolveRequest { population_size = populationSize, force = force },
                r => { LastMetaSeeds = r; OnMetaSeeds?.Invoke(r); cb?.Invoke(r); },
                () => new MetaSeedSeedsResponse { ok = false, model = "METASeedy (offline)" }));
        }

        /// <summary>METASeedy: cofa rdzenny seed do poprzedniej (lub wskazanej) generacji.</summary>
        public void RollbackMetaSeed(int generation = -1, Action<MetaSeedSeedsResponse> cb = null)
        {
            StartCoroutine(PostJson<MetaSeedRollbackRequest, MetaSeedSeedsResponse>("/metaseed/seeds/rollback",
                new MetaSeedRollbackRequest { generation = generation },
                r => { LastMetaSeeds = r; OnMetaSeeds?.Invoke(r); cb?.Invoke(r); },
                () => new MetaSeedSeedsResponse { ok = false, model = "METASeedy (offline)" }));
        }

        /// <summary>METASeedy: zamraza lub odmraza autonomiczna ewolucje seeda.</summary>
        public void FreezeMetaSeed(bool frozen, Action<MetaSeedSeedsResponse> cb = null)
        {
            StartCoroutine(PostJson<MetaSeedFreezeRequest, MetaSeedSeedsResponse>("/metaseed/seeds/freeze",
                new MetaSeedFreezeRequest { frozen = frozen },
                r => { LastMetaSeeds = r; OnMetaSeeds?.Invoke(r); cb?.Invoke(r); },
                () => new MetaSeedSeedsResponse { ok = false, model = "METASeedy (offline)" }));
        }

        public void FetchAdminMessages(Action<AdminMessagesResponse> cb)
        {
            StartCoroutine(GetJson<AdminMessagesResponse>("/admin/messages", cb,
                () => new AdminMessagesResponse { ok = false }));
        }

        public void SendAdminMessage(string text, Action<AdminMessagesResponse> cb = null)
        {
            StartCoroutine(PostJson<AdminMessageRequest, AdminMessagesResponse>("/admin/messages",
                new AdminMessageRequest { from = playerName, text = text }, cb,
                () => new AdminMessagesResponse { ok = false }));
        }
    }

    // ------------------------------------------------------------ bridge
    /// <summary>
    /// Defensive bridge to the Core/Player/World track (LastNeon.Core,
    /// LastNeon.Player, LastNeon.World). Types are resolved by name and
    /// members by reflection with null-checks, so this track compiles and
    /// runs even if the other track's exact API surface differs. Expected
    /// types: GameTypes (PlayerClass, CameraMode, ResourceType, FatePath,
    /// DeedType, RegionId), PlayerController, SurvivalStats, Progression,
    /// FateSystem, Inventory, WorldMap, SeismicSystem, WeatherSystem.
    /// </summary>
    public static class CoreBridge
    {
        private static readonly Dictionary<string, Type> TypeCache = new Dictionary<string, Type>();
        private static GameObject _player;

        public static Type FindType(string simpleName)
        {
            if (TypeCache.TryGetValue(simpleName, out var cached)) return cached;
            Type found = null;
            foreach (var asm in AppDomain.CurrentDomain.GetAssemblies())
            {
                try
                {
                    foreach (var t in asm.GetTypes())
                    {
                        if (t.Name == simpleName && t.Namespace != null && t.Namespace.StartsWith("LastNeon"))
                        { found = t; break; }
                    }
                }
                catch { /* ignore partially loadable assemblies */ }
                if (found != null) break;
            }
            TypeCache[simpleName] = found;
            return found;
        }

        public static Component GetCoreComponent(GameObject go, string typeName)
        {
            if (go == null) return null;
            var t = FindType(typeName);
            return t == null ? null : go.GetComponent(t);
        }

        public static GameObject Player
        {
            get
            {
                if (_player != null) return _player;
                var pcType = FindType("PlayerController");
                if (pcType != null)
                {
                    var found = UnityEngine.Object.FindObjectOfType(pcType) as Component;
                    if (found != null) _player = found.gameObject;
                }
                if (_player == null) _player = GameObject.FindGameObjectWithTag("Player");
                return _player;
            }
        }

        public static Transform PlayerTransform => Player != null ? Player.transform : null;

        private static object GetMember(object target, params string[] names)
        {
            if (target == null) return null;
            var t = target.GetType();
            foreach (var n in names)
            {
                var p = t.GetProperty(n, BindingFlags.Public | BindingFlags.Instance);
                if (p != null) { try { return p.GetValue(target); } catch { } }
                var f = t.GetField(n, BindingFlags.Public | BindingFlags.Instance);
                if (f != null) { try { return f.GetValue(target); } catch { } }
            }
            return null;
        }

        private static bool CallMethod(object target, string name, params object[] args)
        {
            if (target == null) return false;
            var t = target.GetType();
            foreach (var m in t.GetMethods(BindingFlags.Public | BindingFlags.Instance))
            {
                if (m.Name != name) continue;
                var ps = m.GetParameters();
                if (ps.Length != args.Length) continue;
                try
                {
                    var converted = new object[args.Length];
                    for (int i = 0; i < args.Length; i++)
                        converted[i] = ConvertArg(args[i], ps[i].ParameterType);
                    m.Invoke(target, converted);
                    return true;
                }
                catch { /* try next overload */ }
            }
            return false;
        }

        private static object ConvertArg(object arg, Type targetType)
        {
            if (arg == null) return null;
            if (targetType.IsInstanceOfType(arg)) return arg;
            if (targetType.IsEnum)
            {
                try { return Enum.Parse(targetType, arg.ToString(), true); }
                catch { return Enum.ToObject(targetType, 0); }
            }
            try { return Convert.ChangeType(arg, targetType); }
            catch { return arg; }
        }

        private static float ToFloat(object v, float fallback)
        {
            if (v == null) return fallback;
            try { return Convert.ToSingle(v); } catch { return fallback; }
        }

        // ---- survival / progression ----
        private static Component Survival => GetCoreComponent(Player, "SurvivalStats");
        private static Component ProgressionComp => GetCoreComponent(Player, "Progression");
        private static Component Fate => GetCoreComponent(Player, "FateSystem");
        private static Component InventoryComp => GetCoreComponent(Player, "Inventory");

        public static float GetHealth() => ToFloat(GetMember(Survival, "Health", "CurrentHealth", "HP"), 100f);
        public static float GetMaxHealth() => ToFloat(GetMember(Survival, "MaxHealth", "MaxHP"), 100f);
        public static float GetHunger() => ToFloat(GetMember(Survival, "Hunger", "CurrentHunger", "Food"), 100f);
        public static float GetMaxHunger() => ToFloat(GetMember(Survival, "MaxHunger"), 100f);
        public static float GetEnergy() => ToFloat(GetMember(Survival, "Energy", "Stamina", "CurrentEnergy"), 100f);
        public static float GetMaxEnergy() => ToFloat(GetMember(Survival, "MaxEnergy", "MaxStamina"), 100f);
        public static float GetMana() => ToFloat(GetMember(Survival, "Mana", "CurrentMana"), 50f);
        public static float GetMaxMana() => ToFloat(GetMember(Survival, "MaxMana"), 50f);
        public static int GetLevel() => Mathf.RoundToInt(ToFloat(GetMember(ProgressionComp, "Level", "CurrentLevel"), 1f));
        public static float GetXp() => ToFloat(GetMember(ProgressionComp, "XP", "Experience", "CurrentXP"), 0f);
        public static float GetXpToNext() => ToFloat(GetMember(ProgressionComp, "XPToNextLevel", "XpToNext", "RequiredXP"), 100f);
        public static bool IsPlayerAdmin()
        {
            var v = GetMember(ProgressionComp, "IsAdmin", "Admin");
            if (v is bool b) return b;
            return PlayerPrefs.GetInt("LN_IsAdmin", 0) == 1;
        }

        public static void HealPlayer(float amount)
        {
            if (!CallMethod(Survival, "Heal", amount))
                CallMethod(Survival, "RestoreHealth", amount);
        }

        public static void DamagePlayer(float amount)
        {
            if (!CallMethod(Survival, "TakeDamage", amount))
                CallMethod(Survival, "Damage", amount);
        }

        public static void AddPlayerXp(int amount)
        {
            if (!CallMethod(ProgressionComp, "AddXP", amount))
                if (!CallMethod(ProgressionComp, "AddExperience", amount))
                    CallMethod(ProgressionComp, "GainXP", amount);
        }

        public static void AddPlayerMana(float amount)
        {
            if (!CallMethod(Survival, "RestoreMana", amount))
                CallMethod(Survival, "AddMana", amount);
        }

        /// <summary>Add a resource by ResourceType name (Food, Scrap, NeonShard, Rune...).</summary>
        public static void AddResource(string resourceName, int amount)
        {
            var inv = InventoryComp;
            if (inv == null) return;
            if (CallMethod(inv, "AddItem", resourceName, amount)) return;
            if (CallMethod(inv, "Add", resourceName, amount)) return;
            if (CallMethod(inv, "AddResource", resourceName, amount)) return;
            CallMethod(inv, "TryAdd", resourceName, amount);
        }

        public static int GetResourceCount(string resourceName)
        {
            var inv = InventoryComp;
            if (inv == null) return 0;
            var t = inv.GetType();
            foreach (var m in t.GetMethods(BindingFlags.Public | BindingFlags.Instance))
            {
                if ((m.Name == "GetCount" || m.Name == "CountOf" || m.Name == "GetAmount") && m.GetParameters().Length == 1)
                {
                    try { return Convert.ToInt32(m.Invoke(inv, new[] { ConvertArg(resourceName, m.GetParameters()[0].ParameterType) })); }
                    catch { }
                }
            }
            return 0;
        }

        public static bool SpendResource(string resourceName, int amount)
        {
            var inv = InventoryComp;
            if (inv == null) return false;
            if (GetResourceCount(resourceName) < amount) return false;
            if (CallMethod(inv, "RemoveItem", resourceName, amount)) return true;
            if (CallMethod(inv, "Remove", resourceName, amount)) return true;
            return CallMethod(inv, "Spend", resourceName, amount);
        }

        // ---- fate ----
        /// <summary>"Clean", "Neutral" or "Guilty" — from FateSystem if present.</summary>
        public static string GetFatePathName()
        {
            var v = GetMember(Fate, "Path", "CurrentPath", "FatePath", "CurrentFate");
            if (v != null)
            {
                string s = v.ToString();
                if (s.IndexOf("Clean", StringComparison.OrdinalIgnoreCase) >= 0) return "Clean";
                if (s.IndexOf("Guilt", StringComparison.OrdinalIgnoreCase) >= 0) return "Guilty";
                return "Neutral";
            }
            float guilt = ToFloat(GetMember(Fate, "Guilt", "GuiltScore"), 0f);
            if (guilt <= -20f) return "Clean";
            if (guilt >= 20f) return "Guilty";
            return "Neutral";
        }

        public static float GetFateScore()
        {
            // Positive = clean deeds dominate, negative = guilt. -100..100.
            float guilt = ToFloat(GetMember(Fate, "Guilt", "GuiltScore", "FateScore"), 0f);
            return Mathf.Clamp(-guilt, -100f, 100f);
        }

        public static void ReportDeedToFate(string deedTypeName, float severity)
        {
            if (!CallMethod(Fate, "RegisterDeed", deedTypeName, severity))
                CallMethod(Fate, "ApplyDeed", deedTypeName, severity);
        }

        // ---- world ----
        private static Component Weather => FindSceneComponent("WeatherSystem");
        private static Component WorldMapComp => FindSceneComponent("WorldMap");
        private static Component Seismic => FindSceneComponent("SeismicSystem");

        private static Component FindSceneComponent(string typeName)
        {
            var t = FindType(typeName);
            if (t == null) return null;
            return UnityEngine.Object.FindObjectOfType(t) as Component;
        }

        public static string GetWeatherName()
        {
            var v = GetMember(Weather, "CurrentWeather", "Weather", "State");
            return v != null ? v.ToString() : "Clear";
        }

        public static bool IsRaining()
        {
            string w = GetWeatherName();
            return w.IndexOf("Rain", StringComparison.OrdinalIgnoreCase) >= 0
                || w.IndexOf("Storm", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        public static float GetWeatherSeverity()
        {
            float v = ToFloat(GetMember(Weather, "Intensity", "Severity", "Strength"), -1f);
            if (v >= 0f) return Mathf.Clamp01(v);
            string w = GetWeatherName();
            if (w.IndexOf("Storm", StringComparison.OrdinalIgnoreCase) >= 0) return 1f;
            if (w.IndexOf("Rain", StringComparison.OrdinalIgnoreCase) >= 0) return 0.6f;
            if (w.IndexOf("Snow", StringComparison.OrdinalIgnoreCase) >= 0) return 0.5f;
            if (w.IndexOf("Frost", StringComparison.OrdinalIgnoreCase) >= 0) return 0.4f;
            return 0f;
        }

        public static bool IsWinter()
        {
            string s = GetMember(Weather, "Season", "CurrentSeason")?.ToString() ?? "";
            if (s.IndexOf("Winter", StringComparison.OrdinalIgnoreCase) >= 0) return true;
            return GetWeatherName().IndexOf("Snow", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        public static float GetTimeOfDay()
        {
            float v = ToFloat(GetMember(Weather, "TimeOfDay", "Hour"), -1f);
            if (v >= 0f) return v;
            if (NeonCoreClient.Instance != null && NeonCoreClient.Instance.LastWorldState != null)
                return NeonCoreClient.Instance.LastWorldState.timeOfDay;
            return 12f;
        }

        public static bool IsNight()
        {
            float h = GetTimeOfDay();
            return h < 6f || h >= 19f;
        }

        public static string GetCurrentRegionName()
        {
            var v = GetMember(WorldMapComp, "CurrentRegion", "PlayerRegion", "Region");
            if (v != null) return v.ToString();
            return PlayerPrefs.GetString("LN_Region", "BielskoBiala");
        }

        /// <summary>Seismic regions per design; BielskoBiala and Wroclaw are always safe.</summary>
        public static bool IsRegionSeismicallySafe(string region)
        {
            if (string.IsNullOrEmpty(region)) return true;
            return region.IndexOf("Bielsko", StringComparison.OrdinalIgnoreCase) >= 0
                || region.IndexOf("Wroclaw", StringComparison.OrdinalIgnoreCase) >= 0
                || region.IndexOf("Wrocław", StringComparison.OrdinalIgnoreCase) >= 0;
        }

        public static bool IsRegionSeismic(string region)
        {
            if (string.IsNullOrEmpty(region)) return false;
            string[] seismic = { "Krakow", "Kraków", "Warszawa", "Gdansk", "Gdańsk", "Katowice", "Rzeszow", "Rzeszów" };
            foreach (var s in seismic)
                if (region.IndexOf(s, StringComparison.OrdinalIgnoreCase) >= 0) return true;
            return false;
        }

        public static void TriggerLocalEarthquake(string region, float magnitude)
        {
            if (IsRegionSeismicallySafe(region)) return; // QPY fields block it, even for admin
            if (!CallMethod(Seismic, "TriggerEarthquake", region, magnitude))
                CallMethod(Seismic, "StartEarthquake", region, magnitude);
        }
    }
}
