// Last Neon - SeismicSystem.cs
// Trzesienia ziemi: TYLKO regiony sejsmiczne, aktywne od startu gry.
// Magnitudy 1-9, silne (>=6) rzadkie z cooldownem, wstrzasy wtorne, szczeliny terenu,
// obrazenia budowli stopniowe (max 40%, nie ponizej progu naprawy),
// zawalenie tylko przy >=8 i slabej budowli, zadania ratunkowe.
// Komenda admina TriggerEarthquake odrzuca regiony bezpieczne (Bielsko-Biala, Wroclaw itd.).
using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.World
{
    [Serializable]
    public class EarthquakeEvent
    {
        public RegionId region;
        public float magnitude;
        public string startedUtc;
        public int buildingsDamaged;
        public int buildingsCollapsed;
        public bool isAftershock;
    }

    [Serializable]
    public class RescueQuest
    {
        public string questId;
        public RegionId region;
        public Vector3 location;
        public int trappedNpcs;
        public bool completed;
        public string description;
    }

    public class SeismicSystem : MonoBehaviour
    {
        [Header("Losowe trzesienia")]
        [Tooltip("Sredni odstep miedzy losowymi trzesieniami (sekundy gry).")]
        public float minIntervalSeconds = 300f;
        public float maxIntervalSeconds = 900f;
        [Tooltip("Cooldown po silnym trzesieniu (>=6) - kolejne silne nie wystapi wczesniej.")]
        public float strongQuakeCooldownSeconds = 1800f;

        [Header("Obrazenia")]
        public float baseDamagePerMagnitude = 12f;
        public float playerShakeDamageThreshold = 6f;
        public float playerDamageAtHighMagnitude = 8f;

        public event Action<EarthquakeEvent> OnEarthquakeStarted;
        public event Action<EarthquakeEvent> OnEarthquakeEnded;
        public event Action<RescueQuest> OnRescueQuestCreated;

        private WorldMap _worldMap;
        private GameManager _gameManager;
        private readonly List<BuildingPiece> _buildings = new List<BuildingPiece>();
        private readonly List<RescueQuest> _rescueQuests = new List<RescueQuest>();
        private readonly List<GameObject> _terrainCracks = new List<GameObject>();

        private float _nextRandomQuakeAt;
        private float _strongQuakeReadyAt;
        private bool _initialized;

        public IReadOnlyList<RescueQuest> RescueQuests { get { return _rescueQuests; } }
        public EarthquakeEvent LastEarthquake { get; private set; }

        public void Initialize(WorldMap worldMap, GameManager gameManager)
        {
            _worldMap = worldMap;
            _gameManager = gameManager;
            _initialized = true;
            ScheduleNextRandomQuake();
        }

        private void Awake()
        {
            if (_worldMap == null) _worldMap = FindObjectOfType<WorldMap>();
            ScheduleNextRandomQuake();
        }

        private void Update()
        {
            if (_gameManager != null && _gameManager.State != GameState.Playing) return;
            if (Time.time >= _nextRandomQuakeAt)
            {
                ScheduleNextRandomQuake();
                TriggerRandomEarthquake();
            }
        }

        // ---------- Rejestracja budowli ----------

        public void RegisterBuilding(BuildingPiece piece)
        {
            if (piece != null && !_buildings.Contains(piece)) _buildings.Add(piece);
        }

        public void UnregisterBuilding(BuildingPiece piece)
        {
            if (piece != null) _buildings.Remove(piece);
        }

        // ---------- Wyzwalanie ----------

        /// <summary>
        /// Wyzwol trzesienie. Zwraca false dla regionow bezpiecznych (seismicLevel == 0) -
        /// dotyczy tez komendy admina: admin nie moze zlamac bezpiecznych regionow.
        /// </summary>
        public bool TriggerEarthquake(RegionId regionId, float magnitude, bool byAdmin = false)
        {
            if (_worldMap == null) _worldMap = FindObjectOfType<WorldMap>();
            RegionDefinition region = _worldMap != null ? _worldMap.GetRegion(regionId) : null;
            if (region == null) return false;
            if (region.IsSafeFromEarthquakes)
            {
                Debug.Log("[LastNeon] Trzesienie odrzucone: " + region.displayName + " to region bezpieczny.");
                return false;
            }

            magnitude = Mathf.Clamp(magnitude, 1f, 9f);
            if (magnitude >= 6f)
            {
                if (Time.time < _strongQuakeReadyAt && !byAdmin)
                    magnitude = Mathf.Min(magnitude, 5.9f);
                else
                    _strongQuakeReadyAt = Time.time + strongQuakeCooldownSeconds;
            }

            StartCoroutine(RunEarthquake(region, magnitude, false));
            return true;
        }

        /// <summary>
        /// Przeciazenie 2-arg dla CoreBridge.TriggerLocalEarthquake (szuka TriggerEarthquake(string,float)).
        /// Regiony bezpieczne nadal odrzucane przez glowna metode.
        /// </summary>
        public bool TriggerEarthquake(string regionName, float magnitude)
        {
            RegionId region;
            if (!TryParseRegion(regionName, out region)) return false;
            return TriggerEarthquake(region, magnitude, false);
        }

        public static bool TryParseRegion(string regionName, out RegionId region)
        {
            region = RegionId.BielskoBiala;
            if (string.IsNullOrWhiteSpace(regionName)) return false;
            string n = regionName.Trim()
                .Replace("ł", "l").Replace("Ł", "L")
                .Replace("ó", "o").Replace("Ó", "O")
                .Replace("ż", "z").Replace("Ż", "Z")
                .Replace("ń", "n").Replace("Ń", "N")
                .Replace("-", "").Replace(" ", "");
            return Enum.TryParse<RegionId>(n, true, out region);
        }

        public void TriggerRandomEarthquake()
        {
            if (_worldMap == null) return;
            List<RegionDefinition> seismic = _worldMap.GetSeismicRegions();
            if (seismic.Count == 0) return;
            RegionDefinition region = seismic[UnityEngine.Random.Range(0, seismic.Count)];
            float magnitude = RollMagnitude(region.seismicLevel);
            TriggerEarthquake(region.id, magnitude, false);
        }

        /// <summary>Losowanie magnitudy: silne rzadkie. Poziom sejsmiczny regionu skaluje ryzyko.</summary>
        public float RollMagnitude(int seismicLevel)
        {
            float roll = UnityEngine.Random.value;
            float magnitude;
            if (roll < 0.60f) magnitude = UnityEngine.Random.Range(1f, 3.5f);
            else if (roll < 0.85f) magnitude = UnityEngine.Random.Range(3.5f, 5.5f);
            else if (roll < 0.97f) magnitude = UnityEngine.Random.Range(5.5f, 7f);
            else magnitude = UnityEngine.Random.Range(7f, 9f);
            magnitude *= 0.7f + seismicLevel * 0.06f;
            return Mathf.Clamp(magnitude, 1f, 9f);
        }

        private IEnumerator RunEarthquake(RegionDefinition region, float magnitude, bool isAftershock)
        {
            var evt = new EarthquakeEvent
            {
                region = region.id,
                magnitude = magnitude,
                startedUtc = DateTime.UtcNow.ToString("o"),
                isAftershock = isAftershock
            };
            LastEarthquake = evt;

            AnnounceEarthquake(region, magnitude);
            if (OnEarthquakeStarted != null) OnEarthquakeStarted.Invoke(evt);

            float duration = 3f + magnitude * 1.2f;
            float elapsed = 0f;
            while (elapsed < duration)
            {
                elapsed += Time.deltaTime;
                ShakeCamera(magnitude);
                yield return null;
            }

            ApplyBuildingDamage(region, magnitude, evt);
            ApplyPlayerEffects(region, magnitude);
            if (magnitude >= 5f) SpawnTerrainCracks(region, magnitude);
            if (magnitude >= 6f) CreateRescueQuest(region, magnitude);

            if (OnEarthquakeEnded != null) OnEarthquakeEnded.Invoke(evt);

            // Wstrzasy wtorne: 30% szansy po magnitudzie >= 5, slabsze o 1-2 stopnie.
            if (!isAftershock && magnitude >= 5f && UnityEngine.Random.value < 0.30f)
            {
                yield return new WaitForSeconds(UnityEngine.Random.Range(15f, 40f));
                float aftershockMagnitude = Mathf.Max(1f, magnitude - UnityEngine.Random.Range(1f, 2f));
                StartCoroutine(RunEarthquake(region, aftershockMagnitude, true));
            }
        }

        private void AnnounceEarthquake(RegionDefinition region, float magnitude)
        {
            Debug.Log("[NEON] Trzesienie ziemi: " + region.displayName + ", magnituda " + magnitude.ToString("0.0"));
            EchoCompanion echo = FindObjectOfType<EchoCompanion>();
            if (echo != null) echo.WarnAboutEarthquake(region.id, magnitude);
        }

        private void ShakeCamera(float magnitude)
        {
            Camera cam = Camera.main;
            if (cam == null) return;
            float strength = magnitude * 0.03f;
            cam.transform.position += new Vector3(
                UnityEngine.Random.Range(-strength, strength),
                UnityEngine.Random.Range(-strength, strength) * 0.5f,
                UnityEngine.Random.Range(-strength, strength));
        }

        private void ApplyBuildingDamage(RegionDefinition region, float magnitude, EarthquakeEvent evt)
        {
            float requested = baseDamagePerMagnitude * magnitude;
            for (int i = _buildings.Count - 1; i >= 0; i--)
            {
                BuildingPiece piece = _buildings[i];
                if (piece == null) { _buildings.RemoveAt(i); continue; }
                if (piece.region != region.id) continue;
                // Archipelag: sejsmika jest per region, nie per wyspa. Domy w regionach bezpiecznych
                // (Bielsko-Biala na Wyspie Poludniowej, Wroclaw na Zachodniej) sa w pelni bezpieczne,
                // nawet gdy inne regiony tej samej wyspy drza.
                if (_worldMap != null && _worldMap.IsSafeRegion(piece.region)) continue;
                bool wasCollapsed = piece.IsCollapsed;
                float dealt = piece.ApplySeismicDamage(requested, magnitude);
                if (dealt > 0f) evt.buildingsDamaged++;
                if (!wasCollapsed && piece.IsCollapsed) evt.buildingsCollapsed++;
            }
        }

        private void ApplyPlayerEffects(RegionDefinition region, float magnitude)
        {
            if (_gameManager == null || _gameManager.PlayerObject == null) return;
            if (_gameManager.CurrentPlayerRegion() != region.id) return;
            if (magnitude < playerShakeDamageThreshold) return;
            SurvivalStats stats = _gameManager.PlayerObject.GetComponent<SurvivalStats>();
            if (stats != null) stats.ApplyDamage(playerDamageAtHighMagnitude * (magnitude - playerShakeDamageThreshold + 1f) * 0.5f);
        }

        private void SpawnTerrainCracks(RegionDefinition region, float magnitude)
        {
            int count = Mathf.RoundToInt(magnitude);
            for (int i = 0; i < count; i++)
            {
                Vector3 pos = region.Center3D(0.1f) + new Vector3(
                    UnityEngine.Random.Range(-region.size.x * 0.3f, region.size.x * 0.3f), 0f,
                    UnityEngine.Random.Range(-region.size.y * 0.3f, region.size.y * 0.3f));
                GameObject crack = GameObject.CreatePrimitive(PrimitiveType.Cube);
                crack.name = "TerrainCrack_" + region.id;
                crack.transform.position = pos;
                crack.transform.localScale = new Vector3(UnityEngine.Random.Range(4f, 12f), 0.1f, 0.6f);
                crack.transform.rotation = Quaternion.Euler(0f, UnityEngine.Random.Range(0f, 360f), 0f);
                _terrainCracks.Add(crack);
            }
        }

        private void CreateRescueQuest(RegionDefinition region, float magnitude)
        {
            var quest = new RescueQuest
            {
                questId = "rescue_" + region.id + "_" + DateTime.UtcNow.Ticks,
                region = region.id,
                location = region.Center3D(1f),
                trappedNpcs = Mathf.RoundToInt(magnitude),
                completed = false,
                description = "Ratuj uwiezionych po trzesieniu w regionie " + region.displayName + ". Ratunek = czysty czyn, grabiez ruin = winny."
            };
            _rescueQuests.Add(quest);
            if (OnRescueQuestCreated != null) OnRescueQuestCreated.Invoke(quest);
        }

        /// <summary>Ukonczenie zadania ratunkowego: czysty czyn. Grabiez ruin zglasza sie osobno jako LootEarthquakeRuin.</summary>
        public bool CompleteRescueQuest(string questId, GameObject rescuer)
        {
            for (int i = 0; i < _rescueQuests.Count; i++)
            {
                if (_rescueQuests[i].questId != questId || _rescueQuests[i].completed) continue;
                _rescueQuests[i].completed = true;
                if (rescuer != null)
                {
                    FateSystem fate = rescuer.GetComponent<FateSystem>();
                    if (fate != null) fate.CommitDeed(DeedType.RescueFromEarthquake, "Ratunek: " + _rescueQuests[i].region);
                    Progression progression = rescuer.GetComponent<Progression>();
                    if (progression != null) progression.AddXp(50);
                }
                return true;
            }
            return false;
        }

        public void OnNewDay()
        {
            // Nowy dzien: NEON przelicza ryzyko sejsmiczne (Q-BRAIN); tu tylko odswiezamy harmonogram.
            ScheduleNextRandomQuake();
        }

        private void ScheduleNextRandomQuake()
        {
            _nextRandomQuakeAt = Time.time + UnityEngine.Random.Range(minIntervalSeconds, maxIntervalSeconds);
        }
    }
}
