// Last Neon - BoatTravel.cs
// Podroze morskie archipelagu: lodz gracza (budowa/kupno w porcie), rejsy miedzy portami
// trasami morskimi WorldMap (czas od odleglosci i pogody), pogoda morska (fale, burze neonowe,
// ryzyko uszkodzen), swobodna zegluga i ladowanie na plazach. Portale NEON-a zostaja rzadka alternatywa.
// Dobra karma NEON-a = bezpieczne morze; zla = burze i pech takze na wodzie.
using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.Player
{
    public enum BoatType
    {
        Raft = 0,      // tratwa - budowa z drewna, wolna i wrazliwa na burze
        Sailboat = 1,  // lodz zaglowa - standard archipelagu
        NeonBoat = 2   // lodz neonowa - szybka, odporna na burze (krysztaly neonu)
    }

    [Serializable]
    public class BoatDefinition
    {
        public BoatType type;
        public string displayName;
        public float speedMps;
        public float maxHealth;
        public float stormResistance; // 0..1 (1 = burza prawie nie szkodzi)
        public ResourceType[] buildTypes;
        public int[] buildAmounts;
        public int buyPriceScrap;     // cena kupna w porcie (zlom)
        public string description;
    }

    public class BoatTravel : MonoBehaviour
    {
        [Header("Porty")]
        public float portInteractRange = 30f;
        public int repairCostScrapPer10Hp = 1;

        [Header("Zegluga")]
        public float beachLandHeight = 0.6f;   // wysokosc terenu uznawana za plazę (ladowanie)
        public float stormDamageInterval = 6f;

        public BoatType? OwnedBoat { get; private set; }
        public float BoatHealth { get; private set; } = 100f;
        public bool IsSailing { get; private set; }
        public bool IsOnBoat { get; private set; }
        public SeaRoute CurrentRoute { get; private set; }
        public PortDefinition CurrentDestination { get; private set; }
        public GameObject BoatObject { get; private set; }

        public event Action<BoatType> OnBoatAcquired;
        public event Action<SeaRoute, PortDefinition> OnVoyageStarted;
        public event Action<PortDefinition> OnVoyageCompleted;
        public event Action<float> OnBoatDamaged;
        public event Action<Vector3> OnBeached;
        public event Action OnBoatWrecked;

        private WorldMap _worldMap;
        private Inventory _inventory;
        private SurvivalStats _stats;
        private CharacterController _controller;
        private Coroutine _voyage;
        private float _stormTimer;

        public static BoatDefinition DefinitionFor(BoatType type)
        {
            switch (type)
            {
                case BoatType.Raft:
                    return new BoatDefinition
                    {
                        type = BoatType.Raft, displayName = "Tratwa", speedMps = WorldConstants.RaftSpeedMps,
                        maxHealth = 60f, stormResistance = 0.1f,
                        buildTypes = new[] { ResourceType.Wood, ResourceType.Cloth }, buildAmounts = new[] { 12, 2 },
                        buyPriceScrap = 40, description = "Prosta tratwa z drewna. Wolna i krucha w burzy."
                    };
                case BoatType.Sailboat:
                    return new BoatDefinition
                    {
                        type = BoatType.Sailboat, displayName = "Łódź żaglowa", speedMps = WorldConstants.SailboatSpeedMps,
                        maxHealth = 140f, stormResistance = 0.45f,
                        buildTypes = new[] { ResourceType.Wood, ResourceType.MetalScrap, ResourceType.Cloth }, buildAmounts = new[] { 20, 6, 4 },
                        buyPriceScrap = 180, description = "Solidna łódź żaglowa archipelagu."
                    };
                default:
                    return new BoatDefinition
                    {
                        type = BoatType.NeonBoat, displayName = "Łódź neonowa", speedMps = WorldConstants.NeonBoatSpeedMps,
                        maxHealth = 220f, stormResistance = 0.8f,
                        buildTypes = new[] { ResourceType.MetalScrap, ResourceType.NeonCrystal, ResourceType.RuneStone }, buildAmounts = new[] { 10, 3, 2 },
                        buyPriceScrap = 450, description = "Neonowy napęd runiczny: szybka i odporna na burze neonowe."
                    };
            }
        }

        private void Awake()
        {
            _inventory = GetComponent<Inventory>();
            _stats = GetComponent<SurvivalStats>();
            _controller = GetComponent<CharacterController>();
            _worldMap = FindObjectOfType<WorldMap>();
        }

        private void Update()
        {
            if (!IsSailing) return;
            TickStormRisk();
            BobOnWaves();
        }

        // ---------- Port i lodz ----------

        public PortDefinition NearestPortInRange()
        {
            if (_worldMap == null) _worldMap = FindObjectOfType<WorldMap>();
            return _worldMap != null ? _worldMap.GetNearestPort(transform.position, portInteractRange) : null;
        }

        public bool IsAtPort { get { return NearestPortInRange() != null; } }

        /// <summary>Budowa lodzi w porcie (koszt zasobow). Lodz pojawia sie przy pomoscie.</summary>
        public bool TryBuildBoat(BoatType type)
        {
            PortDefinition port = NearestPortInRange();
            if (port == null || _inventory == null) return false;
            BoatDefinition def = DefinitionFor(type);
            if (!_inventory.TryPayCost(def.buildTypes, def.buildAmounts)) return false;
            AcquireBoat(type, port);
            return true;
        }

        /// <summary>Kupno lodzi w porcie za zlom.</summary>
        public bool TryBuyBoat(BoatType type)
        {
            PortDefinition port = NearestPortInRange();
            if (port == null || _inventory == null) return false;
            BoatDefinition def = DefinitionFor(type);
            if (!_inventory.TryPayCost(new[] { ResourceType.MetalScrap }, new[] { def.buyPriceScrap })) return false;
            AcquireBoat(type, port);
            return true;
        }

        private void AcquireBoat(BoatType type, PortDefinition port)
        {
            OwnedBoat = type;
            BoatDefinition def = DefinitionFor(type);
            BoatHealth = def.maxHealth;
            SpawnBoatVisual(port != null ? port.position + new Vector3(0f, 0.3f, 6f) : transform.position);
            if (OnBoatAcquired != null) OnBoatAcquired.Invoke(type);
            Debug.Log("[LastNeon] Lodz: " + def.displayName + " gotowa w porcie " + (port != null ? port.displayName : "?"));
        }

        private void SpawnBoatVisual(Vector3 pos)
        {
            if (BoatObject != null) Destroy(BoatObject);
            BoatObject = GameObject.CreatePrimitive(PrimitiveType.Cube);
            BoatObject.name = "PlayerBoat_" + OwnedBoat;
            BoatObject.transform.position = pos;
            BoatObject.transform.localScale = new Vector3(2.2f, 0.7f, 5f);
            Collider col = BoatObject.GetComponent<Collider>();
            if (col != null) col.enabled = false;
        }

        /// <summary>Naprawa lodzi w porcie (zlom za kazde 10 HP).</summary>
        public bool TryRepairBoat()
        {
            if (OwnedBoat == null || _inventory == null || NearestPortInRange() == null) return false;
            BoatDefinition def = DefinitionFor(OwnedBoat.Value);
            float missing = def.maxHealth - BoatHealth;
            if (missing <= 0f) return false;
            int cost = Mathf.CeilToInt(missing / 10f) * repairCostScrapPer10Hp;
            if (!_inventory.TryPayCost(new[] { ResourceType.MetalScrap }, new[] { cost })) return false;
            BoatHealth = def.maxHealth;
            return true;
        }

        public bool BoardBoat()
        {
            if (OwnedBoat == null || BoatObject == null) return false;
            if (Vector3.Distance(transform.position, BoatObject.transform.position) > portInteractRange) return false;
            IsOnBoat = true;
            TeleportPlayer(BoatObject.transform.position + Vector3.up * 0.8f);
            return true;
        }

        public void Disembark()
        {
            if (!IsOnBoat) return;
            IsOnBoat = false;
            Vector3 shore = transform.position + transform.forward * 3f;
            float y = TerrainBiomes.SampleHeight(BiomeType.Lowland, new Vector2(shore.x, shore.z), 20261213);
            TeleportPlayer(new Vector3(shore.x, Mathf.Max(1f, y + 0.5f), shore.z));
        }

        // ---------- Rejsy miedzy portami ----------

        /// <summary>Szacowany czas rejsu do regionu docelowego (minuty, biezaca pogoda).</summary>
        public float EstimateVoyageMinutes(RegionId destination, WeatherType weather)
        {
            if (_worldMap == null || OwnedBoat == null) return 0f;
            PortDefinition from = NearestPortInRange();
            PortDefinition to = _worldMap.GetPort(destination);
            if (from == null || to == null) return 0f;
            List<SeaRoute> path = _worldMap.FindSeaPath(from.portId, to.portId);
            return _worldMap.SeaPathTravelMinutes(path, DefinitionFor(OwnedBoat.Value).speedMps, weather);
        }

        /// <summary>Rejs trasami morskimi do portu regionu docelowego (wieloodcinkowy).</summary>
        public bool SailToPort(RegionId destination)
        {
            if (_worldMap == null || OwnedBoat == null || IsSailing) return false;
            if (!IsOnBoat && !BoardBoat()) return false;
            PortDefinition from = _worldMap.GetNearestPort(transform.position, 400f);
            PortDefinition to = _worldMap.GetPort(destination);
            if (from == null || to == null || from.portId == to.portId) return false;
            List<SeaRoute> path = _worldMap.FindSeaPath(from.portId, to.portId);
            if (path.Count == 0) return false;
            CurrentDestination = to;
            _voyage = StartCoroutine(VoyageRoutine(path, from));
            return true;
        }

        private IEnumerator VoyageRoutine(List<SeaRoute> path, PortDefinition startPort)
        {
            IsSailing = true;
            PortDefinition current = startPort;
            for (int i = 0; i < path.Count; i++)
            {
                CurrentRoute = path[i];
                PortDefinition next = _worldMap.GetPortById(path[i].OtherPort(current.portId));
                if (next == null) break;
                if (OnVoyageStarted != null) OnVoyageStarted.Invoke(path[i], next);
                yield return SailLeg(current.position, next.position, path[i]);
                if (OwnedBoat == null) break; // wrak w burzy
                current = next;
            }
            IsSailing = false;
            CurrentRoute = null;
            if (current != null && OnVoyageCompleted != null) OnVoyageCompleted.Invoke(current);
            if (_stats != null) _stats.RestoreEnergy(5f); // odpoczynek po rejsie
            _voyage = null;
        }

        private IEnumerator SailLeg(Vector3 from, Vector3 to, SeaRoute route)
        {
            BoatDefinition def = DefinitionFor(OwnedBoat.Value);
            // Trasa przez punkt morski posrodku (omijanie wybrzezy): odsuwamy srodek od ladu.
            Vector3 mid = (from + to) * 0.5f;
            mid.y = WorldConstants.SeaLevelMeters;
            if (!ArchipelagoData.IsSea(new Vector2(mid.x, mid.z)))
            {
                Vector2 away = new Vector2(mid.x, mid.z) - NearestIslandCenter(new Vector2(mid.x, mid.z));
                if (away.sqrMagnitude < 1f) away = Vector2.up;
                away.Normalize();
                mid += new Vector3(away.x, 0f, away.y) * 350f;
            }
            yield return MoveAlong(from, mid, def.speedMps, route);
            if (OwnedBoat == null) yield break;
            yield return MoveAlong(mid, to, def.speedMps, route);
        }

        private Vector2 NearestIslandCenter(Vector2 xz)
        {
            float best = float.MaxValue;
            Vector2 center = Vector2.zero;
            for (int i = 0; i < ArchipelagoData.Islands.Length; i++)
            {
                float d = Vector2.Distance(xz, ArchipelagoData.Islands[i].center);
                if (d < best) { best = d; center = ArchipelagoData.Islands[i].center; }
            }
            return center;
        }

        private IEnumerator MoveAlong(Vector3 from, Vector3 to, float baseSpeed, SeaRoute route)
        {
            float distance = Vector3.Distance(from, to);
            if (distance < 1f) yield break;
            float travelled = 0f;
            Vector3 dir = (to - from).normalized;
            while (travelled < distance)
            {
                if (OwnedBoat == null) yield break;
                WeatherSystem weather = FindObjectOfType<WeatherSystem>();
                WeatherType wt = weather != null ? weather.CurrentWeather : WeatherType.Clear;
                float speed = baseSpeed / WorldMap.WeatherTravelMultiplier(wt);
                // Dobra karma przyspiesza bezpieczne morze, zla spowalnia (NEON patrzy na zeglarzy).
                LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
                if (karma != null) speed *= Mathf.Clamp(1f + karma.KarmaScore / 400f, 0.8f, 1.15f);

                float step = speed * Time.deltaTime;
                travelled += step;
                Vector3 pos = from + dir * Mathf.Min(travelled, distance);
                pos.y = WorldConstants.SeaLevelMeters + WaveOffset(pos);
                if (BoatObject != null)
                {
                    BoatObject.transform.position = pos;
                    BoatObject.transform.rotation = Quaternion.LookRotation(dir, Vector3.up);
                }
                TeleportPlayer(pos + Vector3.up * 0.8f, false);
                yield return null;
            }
        }

        private float WaveOffset(Vector3 pos)
        {
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            return water != null ? water.GetWaveHeightAt(pos) * 0.5f : 0f;
        }

        private void BobOnWaves()
        {
            if (BoatObject == null) return;
            Vector3 pos = BoatObject.transform.position;
            pos.y = WorldConstants.SeaLevelMeters + WaveOffset(pos);
            BoatObject.transform.position = pos;
        }

        /// <summary>Ryzyko morskie: burze neonowe uszkadzaja lodz i gracza; karma modyfikuje ryzyko.</summary>
        private void TickStormRisk()
        {
            _stormTimer -= Time.deltaTime;
            if (_stormTimer > 0f) return;
            _stormTimer = stormDamageInterval;
            WeatherSystem weather = FindObjectOfType<WeatherSystem>();
            if (weather == null || OwnedBoat == null) return;
            float wave = weather.SeaWaveHeight;
            if (wave < 0.7f) return; // spokojne morze nie szkodzi

            BoatDefinition def = DefinitionFor(OwnedBoat.Value);
            float routeDanger = CurrentRoute != null ? CurrentRoute.dangerLevel : 0.2f;
            float karmaRisk = 1f;
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null) karmaRisk = karma.SeaSafetyMultiplier;

            float damage = wave * 6f * (1f - def.stormResistance) * (0.6f + routeDanger) * karmaRisk;
            if (damage > 0.5f) DamageBoat(damage);
            if (weather.CurrentWeather == WeatherType.NeonStorm && _stats != null)
            {
                _stats.ApplyDamage(2f * karmaRisk);          // fale i neonowy deszcz
                _stats.RestoreMana(3f);                      // burza neonowa laduje mane takze na morzu
            }
            if (weather.CurrentWeather == WeatherType.NeonStorm && LastNeon.NEON.NeonVoice.Instance != null
                && UnityEngine.Random.value < 0.3f)
                LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Burza neonowa nad archipelagiem. Żeglarze, trzymajcie kurs na porty.");
        }

        public void DamageBoat(float amount)
        {
            if (OwnedBoat == null || amount <= 0f) return;
            BoatHealth = Mathf.Max(0f, BoatHealth - amount);
            if (OnBoatDamaged != null) OnBoatDamaged.Invoke(amount);
            if (BoatHealth <= 0f) WreckBoat();
        }

        private void WreckBoat()
        {
            Debug.LogWarning("[LastNeon] Lodz rozbita przez burze! Gracz plynie do najblizszej plazy.");
            OwnedBoat = null;
            IsSailing = false;
            IsOnBoat = false;
            if (_voyage != null) { StopCoroutine(_voyage); _voyage = null; }
            if (BoatObject != null) { Destroy(BoatObject); BoatObject = null; }
            if (OnBoatWrecked != null) OnBoatWrecked.Invoke();
            // Rozbitek: NEON wyrzuca gracza na najblizsza plazę (kara: obrazenia i utrata lodzi).
            if (_stats != null) _stats.ApplyDamage(15f);
            Vector3 beach = FindNearestBeach(transform.position);
            TeleportPlayer(beach);
        }

        // ---------- Swobodna zegluga i plaze ----------

        /// <summary>Swobodna zegluga do punktu: ladowanie na plazy, gdy teren wznosi sie nad morze.</summary>
        public bool SailToBeach(Vector3 target)
        {
            if (OwnedBoat == null || IsSailing) return false;
            if (!IsOnBoat && !BoardBoat()) return false;
            _voyage = StartCoroutine(BeachRoutine(target));
            return true;
        }

        private IEnumerator BeachRoutine(Vector3 target)
        {
            IsSailing = true;
            BoatDefinition def = DefinitionFor(OwnedBoat.Value);
            Vector3 from = transform.position;
            Vector3 to = new Vector3(target.x, WorldConstants.SeaLevelMeters, target.z);
            Vector3 dir = (to - from);
            dir.y = 0f;
            float distance = dir.magnitude;
            dir.Normalize();
            float travelled = 0f;
            while (travelled < distance)
            {
                if (OwnedBoat == null) break;
                Vector3 ahead = transform.position + dir * 8f;
                float height = TerrainBiomes.SampleHeight(BiomeType.Lowland, new Vector2(ahead.x, ahead.z), 20261213);
                if (height >= beachLandHeight)
                {
                    // Plaza: ladowanie.
                    Vector3 landPos = new Vector3(ahead.x, height + 0.6f, ahead.z);
                    TeleportPlayer(landPos);
                    IsOnBoat = false;
                    if (OnBeached != null) OnBeached.Invoke(landPos);
                    break;
                }
                float step = def.speedMps * Time.deltaTime;
                travelled += step;
                Vector3 pos = from + dir * Mathf.Min(travelled, distance);
                pos.y = WorldConstants.SeaLevelMeters + WaveOffset(pos);
                if (BoatObject != null) BoatObject.transform.position = pos;
                TeleportPlayer(pos + Vector3.up * 0.8f, false);
                yield return null;
            }
            IsSailing = false;
            _voyage = null;
        }

        public Vector3 FindNearestBeach(Vector3 from)
        {
            Vector2 xz = new Vector2(from.x, from.z);
            float best = float.MaxValue;
            Vector3 bestPos = from;
            for (int i = 0; i < ArchipelagoData.Islands.Length; i++)
            {
                IslandDefinition island = ArchipelagoData.Islands[i];
                Vector2 dir = xz - island.center;
                if (dir.sqrMagnitude < 1f) dir = Vector2.up;
                Vector2 coast = island.CoastPoint(dir.normalized, 0.96f);
                float d = Vector2.Distance(xz, coast);
                if (d < best)
                {
                    best = d;
                    float y = TerrainBiomes.SampleHeight(BiomeType.Lowland, coast, 20261213);
                    bestPos = new Vector3(coast.x, Mathf.Max(1f, y + 0.6f), coast.y);
                }
            }
            return bestPos;
        }

        private void TeleportPlayer(Vector3 pos, bool snap = true)
        {
            if (_controller != null)
            {
                _controller.enabled = false;
                transform.position = pos;
                _controller.enabled = true;
            }
            else
            {
                transform.position = pos;
            }
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.boatType = OwnedBoat.HasValue ? (int)OwnedBoat.Value : -1;
            save.boatHealth = BoatHealth;
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            if (save.boatType >= 0)
            {
                OwnedBoat = (BoatType)save.boatType;
                BoatHealth = Mathf.Max(1f, save.boatHealth);
                PortDefinition port = NearestPortInRange();
                Vector3 pos = port != null ? port.position + new Vector3(0f, 0.3f, 6f) : transform.position + Vector3.forward * 5f;
                SpawnBoatVisual(pos);
            }
            else
            {
                OwnedBoat = null;
            }
        }
    }

    /// <summary>
    /// Interakcja w porcie (klawisz E na pomoscie): bez lodzi buduje/kupuje tratwe;
    /// z uszkodzona lodzią naprawia; inaczej wybor rejsu - pierwsze E pokazuje cel
    /// i szacowany czas, drugie E w ciagu 6 s wyplywa, kolejne E po czasie zmienia cel.
    /// </summary>
    public class PortInteractable : MonoBehaviour, IInteractable
    {
        public RegionId portRegion;
        private int _destinationIndex;
        private float _confirmUntil;

        public string InteractionPrompt
        {
            get
            {
                BoatTravel boat = FindObjectOfType<BoatTravel>();
                if (boat == null || boat.OwnedBoat == null) return "E: Zbuduj/kup tratwę w porcie";
                BoatDefinition def = BoatTravel.DefinitionFor(boat.OwnedBoat.Value);
                if (boat.BoatHealth < def.maxHealth * 0.5f) return "E: Napraw łódź (złom)";
                PortDefinition dest = CurrentDestination(boat);
                return dest != null
                    ? "E: Rejs do " + dest.displayName + (Time.time < _confirmUntil ? " (E ponownie = wypływaj)" : "")
                    : "E: Port";
            }
        }

        public void Interact(GameObject user)
        {
            BoatTravel boat = user != null ? user.GetComponent<BoatTravel>() : null;
            if (boat == null) return;
            if (boat.OwnedBoat == null)
            {
                if (boat.TryBuildBoat(BoatType.Raft)) return;
                if (boat.TryBuyBoat(BoatType.Raft)) return;
                Debug.Log("[LastNeon] Port: brak zasobów na tratwę (drewno/złom). Zdobądź zasoby i wróć.");
                return;
            }
            BoatDefinition def = BoatTravel.DefinitionFor(boat.OwnedBoat.Value);
            if (boat.BoatHealth < def.maxHealth * 0.5f)
            {
                if (boat.TryRepairBoat()) Debug.Log("[LastNeon] Port: łódź naprawiona.");
                else Debug.Log("[LastNeon] Port: brak złomu na naprawę łodzi.");
                return;
            }
            PortDefinition dest = CurrentDestination(boat);
            if (dest == null) return;
            if (Time.time < _confirmUntil)
            {
                _confirmUntil = 0f;
                boat.SailToPort(dest.region);
            }
            else
            {
                _destinationIndex++;
                dest = CurrentDestination(boat);
                _confirmUntil = Time.time + 6f;
                if (dest != null)
                {
                    WeatherSystem weather = FindObjectOfType<WeatherSystem>();
                    float minutes = boat.EstimateVoyageMinutes(dest.region,
                        weather != null ? weather.CurrentWeather : WeatherType.Clear);
                    Debug.Log("[LastNeon] Port: cel " + dest.displayName + ", rejs ok. " + minutes.ToString("0.0")
                        + " min. E ponownie, aby wypłynąć; poczekaj, aby zmienić cel.");
                }
            }
        }

        private PortDefinition CurrentDestination(BoatTravel boat)
        {
            WorldMap map = FindObjectOfType<WorldMap>();
            PortDefinition from = map != null ? map.GetPort(portRegion) : null;
            if (map == null || from == null) return null;
            List<SeaRoute> routes = map.GetSeaRoutesFrom(from.portId);
            if (routes.Count == 0) return null;
            SeaRoute route = routes[Mathf.Abs(_destinationIndex) % routes.Count];
            string otherId = route.fromPortId == from.portId ? route.toPortId : route.fromPortId;
            for (int i = 0; i < map.Ports.Count; i++)
                if (map.Ports[i].portId == otherId) return map.Ports[i];
            return null;
        }
    }
}
