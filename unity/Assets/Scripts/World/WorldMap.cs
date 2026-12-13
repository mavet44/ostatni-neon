// Last Neon - WorldMap.cs
// Meta Universum: 19 regionow Polski, swiat 7,5 x 7,5 km, obwod 30 km (~5 h pieszo).
// Granice, biomy, poziomy neon/magia/zagrozenie/roslinnosc/sejsmika, 32 drogi, portale.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.World
{
    [Serializable]
    public class RoadConnection
    {
        public RegionId from;
        public RegionId to;
        public string roadName;
        public bool isHighway;

        public RoadConnection(RegionId from, RegionId to, string roadName, bool isHighway)
        {
            this.from = from;
            this.to = to;
            this.roadName = roadName;
            this.isHighway = isHighway;
        }
    }

    [Serializable]
    public class Portal
    {
        public RegionId from;
        public RegionId to;
        public Vector3 position;
        public string portalName;

        public Portal(RegionId from, RegionId to, Vector3 position, string portalName)
        {
            this.from = from;
            this.to = to;
            this.position = position;
            this.portalName = portalName;
        }
    }

    public class WorldMap : MonoBehaviour
    {
        public float WorldSizeMeters { get { return WorldConstants.WorldSizeMeters; } }
        public float PerimeterMeters { get { return WorldConstants.WorldPerimeterMeters; } }
        public float PerimeterWalkHours { get { return WorldConstants.PerimeterWalkHours; } }

        private readonly Dictionary<RegionId, RegionDefinition> _regions = new Dictionary<RegionId, RegionDefinition>();
        private readonly List<RoadConnection> _roads = new List<RoadConnection>();
        private readonly List<Portal> _portals = new List<Portal>();

        public IReadOnlyDictionary<RegionId, RegionDefinition> Regions { get { return _regions; } }
        public IReadOnlyList<RoadConnection> Roads { get { return _roads; } }
        public IReadOnlyList<Portal> Portals { get { return _portals; } }

        public event Action<RegionId, RegionId> OnPlayerRegionChanged; // stara, nowa

        private RegionId _lastTrackedRegion;
        private bool _hasTrackedRegion;

        private void Awake()
        {
            BuildRegions();
            BuildRoads();
            BuildPortals();
        }

        // ---------- Regiony ----------

        private void AddRegion(RegionId id, string name, BiomeType biome, Vector2 center, Vector2 size,
            float neon, float magic, float danger, float vegetation, int seismic, float tempC)
        {
            _regions[id] = new RegionDefinition
            {
                id = id,
                displayName = name,
                biome = biome,
                center = center,
                size = size,
                neonLevel = neon,
                magicLevel = magic,
                dangerLevel = danger,
                vegetationLevel = vegetation,
                seismicLevel = seismic,
                baseTemperatureC = tempC
            };
        }

        private void BuildRegions()
        {
            _regions.Clear();
            // Swiat: x,z w zakresie -3750..3750 (7,5 km). Srodki przyblizaja geografie Polski.
            // Sejsmiczne: Krakow 5, Warszawa 7, Gdansk 3, Katowice 4, Rzeszow 2.
            // BielskoBiala i Wroclaw: 0 - zawsze bezpieczne.
            AddRegion(RegionId.BielskoBiala, "Bielsko-Biała", BiomeType.Mountains, new Vector2(-900f, -2600f), new Vector2(1400f, 1200f), 0.35f, 0.45f, 0.20f, 0.70f, 0, 8f);
            AddRegion(RegionId.Krakow, "Kraków", BiomeType.Highlands, new Vector2(300f, -2500f), new Vector2(1500f, 1200f), 0.55f, 0.65f, 0.40f, 0.45f, 5, 9f);
            AddRegion(RegionId.Wroclaw, "Wrocław", BiomeType.Lowland, new Vector2(-1900f, -1500f), new Vector2(1500f, 1300f), 0.50f, 0.40f, 0.30f, 0.50f, 0, 9f);
            AddRegion(RegionId.Warszawa, "Warszawa", BiomeType.Lowland, new Vector2(800f, -200f), new Vector2(1600f, 1400f), 0.80f, 0.55f, 0.55f, 0.35f, 7, 8f);
            AddRegion(RegionId.Gdansk, "Gdańsk", BiomeType.BalticCoast, new Vector2(-200f, 3000f), new Vector2(1600f, 1200f), 0.60f, 0.50f, 0.35f, 0.40f, 3, 7f);
            AddRegion(RegionId.Poznan, "Poznań", BiomeType.Lowland, new Vector2(-1700f, 300f), new Vector2(1400f, 1200f), 0.45f, 0.35f, 0.30f, 0.45f, 0, 8f);
            AddRegion(RegionId.Lodz, "Łódź", BiomeType.Lowland, new Vector2(-200f, -700f), new Vector2(1300f, 1100f), 0.65f, 0.40f, 0.45f, 0.30f, 0, 8f);
            AddRegion(RegionId.Szczecin, "Szczecin", BiomeType.BalticCoast, new Vector2(-2800f, 1800f), new Vector2(1300f, 1200f), 0.40f, 0.35f, 0.30f, 0.50f, 0, 8f);
            AddRegion(RegionId.Lublin, "Lublin", BiomeType.Highlands, new Vector2(2300f, -900f), new Vector2(1400f, 1200f), 0.40f, 0.50f, 0.35f, 0.50f, 0, 8f);
            AddRegion(RegionId.Katowice, "Katowice", BiomeType.NeonRuins, new Vector2(-300f, -2500f), new Vector2(1200f, 1100f), 0.85f, 0.45f, 0.60f, 0.20f, 4, 8f);
            AddRegion(RegionId.Bialystok, "Białystok", BiomeType.PrimevalForest, new Vector2(2500f, 900f), new Vector2(1500f, 1300f), 0.30f, 0.70f, 0.35f, 0.90f, 0, 6f);
            AddRegion(RegionId.Rzeszow, "Rzeszów", BiomeType.Highlands, new Vector2(2100f, -2300f), new Vector2(1300f, 1100f), 0.35f, 0.50f, 0.30f, 0.55f, 2, 8f);
            AddRegion(RegionId.Torun, "Toruń", BiomeType.RiverValley, new Vector2(-600f, 1200f), new Vector2(1200f, 1100f), 0.45f, 0.45f, 0.25f, 0.50f, 0, 8f);
            AddRegion(RegionId.Bydgoszcz, "Bydgoszcz", BiomeType.RiverValley, new Vector2(-1300f, 1400f), new Vector2(1200f, 1100f), 0.40f, 0.35f, 0.25f, 0.55f, 0, 8f);
            AddRegion(RegionId.Opole, "Opole", BiomeType.Lowland, new Vector2(-1500f, -2100f), new Vector2(1100f, 1000f), 0.35f, 0.30f, 0.20f, 0.50f, 0, 9f);
            AddRegion(RegionId.Kielce, "Kielce", BiomeType.Highlands, new Vector2(1100f, -1400f), new Vector2(1200f, 1100f), 0.30f, 0.45f, 0.30f, 0.55f, 0, 8f);
            AddRegion(RegionId.Olsztyn, "Olsztyn", BiomeType.LakeDistrict, new Vector2(900f, 1900f), new Vector2(1500f, 1300f), 0.35f, 0.60f, 0.30f, 0.75f, 0, 6f);
            AddRegion(RegionId.Gorzow, "Gorzów Wielkopolski", BiomeType.Lowland, new Vector2(-2600f, 700f), new Vector2(1200f, 1100f), 0.30f, 0.30f, 0.25f, 0.55f, 0, 8f);
            AddRegion(RegionId.ZielonaGora, "Zielona Góra", BiomeType.Lowland, new Vector2(-2400f, -400f), new Vector2(1200f, 1100f), 0.30f, 0.40f, 0.25f, 0.60f, 0, 9f);
        }

        public RegionDefinition GetRegion(RegionId id)
        {
            RegionDefinition region;
            return _regions.TryGetValue(id, out region) ? region : null;
        }

        /// <summary>Region dla pozycji swiata. Najpierw prostokat granic, potem najblizszy srodek.</summary>
        public RegionDefinition GetRegionAtPosition(Vector3 worldPos)
        {
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
            {
                if (pair.Value.Contains(worldPos)) return pair.Value;
            }
            RegionDefinition nearest = null;
            float best = float.MaxValue;
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
            {
                float d = Vector2.Distance(new Vector2(worldPos.x, worldPos.z), pair.Value.center);
                if (d < best) { best = d; nearest = pair.Value; }
            }
            return nearest;
        }

        public List<RegionDefinition> GetSeismicRegions()
        {
            var list = new List<RegionDefinition>();
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
            {
                if (pair.Value.IsSeismic) list.Add(pair.Value);
            }
            return list;
        }

        public bool IsSafeRegion(RegionId id)
        {
            RegionDefinition region = GetRegion(id);
            return region == null || region.IsSafeFromEarthquakes;
        }

        /// <summary>Aktualny region gracza (CoreBridge.GetCurrentRegionName szuka CurrentRegion).</summary>
        public RegionId CurrentRegion
        {
            get { return _hasTrackedRegion ? _lastTrackedRegion : RegionId.BielskoBiala; }
        }

        /// <summary>Alias CurrentRegion.</summary>
        public RegionId PlayerRegion { get { return CurrentRegion; } }

        /// <summary>Sledzenie zmiany regionu gracza (wywolywane z Update / GameManager).</summary>
        public void TrackPlayerPosition(Vector3 worldPos)
        {
            RegionDefinition current = GetRegionAtPosition(worldPos);
            if (current == null) return;
            if (!_hasTrackedRegion)
            {
                _hasTrackedRegion = true;
                _lastTrackedRegion = current.id;
                return;
            }
            if (current.id != _lastTrackedRegion)
            {
                RegionId before = _lastTrackedRegion;
                _lastTrackedRegion = current.id;
                if (OnPlayerRegionChanged != null) OnPlayerRegionChanged.Invoke(before, current.id);
            }
        }

        // ---------- Drogi (32) ----------

        private void AddRoad(RegionId a, RegionId b, string name, bool highway)
        {
            _roads.Add(new RoadConnection(a, b, name, highway));
        }

        private void BuildRoads()
        {
            _roads.Clear();
            AddRoad(RegionId.BielskoBiala, RegionId.Katowice, "S1", true);
            AddRoad(RegionId.BielskoBiala, RegionId.Krakow, "DK52", false);
            AddRoad(RegionId.Katowice, RegionId.Krakow, "A4", true);
            AddRoad(RegionId.Katowice, RegionId.Opole, "A4", true);
            AddRoad(RegionId.Opole, RegionId.Wroclaw, "A4", true);
            AddRoad(RegionId.Wroclaw, RegionId.Poznan, "S5", true);
            AddRoad(RegionId.Wroclaw, RegionId.ZielonaGora, "S3", true);
            AddRoad(RegionId.ZielonaGora, RegionId.Gorzow, "S3", true);
            AddRoad(RegionId.Gorzow, RegionId.Szczecin, "S3", true);
            AddRoad(RegionId.Gorzow, RegionId.Poznan, "DK24", false);
            AddRoad(RegionId.Poznan, RegionId.Bydgoszcz, "DK10", false);
            AddRoad(RegionId.Poznan, RegionId.Lodz, "A2", true);
            AddRoad(RegionId.Lodz, RegionId.Warszawa, "A2", true);
            AddRoad(RegionId.Lodz, RegionId.Katowice, "A1", true);
            AddRoad(RegionId.Lodz, RegionId.Torun, "A1", true);
            AddRoad(RegionId.Torun, RegionId.Bydgoszcz, "DK10", false);
            AddRoad(RegionId.Torun, RegionId.Gdansk, "A1", true);
            AddRoad(RegionId.Bydgoszcz, RegionId.Gdansk, "S5", true);
            AddRoad(RegionId.Gdansk, RegionId.Olsztyn, "DK16", false);
            AddRoad(RegionId.Olsztyn, RegionId.Bialystok, "DK16", false);
            AddRoad(RegionId.Warszawa, RegionId.Bialystok, "S8", true);
            AddRoad(RegionId.Warszawa, RegionId.Olsztyn, "S7", true);
            AddRoad(RegionId.Warszawa, RegionId.Lublin, "S17", true);
            AddRoad(RegionId.Warszawa, RegionId.Kielce, "S7", true);
            AddRoad(RegionId.Kielce, RegionId.Krakow, "S7", true);
            AddRoad(RegionId.Kielce, RegionId.Lublin, "DK74", false);
            AddRoad(RegionId.Krakow, RegionId.Rzeszow, "A4", true);
            AddRoad(RegionId.Rzeszow, RegionId.Lublin, "S19", true);
            AddRoad(RegionId.Krakow, RegionId.Kielce, "DK7", false);
            AddRoad(RegionId.BielskoBiala, RegionId.Wroclaw, "DK46", false);
            AddRoad(RegionId.Szczecin, RegionId.Gdansk, "S6", true);
            AddRoad(RegionId.Poznan, RegionId.Torun, "DK15", false);
            // Razem: 32 drogi.
        }

        public List<RoadConnection> GetRoadsFrom(RegionId id)
        {
            var list = new List<RoadConnection>();
            for (int i = 0; i < _roads.Count; i++)
            {
                if (_roads[i].from == id || _roads[i].to == id) list.Add(_roads[i]);
            }
            return list;
        }

        public bool AreConnectedByRoad(RegionId a, RegionId b)
        {
            for (int i = 0; i < _roads.Count; i++)
            {
                if ((_roads[i].from == a && _roads[i].to == b) || (_roads[i].from == b && _roads[i].to == a))
                    return true;
            }
            return false;
        }

        // ---------- Portale ----------

        private void BuildPortals()
        {
            _portals.Clear();
            AddPortal(RegionId.BielskoBiala, RegionId.Warszawa, "Portal NEON: Bielsko-Biała → Warszawa");
            AddPortal(RegionId.Warszawa, RegionId.Gdansk, "Portal NEON: Warszawa → Gdańsk");
            AddPortal(RegionId.Krakow, RegionId.Wroclaw, "Portal NEON: Kraków → Wrocław");
            AddPortal(RegionId.Poznan, RegionId.Bialystok, "Portal NEON: Poznań → Białystok");
            AddPortal(RegionId.Gdansk, RegionId.Rzeszow, "Portal NEON: Gdańsk → Rzeszów");
        }

        private void AddPortal(RegionId from, RegionId to, string name)
        {
            RegionDefinition fromRegion = GetRegion(from);
            Vector3 pos = fromRegion != null ? fromRegion.Center3D(2f) + new Vector3(30f, 0f, 0f) : Vector3.zero;
            _portals.Add(new Portal(from, to, pos, name));
        }

        /// <summary>Teleport portalu (testy mapy / szybka podroz). Zwraca pozycje docelowa.</summary>
        public bool TryGetPortalDestination(RegionId from, out Vector3 destination)
        {
            destination = Vector3.zero;
            for (int i = 0; i < _portals.Count; i++)
            {
                if (_portals[i].from == from)
                {
                    RegionDefinition to = GetRegion(_portals[i].to);
                    if (to == null) return false;
                    destination = to.Center3D(2f);
                    return true;
                }
            }
            return false;
        }

        /// <summary>Czas obejscia swiata pieszo (obwod / predkosc marszu).</summary>
        public float PerimeterWalkTimeHours(float walkSpeedMps)
        {
            if (walkSpeedMps <= 0f) return PerimeterWalkHours;
            return PerimeterMeters / walkSpeedMps / 3600f;
        }
    }
}
