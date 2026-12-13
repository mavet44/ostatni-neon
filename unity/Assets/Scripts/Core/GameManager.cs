// Last Neon - GameManager.cs
// Centralny menedzer gry: stan gry, spawn gracza, limit 30 FPS, laczenie systemow.
// Laczy sie z NEON-em przez INeonCoreClient (implementacja: LastNeon.NEON.NeonCoreClient,
// tworzona w osobnym torze i wykrywana w runtime, bez zaleznosci kompilacyjnej).
using System;
using UnityEngine;
using LastNeon.Player;
using LastNeon.World;

namespace LastNeon.Core
{
    public class GameManager : MonoBehaviour
    {
        public static GameManager Instance { get; private set; }

        [Header("Prefaby")]
        [Tooltip("Prefab gracza z PlayerController, SurvivalStats, Progression, FateSystem, Inventory, CameraRig.")]
        public GameObject playerPrefab;
        [Tooltip("Prefab towarzysza Echo (EchoCompanion). Opcjonalny.")]
        public GameObject echoPrefab;
        [Tooltip("Punkt spawnu w Bielsku-Bialej (region bezpieczny, start gry).")]
        public Transform spawnPoint;

        [Header("Systemy (opcjonalnie przypisane w Inspectorze)")]
        public PlayerAccountManager accountManager;
        public SaveSystem saveSystem;
        public WorldMap worldMap;
        public SeismicSystem seismicSystem;
        public WeatherSystem weatherSystem;
        public DayNightCycle dayNightCycle;

        [Header("NEON")]
        [Tooltip("Komponent NeonCoreClient (LastNeon.NEON) jako MonoBehaviour. Jesli pusty, GameManager szuka go w scenie.")]
        public MonoBehaviour neonClientBehaviour;

        public GameState State { get; private set; }
        public PlayerAccount CurrentAccount { get; private set; }
        public PlayerSaveData CurrentSave { get; private set; }
        public GameObject PlayerObject { get; private set; }

        /// <summary>Klient NEON-a albo null, gdy tor NEON nie jest jeszcze podpiety. Zawsze rob null-check.</summary>
        public INeonCoreClient NeonClient { get; private set; }

        public event Action<GameState> OnStateChanged;
        public event Action OnPlayerSpawned;
        public event Action OnNewDay;

        private float _autosaveTimer;
        private const float AutosaveIntervalSeconds = 60f;

        private void Awake()
        {
            if (Instance != null && Instance != this)
            {
                Destroy(gameObject);
                return;
            }
            Instance = this;
            DontDestroyOnLoad(gameObject);

            Application.targetFrameRate = WorldConstants.TargetFrameRate; // 30 FPS
            QualitySettings.vSyncCount = 0;

            if (accountManager == null) accountManager = GetComponentInChildren<PlayerAccountManager>(true);
            if (saveSystem == null) saveSystem = GetComponentInChildren<SaveSystem>(true);
            if (worldMap == null) worldMap = FindObjectOfType<WorldMap>();
            if (seismicSystem == null) seismicSystem = FindObjectOfType<SeismicSystem>();
            if (weatherSystem == null) weatherSystem = FindObjectOfType<WeatherSystem>();
            if (dayNightCycle == null) dayNightCycle = FindObjectOfType<DayNightCycle>();

            ResolveNeonClient();
            SetState(GameState.MainMenu);
        }

        private void Start()
        {
            if (dayNightCycle != null) dayNightCycle.OnNewDay += HandleNewDay;
            if (seismicSystem != null && worldMap != null) seismicSystem.Initialize(worldMap, this);
            EnsureWorldSystems();
            TryAutoStartFromPlayerPrefs();
        }

        /// <summary>Systemy swiata (karma, kontrakty, konsekwencje smierci) istnieja nawet bez prefabu w scenie.</summary>
        private void EnsureWorldSystems()
        {
            if (LastNeon.NEON.KarmaSystem.Instance == null)
                new GameObject("KarmaSystem").AddComponent<LastNeon.NEON.KarmaSystem>();
            if (LastNeon.NEON.EmergentSystem.Instance == null)
                new GameObject("EmergentSystem").AddComponent<LastNeon.NEON.EmergentSystem>();
            if (LastNeon.NPC.NpcDeathConsequences.Instance == null)
                new GameObject("NpcDeathConsequences").AddComponent<LastNeon.NPC.NpcDeathConsequences>();
            if (LastNeon.Quests.ContractSystem.Instance == null)
                new GameObject("ContractSystem").AddComponent<LastNeon.Quests.ContractSystem>();
        }

        /// <summary>
        /// Mostek z ekranem logowania UI (LastNeon.UI.LoginScreen): po EnterGame UI zapisuje
        /// LN_Username / LN_Class / LN_Region / LN_IsAdmin w PlayerPrefs i laduje scene gry.
        /// Tu zamieniamy to na sesje Core (konto + zapis + spawn), jesli sesja jeszcze nie trwa.
        /// </summary>
        public bool TryAutoStartFromPlayerPrefs()
        {
            if (CurrentAccount != null) return false;
            if (accountManager == null || saveSystem == null) return false;
            string username = PlayerPrefs.GetString("LN_Username", string.Empty);
            if (string.IsNullOrWhiteSpace(username)) return false;

            // Admin wylacznie z ukrytego logowania (AdminAccess); sama nazwa Marcus nie daje admina.
            bool isAdmin = AdminAccess.IsAdminSession;
            PlayerAccount account = accountManager.GetOrCreateExternalAccount(username, isAdmin);
            bool hadSave = saveSystem.HasSave(account.accountId);
            if (!StartSession(account)) return false;

            if (!hadSave)
            {
                ApplyStartingClassFromPrefs();
                ApplyStartingRegionFromPrefs();
                SaveProgress();
            }
            return true;
        }

        private void ApplyStartingClassFromPrefs()
        {
            if (PlayerObject == null) return;
            if (CurrentAccount != null && CurrentAccount.isAdmin) return; // Marcus: Runomanta-Lowca z SetupAsAdminMarcus
            Progression progression = PlayerObject.GetComponent<Progression>();
            if (progression == null || progression.PrimaryClass != PlayerClass.None) return;
            PlayerClass mapped;
            if (TryMapClassName(PlayerPrefs.GetString("LN_Class", string.Empty), out mapped))
                progression.ChoosePrimaryClass(mapped);
        }

        private static bool TryMapClassName(string name, out PlayerClass mapped)
        {
            mapped = PlayerClass.None;
            if (string.IsNullOrWhiteSpace(name)) return false;
            string n = name.Trim();
            if (Enum.TryParse<PlayerClass>(n, true, out mapped) && mapped != PlayerClass.None) return true;
            // Nazwy klas z ekranu logowania UI.
            if (n.Equals("Survivor", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Zlomiarz; return true; }
            if (n.Equals("Hunter", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Lowca; return true; }
            if (n.Equals("Engineer", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Technik; return true; }
            if (n.Equals("Technomancer", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Technik; return true; }
            if (n.Equals("Medic", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Medyk; return true; }
            if (n.Equals("RuneMage", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Runomanta; return true; }
            if (n.Equals("Warrior", StringComparison.OrdinalIgnoreCase)) { mapped = PlayerClass.Wojownik; return true; }
            return false;
        }

        private void ApplyStartingRegionFromPrefs()
        {
            if (PlayerObject == null || worldMap == null || CurrentSave == null) return;
            RegionId region;
            if (!SeismicSystem.TryParseRegion(PlayerPrefs.GetString("LN_Region", string.Empty), out region)) return;
            RegionDefinition def = worldMap.GetRegion(region);
            if (def == null) return;
            CurrentSave.regionId = (int)region;
            Vector3 pos = def.Center3D(2f);
            CharacterController cc = PlayerObject.GetComponent<CharacterController>();
            if (cc != null)
            {
                cc.enabled = false;
                PlayerObject.transform.position = pos;
                cc.enabled = true;
            }
            else
            {
                PlayerObject.transform.position = pos;
            }
        }

        private void OnDestroy()
        {
            if (dayNightCycle != null) dayNightCycle.OnNewDay -= HandleNewDay;
            if (Instance == this) Instance = null;
        }

        private void Update()
        {
            if (State != GameState.Playing) return;
            if (worldMap != null && PlayerObject != null)
                worldMap.TrackPlayerPosition(PlayerObject.transform.position);
            _autosaveTimer += Time.deltaTime;
            if (_autosaveTimer >= AutosaveIntervalSeconds)
            {
                _autosaveTimer = 0f;
                SaveProgress();
            }
        }

        // ---------- Stan gry ----------

        public void SetState(GameState newState)
        {
            State = newState;
            Time.timeScale = (newState == GameState.Paused) ? 0f : 1f;
            if (OnStateChanged != null) OnStateChanged.Invoke(newState);
        }

        public void PauseGame()
        {
            if (State == GameState.Playing) SetState(GameState.Paused);
        }

        public void ResumeGame()
        {
            if (State == GameState.Paused) SetState(GameState.Playing);
        }

        // ---------- Start sesji ----------

        /// <summary>Logowanie + wczytanie zapisu + spawn. Wywolywane z UI menu glownego.</summary>
        public bool StartSession(PlayerAccount account)
        {
            if (account == null || saveSystem == null) return false;
            CurrentAccount = account;
            CurrentSave = saveSystem.LoadOrCreate(account);
            SpawnPlayer();
            SetState(GameState.Playing);
            return true;
        }

        public void SpawnPlayer()
        {
            if (playerPrefab == null)
            {
                Debug.LogWarning("[LastNeon] Brak playerPrefab w GameManager.");
                return;
            }
            if (PlayerObject != null) Destroy(PlayerObject);

            Vector3 pos = GetSpawnPosition();
            PlayerObject = Instantiate(playerPrefab, pos, Quaternion.identity);
            PlayerObject.name = CurrentAccount != null ? CurrentAccount.displayName : "Player";
            PlayerObject.tag = "Player"; // wbudowany tag Unity; pomaga mostom innych torow (CoreBridge)

            ApplySaveToPlayer(PlayerObject, CurrentSave);
            SpawnEcho(PlayerObject.transform);

            if (OnPlayerSpawned != null) OnPlayerSpawned.Invoke();
        }

        private Vector3 GetSpawnPosition()
        {
            if (CurrentSave != null && (CurrentSave.posX != 0f || CurrentSave.posZ != 0f))
                return new Vector3(CurrentSave.posX, Mathf.Max(1f, CurrentSave.posY), CurrentSave.posZ);
            if (spawnPoint != null) return spawnPoint.position;
            if (worldMap != null)
            {
                RegionDefinition bb = worldMap.GetRegion(RegionId.BielskoBiala);
                if (bb != null) return bb.Center3D(2f);
            }
            return new Vector3(0f, 2f, 0f);
        }

        private void ApplySaveToPlayer(GameObject player, PlayerSaveData save)
        {
            if (player == null || save == null) return;

            SurvivalStats stats = player.GetComponent<SurvivalStats>();
            if (stats != null) stats.LoadFromSave(save);

            Progression progression = player.GetComponent<Progression>();
            if (progression != null)
            {
                progression.LoadFromSave(save);
                if (CurrentAccount != null && CurrentAccount.isAdmin) progression.SetupAsAdminMarcus();
            }

            FateSystem fate = player.GetComponent<FateSystem>();
            if (fate != null) fate.LoadFromSave(save);

            Inventory inventory = player.GetComponent<Inventory>();
            if (inventory != null) inventory.LoadFromSave(save);

            // Systemy gracza: bron, trucizny, lodz (dodajemy, jesli prefab ich nie ma).
            WeaponSystem weapons = player.GetComponent<WeaponSystem>();
            if (weapons == null) weapons = player.AddComponent<WeaponSystem>();
            weapons.LoadFromSave(save);

            PoisonSystem poison = player.GetComponent<PoisonSystem>();
            if (poison == null) poison = player.AddComponent<PoisonSystem>();
            poison.LoadFromSave(save);

            BoatTravel boat = player.GetComponent<BoatTravel>();
            if (boat == null) boat = player.AddComponent<BoatTravel>();
            boat.LoadFromSave(save);

            // Systemy swiata: karma, kontrakty, smierci NPC.
            EnsureWorldSystems();
            if (LastNeon.NEON.KarmaSystem.Instance != null) LastNeon.NEON.KarmaSystem.Instance.LoadFromSave(save);
            if (LastNeon.NEON.EmergentSystem.Instance != null) LastNeon.NEON.EmergentSystem.Instance.LoadFromSave(save);
            if (LastNeon.Quests.ContractSystem.Instance != null) LastNeon.Quests.ContractSystem.Instance.LoadFromSave(save);
            if (LastNeon.NPC.NpcDeathConsequences.Instance != null) LastNeon.NPC.NpcDeathConsequences.Instance.LoadFromSave(save);
        }

        private void SpawnEcho(Transform followTarget)
        {
            if (echoPrefab == null || followTarget == null) return;
            GameObject echo = Instantiate(echoPrefab, followTarget.position + new Vector3(2f, 0f, 2f), Quaternion.identity);
            echo.name = "Echo";
            EchoCompanion companion = echo.GetComponent<EchoCompanion>();
            if (companion != null) companion.SetOwner(followTarget.gameObject);
        }

        // ---------- Zapis ----------

        public void SaveProgress()
        {
            if (CurrentSave == null || PlayerObject == null || saveSystem == null) return;
            if (CurrentAccount != null && CurrentAccount.isGuest) return; // gosc nie zapisuje na dysk

            Vector3 pos = PlayerObject.transform.position;
            CurrentSave.posX = pos.x;
            CurrentSave.posY = pos.y;
            CurrentSave.posZ = pos.z;
            if (worldMap != null)
            {
                RegionDefinition region = worldMap.GetRegionAtPosition(pos);
                if (region != null) CurrentSave.regionId = (int)region.id;
            }

            SurvivalStats stats = PlayerObject.GetComponent<SurvivalStats>();
            if (stats != null) stats.SaveTo(CurrentSave);

            Progression progression = PlayerObject.GetComponent<Progression>();
            if (progression != null) progression.SaveTo(CurrentSave);

            FateSystem fate = PlayerObject.GetComponent<FateSystem>();
            if (fate != null) fate.SaveTo(CurrentSave);

            Inventory inventory = PlayerObject.GetComponent<Inventory>();
            if (inventory != null) inventory.SaveTo(CurrentSave);

            WeaponSystem weapons = PlayerObject.GetComponent<WeaponSystem>();
            if (weapons != null) weapons.SaveTo(CurrentSave);
            PoisonSystem poison = PlayerObject.GetComponent<PoisonSystem>();
            if (poison != null) poison.SaveTo(CurrentSave);
            BoatTravel boat = PlayerObject.GetComponent<BoatTravel>();
            if (boat != null) boat.SaveTo(CurrentSave);
            if (LastNeon.NEON.KarmaSystem.Instance != null) LastNeon.NEON.KarmaSystem.Instance.SaveTo(CurrentSave);
            if (LastNeon.NEON.EmergentSystem.Instance != null) LastNeon.NEON.EmergentSystem.Instance.SaveTo(CurrentSave);
            if (LastNeon.Quests.ContractSystem.Instance != null) LastNeon.Quests.ContractSystem.Instance.SaveTo(CurrentSave);
            if (LastNeon.NPC.NpcDeathConsequences.Instance != null) LastNeon.NPC.NpcDeathConsequences.Instance.SaveTo(CurrentSave);

            saveSystem.Save(CurrentSave);
        }

        // ---------- NEON ----------

        /// <summary>
        /// Szuka NeonCoreClient (LastNeon.NEON) bez twardej zaleznosci kompilacyjnej:
        /// 1) komponent implementujacy INeonCoreClient, 2) komponent o nazwie NeonCoreClient
        /// (tor NEON) owiniiety adapterem refleksyjnym (jego API: ReportDeed(string,string,float,string),
        /// FetchWorldState(), RequestEvolve(...), RequestEarthquake(...), IsOnline).
        /// </summary>
        public void ResolveNeonClient()
        {
            NeonClient = null;
            if (neonClientBehaviour != null)
            {
                NeonClient = WrapNeonBehaviour(neonClientBehaviour);
                if (NeonClient != null) return;
            }
            MonoBehaviour[] behaviours = FindObjectsOfType<MonoBehaviour>();
            for (int i = 0; i < behaviours.Length; i++)
            {
                INeonCoreClient candidate = WrapNeonBehaviour(behaviours[i]);
                if (candidate != null)
                {
                    NeonClient = candidate;
                    neonClientBehaviour = behaviours[i];
                    return;
                }
            }
            // Tor NEON jeszcze niepodpiety: gra dziala lokalnie, FateSystem robi null-check.
        }

        private static INeonCoreClient WrapNeonBehaviour(MonoBehaviour behaviour)
        {
            if (behaviour == null) return null;
            INeonCoreClient direct = behaviour as INeonCoreClient;
            if (direct != null) return direct;
            if (behaviour.GetType().Name == "NeonCoreClient")
                return new NeonCoreClientAdapter(behaviour);
            return null;
        }

        /// <summary>Adapter refleksyjny na LastNeon.NEON.NeonCoreClient (osobny tor, bez zaleznosci kompilacyjnej).</summary>
        private class NeonCoreClientAdapter : INeonCoreClient
        {
            private readonly MonoBehaviour _client;
            private readonly Type _type;

            public NeonCoreClientAdapter(MonoBehaviour client)
            {
                _client = client;
                _type = client.GetType();
            }

            // Klient NEON ma wlasny offline-fallback i kolejke ponowien, wiec "polaczony"
            // znaczy tu: podsystem NEON jest obecny i przyjmuje zgloszenia.
            public bool IsConnected { get { return _client != null; } }

            public void ReportDeed(DeedReport report)
            {
                if (report == null) return;
                float severity = Mathf.Clamp(Mathf.Abs(report.weight) / 10f, 0.1f, 2.5f);
                string description = "weight=" + report.weight + "; morality=" + report.moralityAfter
                    + (string.IsNullOrEmpty(report.note) ? string.Empty : "; " + report.note);
                Invoke("ReportDeed", new object[] { report.deedType, report.regionId, severity, description });
            }

            public void RequestWorldState(Action<string> onJson, Action<string> onError)
            {
                if (!Invoke("FetchWorldState", new object[0]))
                {
                    if (onError != null) onError.Invoke("NeonCoreClient.FetchWorldState niedostepne.");
                    return;
                }
                object last = GetProperty("LastWorldState");
                if (onJson != null) onJson.Invoke(last != null ? JsonUtility.ToJson(last) : "{}");
            }

            public void TriggerEarthquake(RegionId region, float magnitude)
            {
                Invoke("RequestEarthquake", new object[] { region.ToString(), magnitude, true, null });
            }

            public void RequestEvolutionCycle()
            {
                Invoke("RequestEvolve", new object[] { "all", 1, null });
            }

            private bool Invoke(string methodName, object[] args)
            {
                try
                {
                    System.Reflection.MethodInfo[] methods = _type.GetMethods(
                        System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.Instance);
                    for (int i = 0; i < methods.Length; i++)
                    {
                        if (methods[i].Name != methodName) continue;
                        if (methods[i].GetParameters().Length != args.Length) continue;
                        methods[i].Invoke(_client, args);
                        return true;
                    }
                }
                catch (Exception ex)
                {
                    Debug.LogWarning("[LastNeon] NeonCoreClientAdapter." + methodName + ": " + ex.Message);
                }
                return false;
            }

            private object GetProperty(string name)
            {
                try
                {
                    System.Reflection.PropertyInfo prop = _type.GetProperty(name);
                    return prop != null ? prop.GetValue(_client, null) : null;
                }
                catch (Exception)
                {
                    return null;
                }
            }
        }

        public void ReportDeedToNeon(DeedReport report)
        {
            if (NeonClient != null && NeonClient.IsConnected) NeonClient.ReportDeed(report);
        }

        private void HandleNewDay()
        {
            // Nowy dzien (prawdziwy zegar) = cykl ewolucji NEON-a.
            if (NeonClient != null && NeonClient.IsConnected) NeonClient.RequestEvolutionCycle();
            if (seismicSystem != null) seismicSystem.OnNewDay();
            SaveProgress();
            if (OnNewDay != null) OnNewDay.Invoke();
        }

        /// <summary>Komenda admina: trzesienie ziemi. Regiony bezpieczne odrzuca SeismicSystem.</summary>
        public bool AdminTriggerEarthquake(RegionId region, float magnitude)
        {
            if (CurrentAccount == null || !CurrentAccount.isAdmin) return false;
            if (seismicSystem == null) return false;
            bool ok = seismicSystem.TriggerEarthquake(region, magnitude, true);
            if (ok && NeonClient != null && NeonClient.IsConnected) NeonClient.TriggerEarthquake(region, magnitude);
            return ok;
        }

        public RegionId CurrentPlayerRegion()
        {
            if (PlayerObject == null || worldMap == null) return RegionId.BielskoBiala;
            RegionDefinition region = worldMap.GetRegionAtPosition(PlayerObject.transform.position);
            return region != null ? region.id : RegionId.BielskoBiala;
        }
    }
}
