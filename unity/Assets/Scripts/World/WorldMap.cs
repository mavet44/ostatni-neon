// Last Neon - WorldMap.cs
// ARCHIPELAG Meta Universum: 19 regionow Polski na 7 wyspach rozdzielonych morzem.
// Swiat 7,5 x 7,5 km; zwiedzenie calego archipelagu ~5 h (lad + morze).
// Wyspy: Poludniowa (Bielsko-Biala, Katowice, Krakow, Rzeszow - gory),
// Centralna (Lodz, Warszawa), Zachodnia (Opole, Wroclaw, Zielona Gora, Poznan, Gorzow),
// Polnocna (Szczecin, Bydgoszcz, Torun, Gdansk - wybrzeze), Jezior (Olsztyn/Mazury),
// Puszczy (Bialystok), Wschodnia (Kielce, Lublin).
// Porty w kazdym regionie (morskie/rzeczne/kanalowe/jeziorne), trasy morskie
// (czas zalezy od odleglosci i pogody), mosty miedzy bliskimi wyspami,
// drogi tylko wewnatrz wysp, portale NEON-a jako rzadka alternatywa (blokowane zla karma).
// Sejsmika per region jak dotad: Krakow 5, Warszawa 7, Gdansk 3, Katowice 4, Rzeszow 2;
// Bielsko-Biala i Wroclaw bezpieczne - takze na wyspach czesciowo sejsmicznych.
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

    /// <summary>Wyspa archipelagu: elipsa ladu (srodek + promienie), regiony, opis.</summary>
    [Serializable]
    public class IslandDefinition
    {
        public IslandId id;
        public string displayName;
        public Vector2 center;      // srodek wyspy (x,z) w metrach swiata
        public Vector2 radii;       // promienie elipsy (x,z)
        public string description;
        public List<RegionId> regions = new List<RegionId>();

        /// <summary>Znormalizowana odleglosc od srodka elipsy: &lt;1 = lad, &gt;=1 = morze.</summary>
        public float NormalizedDistance(Vector2 worldXZ)
        {
            float dx = (worldXZ.x - center.x) / Mathf.Max(1f, radii.x);
            float dz = (worldXZ.y - center.y) / Mathf.Max(1f, radii.y);
            return Mathf.Sqrt(dx * dx + dz * dz);
        }

        public bool Contains(Vector2 worldXZ)
        {
            return NormalizedDistance(worldXZ) < 1f;
        }

        /// <summary>Punkt wybrzeza w kierunku dir (na granicy elipsy, mnoznik 0..1 w glab ladu).</summary>
        public Vector2 CoastPoint(Vector2 dir, float inset = 0.94f)
        {
            if (dir.sqrMagnitude < 0.0001f) dir = Vector2.up;
            dir.Normalize();
            float denom = Mathf.Sqrt((dir.x * dir.x) / (radii.x * radii.x) + (dir.y * dir.y) / (radii.y * radii.y));
            float t = denom <= 0f ? 0f : inset / denom;
            return center + dir * t;
        }

        /// <summary>
        /// Najblizszy punkt wybrzeza dla punktu (np. miasta): port lezy na brzegu najblizszym miastu.
        /// preferredDir rozstrzyga remisy (miasta w srodku wyspy: Olsztyn, Bialystok).
        /// </summary>
        public Vector2 NearestCoastPoint(Vector2 fromPoint, Vector2 preferredDir, float inset = 0.95f)
        {
            Vector2 best = CoastPoint(preferredDir, inset);
            float bestScore = float.MaxValue;
            int samples = 72;
            for (int i = 0; i < samples; i++)
            {
                float angle = (float)i / samples * Mathf.PI * 2f;
                Vector2 dir = new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
                Vector2 point = CoastPoint(dir, inset);
                float score = Vector2.Distance(point, fromPoint);
                if (preferredDir.sqrMagnitude > 0.01f)
                    score -= 120f * Vector2.Dot(dir, preferredDir.normalized);
                if (score < bestScore) { bestScore = score; best = point; }
            }
            return best;
        }

        /// <summary>Obwod wyspy (przyblizenie Ramanujana) - do szacunku czasu zwiedzania.</summary>
        public float PerimeterMeters()
        {
            float a = radii.x;
            float b = radii.y;
            float h = Mathf.Pow(a - b, 2f) / Mathf.Pow(a + b, 2f);
            return Mathf.PI * (a + b) * (1f + 3f * h / (10f + Mathf.Sqrt(4f - 3f * h)));
        }
    }

    public enum PortType
    {
        SeaPort = 0,    // port morski (Gdansk, Szczecin)
        RiverPort = 1,  // przystan rzeczna (Wisla / Odra / Warta / Narew)
        LakePort = 2,   // przystan jeziorna (Mazury)
        CanalPort = 3   // przystan kanalowa (miasta w glebi wysp)
    }

    /// <summary>Port / przystan regionu: budowa i kupno lodzi, naprawy, tablica ogloszen.</summary>
    [Serializable]
    public class PortDefinition
    {
        public string portId;           // np. "port_gdansk"
        public RegionId region;
        public IslandId island;
        public string displayName;
        public PortType portType;
        public Vector3 position;        // pozycja pomostu (y = poziom morza)
        public bool hasNoticeBoard = true; // tablica kontraktow lowcow nagrod

        public PortDefinition(string portId, RegionId region, IslandId island, string displayName, PortType portType, Vector3 position)
        {
            this.portId = portId;
            this.region = region;
            this.island = island;
            this.displayName = displayName;
            this.portType = portType;
            this.position = position;
        }
    }

    /// <summary>Trasa morska miedzy portami. Czas = odleglosc / predkosc lodzi * mnoznik pogody.</summary>
    [Serializable]
    public class SeaRoute
    {
        public string fromPortId;
        public string toPortId;
        public RegionId fromRegion;
        public RegionId toRegion;
        public string routeName;
        public float distanceMeters;
        public float dangerLevel; // 0..1 (otwarte morze / burze neonowe)

        public SeaRoute(string fromPortId, string toPortId, RegionId fromRegion, RegionId toRegion,
            string routeName, float distanceMeters, float dangerLevel)
        {
            this.fromPortId = fromPortId;
            this.toPortId = toPortId;
            this.fromRegion = fromRegion;
            this.toRegion = toRegion;
            this.routeName = routeName;
            this.distanceMeters = distanceMeters;
            this.dangerLevel = dangerLevel;
        }

        public bool Connects(string a, string b)
        {
            return (fromPortId == a && toPortId == b) || (fromPortId == b && toPortId == a);
        }

        public string OtherPort(string portId)
        {
            return fromPortId == portId ? toPortId : fromPortId;
        }
    }

    /// <summary>Most miedzy bliskimi wyspami (przejscie piesze / drogowe nad ciesnina).</summary>
    [Serializable]
    public class BridgeConnection
    {
        public RegionId fromRegion;
        public RegionId toRegion;
        public string bridgeName;
        public Vector3 fromPoint; // przyczolek na wyspie A
        public Vector3 toPoint;   // przyczolek na wyspie B

        public BridgeConnection(RegionId fromRegion, RegionId toRegion, string bridgeName, Vector3 fromPoint, Vector3 toPoint)
        {
            this.fromRegion = fromRegion;
            this.toRegion = toRegion;
            this.bridgeName = bridgeName;
            this.fromPoint = fromPoint;
            this.toPoint = toPoint;
        }

        public float LengthMeters { get { return Vector3.Distance(fromPoint, toPoint); } }
        public Vector3 Midpoint { get { return (fromPoint + toPoint) * 0.5f; } }
    }

    /// <summary>
    /// Jedno zrodlo prawdy o ksztalcie archipelagu (uzywane przez WorldMap,
    /// TerrainBiomes i minimapę - bez potrzeby instancji MonoBehaviour).
    /// </summary>
    public static class ArchipelagoData
    {
        public static readonly IslandDefinition[] Islands =
        {
            new IslandDefinition { id = IslandId.Poludniowa, displayName = "Wyspa Południowa",
                center = new Vector2(0f, -2680f), radii = new Vector2(1980f, 790f),
                description = "Góry i wyżyny południa: Beskidy, Tatry i neonowe ruiny Katowic.",
                regions = new List<RegionId> { RegionId.BielskoBiala, RegionId.Katowice, RegionId.Krakow, RegionId.Rzeszow } },
            new IslandDefinition { id = IslandId.Centralna, displayName = "Wyspa Centralna",
                center = new Vector2(250f, -250f), radii = new Vector2(1200f, 720f),
                description = "Serce archipelagu: Warszawa nad Wisłą i Łódź na kanale.",
                regions = new List<RegionId> { RegionId.Lodz, RegionId.Warszawa } },
            new IslandDefinition { id = IslandId.Zachodnia, displayName = "Wyspa Zachodnia",
                center = new Vector2(-2250f, -450f), radii = new Vector2(1020f, 1500f),
                description = "Długa wyspa Odry i Warty: Wrocław, Poznań i bezpieczne doliny zachodu.",
                regions = new List<RegionId> { RegionId.Opole, RegionId.Wroclaw, RegionId.ZielonaGora, RegionId.Poznan, RegionId.Gorzow } },
            new IslandDefinition { id = IslandId.Polnocna, displayName = "Wyspa Północna",
                center = new Vector2(-950f, 2500f), radii = new Vector2(2000f, 750f),
                description = "Wybrzeże Bałtyku: Gdańsk, Szczecin i miasta dolnej Wisły.",
                regions = new List<RegionId> { RegionId.Szczecin, RegionId.Bydgoszcz, RegionId.Torun, RegionId.Gdansk } },
            new IslandDefinition { id = IslandId.Jezior, displayName = "Wyspa Jezior",
                center = new Vector2(1900f, 2300f), radii = new Vector2(720f, 580f),
                description = "Mazury: tysiąc jezior, runiczne świetliki i cisza nad wodą.",
                regions = new List<RegionId> { RegionId.Olsztyn } },
            new IslandDefinition { id = IslandId.Puszczy, displayName = "Wyspa Puszczy",
                center = new Vector2(2650f, 550f), radii = new Vector2(740f, 740f),
                description = "Puszcza Białowieska: pradawny las, który porasta ruiny cywilizacji.",
                regions = new List<RegionId> { RegionId.Bialystok } },
            new IslandDefinition { id = IslandId.Wschodnia, displayName = "Wyspa Wschodnia",
                center = new Vector2(2150f, -1250f), radii = new Vector2(900f, 850f),
                description = "Wyżyny wschodu: Kielce i Lublin między rzekami a lasem.",
                regions = new List<RegionId> { RegionId.Kielce, RegionId.Lublin } }
        };

        public static IslandDefinition GetIsland(IslandId id)
        {
            for (int i = 0; i < Islands.Length; i++)
                if (Islands[i].id == id) return Islands[i];
            return null;
        }

        /// <summary>Wyspa dla punktu (null = otwarte morze).</summary>
        public static IslandDefinition IslandAt(Vector2 worldXZ)
        {
            IslandDefinition best = null;
            float bestDist = 1f;
            for (int i = 0; i < Islands.Length; i++)
            {
                float d = Islands[i].NormalizedDistance(worldXZ);
                if (d < bestDist) { bestDist = d; best = Islands[i]; }
            }
            return best;
        }

        public static bool IsSea(Vector2 worldXZ)
        {
            return IslandAt(worldXZ) == null;
        }

        /// <summary>
        /// Maska ladu 0..1: 1 = gleba wyspy, 0 = dno morza, pas przejsciowy = wybrzeze/plaza.
        /// Katowy szum ksztaltuje zatoki i polwyspy, zeby wybrzeza nie byly idealnymi elipsami.
        /// </summary>
        public static float IslandMask(Vector2 worldXZ, int seed)
        {
            IslandDefinition island = IslandAt(worldXZ);
            if (island == null)
            {
                // Poza elipsami: sprawdz, czy punkt nie lezy w zatoce/za polwyspem bliskiej wyspy.
                float nearest = float.MaxValue;
                IslandDefinition nearIsland = null;
                for (int i = 0; i < Islands.Length; i++)
                {
                    float d = Islands[i].NormalizedDistance(worldXZ);
                    if (d < nearest) { nearest = d; nearIsland = Islands[i]; }
                }
                if (nearIsland == null || nearest > 1.35f) return 0f;
                island = nearIsland;
            }
            float dist = island.NormalizedDistance(worldXZ);
            // Zatoki: promien wyspy faluje wg kata (deterministyczny szum Perlina).
            Vector2 rel = worldXZ - island.center;
            float angle = Mathf.Atan2(rel.y, rel.x);
            float bayNoise = Mathf.PerlinNoise(Mathf.Cos(angle) * 2.3f + seed * 0.01f, Mathf.Sin(angle) * 2.3f + seed * 0.01f);
            float coastWarp = Mathf.Lerp(0.88f, 1.05f, bayNoise); // <1 zatoka, >1 polwysep
            float warped = dist / coastWarp;
            // Pas wybrzeza: maska rosnie od 0 na granicy do 1 w glebi ladu.
            return Mathf.Clamp01((1f - warped) / 0.18f);
        }

        /// <summary>Odleglosc do najblizszego wybrzeza (metry, przyblizenie): 0 na granicy elipsy.</summary>
        public static float DistanceToCoast(Vector2 worldXZ)
        {
            float best = float.MaxValue;
            for (int i = 0; i < Islands.Length; i++)
            {
                float d = Islands[i].NormalizedDistance(worldXZ);
                float meters = Mathf.Abs(d - 1f) * Mathf.Min(Islands[i].radii.x, Islands[i].radii.y);
                if (meters < best) best = meters;
            }
            return best;
        }
    }

    public class WorldMap : MonoBehaviour
    {
        public float WorldSizeMeters { get { return WorldConstants.WorldSizeMeters; } }
        public float PerimeterMeters { get { return WorldConstants.WorldPerimeterMeters; } }
        public float PerimeterWalkHours { get { return WorldConstants.PerimeterWalkHours; } }

        private readonly Dictionary<RegionId, RegionDefinition> _regions = new Dictionary<RegionId, RegionDefinition>();
        private readonly Dictionary<IslandId, IslandDefinition> _islands = new Dictionary<IslandId, IslandDefinition>();
        private readonly List<PortDefinition> _ports = new List<PortDefinition>();
        private readonly List<SeaRoute> _seaRoutes = new List<SeaRoute>();
        private readonly List<BridgeConnection> _bridges = new List<BridgeConnection>();
        private readonly List<RoadConnection> _roads = new List<RoadConnection>();
        private readonly List<Portal> _portals = new List<Portal>();

        public IReadOnlyDictionary<RegionId, RegionDefinition> Regions { get { return _regions; } }
        public IReadOnlyDictionary<IslandId, IslandDefinition> Islands { get { return _islands; } }
        public IReadOnlyList<PortDefinition> Ports { get { return _ports; } }
        public IReadOnlyList<SeaRoute> SeaRoutes { get { return _seaRoutes; } }
        public IReadOnlyList<BridgeConnection> Bridges { get { return _bridges; } }
        public IReadOnlyList<RoadConnection> Roads { get { return _roads; } }
        public IReadOnlyList<Portal> Portals { get { return _portals; } }

        public event Action<RegionId, RegionId> OnPlayerRegionChanged; // stara, nowa
        public event Action<IslandId, IslandId> OnPlayerIslandChanged; // stara, nowa (tylko na ladzie)
        public event Action OnPlayerEnteredSea;
        public event Action OnPlayerReachedLand;

        private RegionId _lastTrackedRegion;
        private bool _hasTrackedRegion;
        private IslandId _lastTrackedIsland;
        private bool _hasTrackedIsland;

        /// <summary>Czy gracz jest teraz na morzu (poza ladem wysp).</summary>
        public bool IsPlayerAtSea { get; private set; }

        private void Awake()
        {
            BuildIslands();
            BuildRegions();
            BuildPorts();
            BuildSeaRoutes();
            BuildBridges();
            BuildRoads();
            BuildPortals();
        }

        // ---------- Wyspy ----------

        private void BuildIslands()
        {
            _islands.Clear();
            for (int i = 0; i < ArchipelagoData.Islands.Length; i++)
                _islands[ArchipelagoData.Islands[i].id] = ArchipelagoData.Islands[i];
        }

        public IslandDefinition GetIsland(IslandId id)
        {
            IslandDefinition island;
            return _islands.TryGetValue(id, out island) ? island : null;
        }

        public IslandDefinition GetIslandAtPosition(Vector3 worldPos)
        {
            return ArchipelagoData.IslandAt(new Vector2(worldPos.x, worldPos.z));
        }

        public bool IsSeaAtPosition(Vector3 worldPos)
        {
            return ArchipelagoData.IsSea(new Vector2(worldPos.x, worldPos.z));
        }

        /// <summary>Biezaca wyspa gracza (ostatnia ladowa; na morzu zwraca ostatnia wyspe).</summary>
        public IslandId CurrentIsland
        {
            get { return _hasTrackedIsland ? _lastTrackedIsland : IslandId.Poludniowa; }
        }

        // ---------- Regiony ----------

        private void AddRegion(RegionId id, string name, IslandId island, BiomeType biome, Vector2 center, Vector2 size,
            float neon, float magic, float danger, float vegetation, int seismic, float tempC)
        {
            _regions[id] = new RegionDefinition
            {
                id = id,
                displayName = name,
                island = island,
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
            // Swiat: x,z w zakresie -3750..3750 (7,5 km). Regiony leza na wyspach ArchipelagoData.
            // Sejsmiczne: Krakow 5, Warszawa 7, Gdansk 3, Katowice 4, Rzeszow 2.
            // BielskoBiala i Wroclaw: 0 - zawsze bezpieczne, takze na wyspach czesciowo sejsmicznych.
            // Wyspa Poludniowa (gory)
            AddRegion(RegionId.BielskoBiala, "Bielsko-Biała", IslandId.Poludniowa, BiomeType.Mountains, new Vector2(-1150f, -2800f), new Vector2(950f, 650f), 0.35f, 0.45f, 0.20f, 0.70f, 0, 8f);
            AddRegion(RegionId.Katowice, "Katowice", IslandId.Poludniowa, BiomeType.NeonRuins, new Vector2(-420f, -2380f), new Vector2(820f, 600f), 0.85f, 0.45f, 0.60f, 0.20f, 4, 8f);
            AddRegion(RegionId.Krakow, "Kraków", IslandId.Poludniowa, BiomeType.Highlands, new Vector2(420f, -2520f), new Vector2(920f, 640f), 0.55f, 0.65f, 0.40f, 0.45f, 5, 9f);
            AddRegion(RegionId.Rzeszow, "Rzeszów", IslandId.Poludniowa, BiomeType.Highlands, new Vector2(1350f, -2720f), new Vector2(880f, 600f), 0.35f, 0.50f, 0.30f, 0.55f, 2, 8f);
            // Wyspa Centralna
            AddRegion(RegionId.Lodz, "Łódź", IslandId.Centralna, BiomeType.Lowland, new Vector2(-380f, -520f), new Vector2(850f, 620f), 0.65f, 0.40f, 0.45f, 0.30f, 0, 8f);
            AddRegion(RegionId.Warszawa, "Warszawa", IslandId.Centralna, BiomeType.Lowland, new Vector2(780f, -120f), new Vector2(950f, 680f), 0.80f, 0.55f, 0.55f, 0.35f, 7, 8f);
            // Wyspa Zachodnia
            AddRegion(RegionId.Opole, "Opole", IslandId.Zachodnia, BiomeType.Lowland, new Vector2(-1850f, -1550f), new Vector2(700f, 520f), 0.35f, 0.30f, 0.20f, 0.50f, 0, 9f);
            AddRegion(RegionId.Wroclaw, "Wrocław", IslandId.Zachodnia, BiomeType.Lowland, new Vector2(-2250f, -1000f), new Vector2(850f, 600f), 0.50f, 0.40f, 0.30f, 0.50f, 0, 9f);
            AddRegion(RegionId.ZielonaGora, "Zielona Góra", IslandId.Zachodnia, BiomeType.Lowland, new Vector2(-2650f, -550f), new Vector2(800f, 580f), 0.30f, 0.40f, 0.25f, 0.60f, 0, 9f);
            AddRegion(RegionId.Poznan, "Poznań", IslandId.Zachodnia, BiomeType.Lowland, new Vector2(-2150f, 250f), new Vector2(880f, 620f), 0.45f, 0.35f, 0.30f, 0.45f, 0, 8f);
            AddRegion(RegionId.Gorzow, "Gorzów Wielkopolski", IslandId.Zachodnia, BiomeType.Lowland, new Vector2(-2400f, 750f), new Vector2(800f, 580f), 0.30f, 0.30f, 0.25f, 0.55f, 0, 8f);
            // Wyspa Polnocna (wybrzeze)
            AddRegion(RegionId.Szczecin, "Szczecin", IslandId.Polnocna, BiomeType.BalticCoast, new Vector2(-2450f, 2300f), new Vector2(850f, 600f), 0.40f, 0.35f, 0.30f, 0.50f, 0, 8f);
            AddRegion(RegionId.Bydgoszcz, "Bydgoszcz", IslandId.Polnocna, BiomeType.RiverValley, new Vector2(-1350f, 2350f), new Vector2(820f, 580f), 0.40f, 0.35f, 0.25f, 0.55f, 0, 8f);
            AddRegion(RegionId.Torun, "Toruń", IslandId.Polnocna, BiomeType.RiverValley, new Vector2(-550f, 2050f), new Vector2(800f, 560f), 0.45f, 0.45f, 0.25f, 0.50f, 0, 8f);
            AddRegion(RegionId.Gdansk, "Gdańsk", IslandId.Polnocna, BiomeType.BalticCoast, new Vector2(350f, 2620f), new Vector2(920f, 620f), 0.60f, 0.50f, 0.35f, 0.40f, 3, 7f);
            // Wyspa Jezior (Mazury)
            AddRegion(RegionId.Olsztyn, "Olsztyn", IslandId.Jezior, BiomeType.LakeDistrict, new Vector2(1900f, 2300f), new Vector2(1050f, 800f), 0.35f, 0.60f, 0.30f, 0.75f, 0, 6f);
            // Wyspa Puszczy
            AddRegion(RegionId.Bialystok, "Białystok", IslandId.Puszczy, BiomeType.PrimevalForest, new Vector2(2650f, 550f), new Vector2(1100f, 850f), 0.30f, 0.70f, 0.35f, 0.90f, 0, 6f);
            // Wyspa Wschodnia
            AddRegion(RegionId.Kielce, "Kielce", IslandId.Wschodnia, BiomeType.Highlands, new Vector2(1500f, -1500f), new Vector2(850f, 600f), 0.30f, 0.45f, 0.30f, 0.55f, 0, 8f);
            AddRegion(RegionId.Lublin, "Lublin", IslandId.Wschodnia, BiomeType.Highlands, new Vector2(2400f, -900f), new Vector2(900f, 620f), 0.40f, 0.50f, 0.35f, 0.50f, 0, 8f);
        }

        public RegionDefinition GetRegion(RegionId id)
        {
            RegionDefinition region;
            return _regions.TryGetValue(id, out region) ? region : null;
        }

        public List<RegionDefinition> GetRegionsOnIsland(IslandId island)
        {
            var list = new List<RegionDefinition>();
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
                if (pair.Value.island == island) list.Add(pair.Value);
            return list;
        }

        /// <summary>
        /// Region ladowy dla pozycji: null na otwartym morzu.
        /// Najpierw prostokat granic regionu na tej samej wyspie, potem najblizszy srodek tej wyspy.
        /// </summary>
        public RegionDefinition GetLandRegionAtPosition(Vector3 worldPos)
        {
            IslandDefinition island = GetIslandAtPosition(worldPos);
            if (island == null) return null;
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
            {
                if (pair.Value.island == island.id && pair.Value.Contains(worldPos)) return pair.Value;
            }
            RegionDefinition nearest = null;
            float best = float.MaxValue;
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _regions)
            {
                if (pair.Value.island != island.id) continue;
                float d = Vector2.Distance(new Vector2(worldPos.x, worldPos.z), pair.Value.center);
                if (d < best) { best = d; nearest = pair.Value; }
            }
            return nearest;
        }

        /// <summary>
        /// Region dla pozycji swiata (zgodnosc wsteczna): na ladzie jak GetLandRegionAtPosition,
        /// na morzu najblizszy region (systemy starsze oczekuja nie-null).
        /// </summary>
        public RegionDefinition GetRegionAtPosition(Vector3 worldPos)
        {
            RegionDefinition land = GetLandRegionAtPosition(worldPos);
            if (land != null) return land;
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

        /// <summary>Sledzenie zmiany regionu/wyspy gracza oraz wejscia na morze (wywolywane z GameManager).</summary>
        public void TrackPlayerPosition(Vector3 worldPos)
        {
            IslandDefinition island = GetIslandAtPosition(worldPos);
            bool atSea = island == null;
            if (atSea != IsPlayerAtSea)
            {
                IsPlayerAtSea = atSea;
                if (atSea) { if (OnPlayerEnteredSea != null) OnPlayerEnteredSea.Invoke(); }
                else if (OnPlayerReachedLand != null) OnPlayerReachedLand.Invoke();
            }
            if (atSea) return; // na morzu region/wyspa zostaja ostatnie ladowe

            if (!_hasTrackedIsland)
            {
                _hasTrackedIsland = true;
                _lastTrackedIsland = island.id;
            }
            else if (island.id != _lastTrackedIsland)
            {
                IslandId beforeIsland = _lastTrackedIsland;
                _lastTrackedIsland = island.id;
                if (OnPlayerIslandChanged != null) OnPlayerIslandChanged.Invoke(beforeIsland, island.id);
            }

            RegionDefinition current = GetLandRegionAtPosition(worldPos);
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

        // ---------- Porty ----------

        private void AddPort(RegionId region, string name, PortType type, Vector2 coastDir)
        {
            RegionDefinition def = GetRegion(region);
            if (def == null) return;
            IslandDefinition island = GetIsland(def.island);
            // Port na wybrzezu najblizszym miastu (coastDir = preferencja dla miast srodkowych wyspy).
            Vector2 coast = island != null ? island.NearestCoastPoint(def.center, coastDir, 0.95f) : def.center;
            Vector3 pos = new Vector3(coast.x, WorldConstants.SeaLevelMeters, coast.y);
            _ports.Add(new PortDefinition("port_" + region.ToString().ToLowerInvariant(), region, def.island, name, type, pos));
        }

        private void BuildPorts()
        {
            _ports.Clear();
            // Kierunek wybrzeza: od srodka wyspy przez miasto ku morzu (przystan na brzegu).
            AddPort(RegionId.BielskoBiala, "Przystań Bielsko-Biała (Biała)", PortType.RiverPort, new Vector2(-1f, -0.4f));
            AddPort(RegionId.Katowice, "Port Kanałowy Katowice", PortType.CanalPort, new Vector2(-0.6f, 0.8f));
            AddPort(RegionId.Krakow, "Port Kraków (Wisła)", PortType.RiverPort, new Vector2(0.4f, 1f));
            AddPort(RegionId.Rzeszow, "Przystań Rzeszów (Wisłok)", PortType.RiverPort, new Vector2(1f, -0.3f));
            AddPort(RegionId.Lodz, "Port Kanałowy Łódź", PortType.CanalPort, new Vector2(-1f, -0.2f));
            AddPort(RegionId.Warszawa, "Port Warszawa (Wisła)", PortType.RiverPort, new Vector2(0.8f, 0.5f));
            AddPort(RegionId.Opole, "Przystań Opole (Odra)", PortType.RiverPort, new Vector2(-0.2f, -1f));
            AddPort(RegionId.Wroclaw, "Port Wrocław (Odra)", PortType.RiverPort, new Vector2(-0.8f, -0.4f));
            AddPort(RegionId.ZielonaGora, "Przystań Zielona Góra (Odra)", PortType.RiverPort, new Vector2(-1f, 0.1f));
            AddPort(RegionId.Poznan, "Port Poznań (Warta)", PortType.RiverPort, new Vector2(0.3f, 0.7f));
            AddPort(RegionId.Gorzow, "Przystań Gorzów (Warta)", PortType.RiverPort, new Vector2(-0.3f, 1f));
            AddPort(RegionId.Szczecin, "Port Szczecin", PortType.SeaPort, new Vector2(-1f, 0.2f));
            AddPort(RegionId.Bydgoszcz, "Przystań Bydgoszcz (Brda)", PortType.RiverPort, new Vector2(-0.4f, -1f));
            AddPort(RegionId.Torun, "Przystań Toruń (Wisła)", PortType.RiverPort, new Vector2(0.2f, -1f));
            AddPort(RegionId.Gdansk, "Port Gdańsk", PortType.SeaPort, new Vector2(0.4f, 1f));
            AddPort(RegionId.Olsztyn, "Port Olsztyn (Mazury)", PortType.LakePort, new Vector2(0.3f, 1f));
            AddPort(RegionId.Bialystok, "Przystań Białystok (Narew)", PortType.RiverPort, new Vector2(-1f, 0.2f));
            AddPort(RegionId.Kielce, "Przystań Kielce", PortType.CanalPort, new Vector2(-0.7f, -0.7f));
            AddPort(RegionId.Lublin, "Przystań Lublin (Wieprz)", PortType.RiverPort, new Vector2(0.7f, 0.6f));
        }

        public PortDefinition GetPort(RegionId region)
        {
            for (int i = 0; i < _ports.Count; i++)
                if (_ports[i].region == region) return _ports[i];
            return null;
        }

        public PortDefinition GetPortById(string portId)
        {
            for (int i = 0; i < _ports.Count; i++)
                if (_ports[i].portId == portId) return _ports[i];
            return null;
        }

        public PortDefinition GetNearestPort(Vector3 worldPos, float maxDistance = float.MaxValue)
        {
            PortDefinition best = null;
            float bestDist = maxDistance;
            for (int i = 0; i < _ports.Count; i++)
            {
                float d = Vector3.Distance(worldPos, _ports[i].position);
                if (d < bestDist) { bestDist = d; best = _ports[i]; }
            }
            return best;
        }

        public List<PortDefinition> GetPortsOnIsland(IslandId island)
        {
            var list = new List<PortDefinition>();
            for (int i = 0; i < _ports.Count; i++)
                if (_ports[i].island == island) list.Add(_ports[i]);
            return list;
        }

        // ---------- Trasy morskie ----------

        private void AddSeaRoute(RegionId a, RegionId b, string name, float danger)
        {
            PortDefinition pa = GetPort(a);
            PortDefinition pb = GetPort(b);
            if (pa == null || pb == null) return;
            float distance = Vector3.Distance(pa.position, pb.position);
            _seaRoutes.Add(new SeaRoute(pa.portId, pb.portId, a, b, name, distance, danger));
        }

        private void BuildSeaRoutes()
        {
            _seaRoutes.Clear();
            // Miedzy wyspami (glowne szlaki)
            AddSeaRoute(RegionId.Katowice, RegionId.Lodz, "Cieśnina Śląska", 0.25f);
            AddSeaRoute(RegionId.Poznan, RegionId.Lodz, "Szlak Warty", 0.20f);
            AddSeaRoute(RegionId.Gorzow, RegionId.Szczecin, "Szlak Odry Północnej", 0.30f);
            AddSeaRoute(RegionId.Poznan, RegionId.Bydgoszcz, "Kanał Bydgoski", 0.20f);
            AddSeaRoute(RegionId.Torun, RegionId.Warszawa, "Wisła Środkowa", 0.25f);
            AddSeaRoute(RegionId.Warszawa, RegionId.Gdansk, "Szlak Wisły (ekspres)", 0.35f);
            AddSeaRoute(RegionId.Gdansk, RegionId.Olsztyn, "Zatoka Mazurska", 0.30f);
            AddSeaRoute(RegionId.Olsztyn, RegionId.Bialystok, "Szlak Narwi", 0.35f);
            AddSeaRoute(RegionId.Olsztyn, RegionId.Warszawa, "Szlak Mazurski", 0.30f);
            AddSeaRoute(RegionId.Warszawa, RegionId.Bialystok, "Szlak Podlaski", 0.30f);
            AddSeaRoute(RegionId.Warszawa, RegionId.Lublin, "Szlak Wschodni", 0.25f);
            AddSeaRoute(RegionId.Bialystok, RegionId.Lublin, "Szlak Bugu", 0.35f);
            AddSeaRoute(RegionId.Kielce, RegionId.Krakow, "Cieśnina Świętokrzyska", 0.30f);
            AddSeaRoute(RegionId.Lublin, RegionId.Rzeszow, "Szlak Sanu", 0.30f);
            AddSeaRoute(RegionId.Krakow, RegionId.Warszawa, "Wisła Południowa", 0.35f);
            // Wzdluz wybrzezy tej samej wyspy (krotkie hopsy)
            AddSeaRoute(RegionId.BielskoBiala, RegionId.Katowice, "Kanał Biała–Katowice", 0.10f);
            AddSeaRoute(RegionId.Krakow, RegionId.Rzeszow, "Wisła i Wisłok", 0.15f);
            AddSeaRoute(RegionId.Wroclaw, RegionId.Poznan, "Odra–Warta", 0.15f);
            AddSeaRoute(RegionId.Poznan, RegionId.Gorzow, "Warta Dolna", 0.15f);
            AddSeaRoute(RegionId.Szczecin, RegionId.Gdansk, "Szlak Bałtycki", 0.30f);
            AddSeaRoute(RegionId.Gdansk, RegionId.Torun, "Wisła Dolna", 0.20f);
            AddSeaRoute(RegionId.Bydgoszcz, RegionId.Torun, "Brda–Wisła", 0.10f);
        }

        public List<SeaRoute> GetSeaRoutesFrom(string portId)
        {
            var list = new List<SeaRoute>();
            for (int i = 0; i < _seaRoutes.Count; i++)
                if (_seaRoutes[i].fromPortId == portId || _seaRoutes[i].toPortId == portId) list.Add(_seaRoutes[i]);
            return list;
        }

        public SeaRoute FindSeaRoute(string fromPortId, string toPortId)
        {
            for (int i = 0; i < _seaRoutes.Count; i++)
                if (_seaRoutes[i].Connects(fromPortId, toPortId)) return _seaRoutes[i];
            return null;
        }

        /// <summary>Sciezka tras morskich miedzy portami (BFS; pusta lista = brak polaczenia).</summary>
        public List<SeaRoute> FindSeaPath(string fromPortId, string toPortId)
        {
            var path = new List<SeaRoute>();
            if (string.IsNullOrEmpty(fromPortId) || string.IsNullOrEmpty(toPortId) || fromPortId == toPortId) return path;
            var cameFrom = new Dictionary<string, SeaRoute>();
            var queue = new Queue<string>();
            queue.Enqueue(fromPortId);
            cameFrom[fromPortId] = null;
            while (queue.Count > 0)
            {
                string current = queue.Dequeue();
                if (current == toPortId) break;
                List<SeaRoute> routes = GetSeaRoutesFrom(current);
                for (int i = 0; i < routes.Count; i++)
                {
                    string next = routes[i].OtherPort(current);
                    if (cameFrom.ContainsKey(next)) continue;
                    cameFrom[next] = routes[i];
                    queue.Enqueue(next);
                }
            }
            if (!cameFrom.ContainsKey(toPortId)) return path;
            string cursor = toPortId;
            while (cursor != fromPortId)
            {
                SeaRoute route = cameFrom[cursor];
                if (route == null) break;
                path.Add(route);
                cursor = route.OtherPort(cursor);
            }
            path.Reverse();
            return path;
        }

        /// <summary>Mnoznik czasu podrozy morskiej wg pogody (deszcz i burze spowalniaja).</summary>
        public static float WeatherTravelMultiplier(WeatherType weather)
        {
            switch (weather)
            {
                case WeatherType.Drizzle: return 1.10f;
                case WeatherType.Rain: return 1.25f;
                case WeatherType.Snow: return 1.40f;
                case WeatherType.NeonStorm: return 1.80f;
                default: return 1f;
            }
        }

        /// <summary>Czas trasy w minutach czasu rzeczywistego gry (predkosc lodzi w m/s).</summary>
        public static float RouteTravelMinutes(SeaRoute route, float boatSpeedMps, WeatherType weather)
        {
            if (route == null || boatSpeedMps <= 0f) return 0f;
            return route.distanceMeters / boatSpeedMps / 60f * WeatherTravelMultiplier(weather);
        }

        public float SeaPathTravelMinutes(List<SeaRoute> path, float boatSpeedMps, WeatherType weather)
        {
            float total = 0f;
            if (path == null) return total;
            for (int i = 0; i < path.Count; i++) total += RouteTravelMinutes(path[i], boatSpeedMps, weather);
            return total;
        }

        // ---------- Mosty ----------

        private void BuildBridges()
        {
            _bridges.Clear();
            // Przyczolki w najwezszych miejscach ciesnin (zweryfikowane geometrycznie).
            _bridges.Add(new BridgeConnection(RegionId.Opole, RegionId.Katowice, "Most A4 nad Cieśniną Śląską",
                new Vector3(-1879f, 2f, -1799f), new Vector3(-1592f, 2f, -2251f)));
            _bridges.Add(new BridgeConnection(RegionId.Warszawa, RegionId.Kielce, "Most Wisły Południowej",
                new Vector3(1278f, 2f, -578f), new Vector3(1481f, 2f, -720f)));
            _bridges.Add(new BridgeConnection(RegionId.Gdansk, RegionId.Olsztyn, "Most Mazurski",
                new Vector3(985f, 2f, 2449f), new Vector3(1217f, 2f, 2417f)));
        }

        public BridgeConnection GetBridgeBetween(RegionId a, RegionId b)
        {
            for (int i = 0; i < _bridges.Count; i++)
            {
                if ((_bridges[i].fromRegion == a && _bridges[i].toRegion == b)
                    || (_bridges[i].fromRegion == b && _bridges[i].toRegion == a)) return _bridges[i];
            }
            return null;
        }

        public bool AreConnectedByBridge(RegionId a, RegionId b)
        {
            return GetBridgeBetween(a, b) != null;
        }

        // ---------- Drogi (tylko wewnatrz wysp; miedzy wyspami morze i mosty) ----------

        private void AddRoad(RegionId a, RegionId b, string name, bool highway)
        {
            RegionDefinition ra = GetRegion(a);
            RegionDefinition rb = GetRegion(b);
            if (ra == null || rb == null || ra.island != rb.island) return; // drogi nie przekraczaja morza
            _roads.Add(new RoadConnection(a, b, name, highway));
        }

        private void BuildRoads()
        {
            _roads.Clear();
            // Wyspa Poludniowa
            AddRoad(RegionId.BielskoBiala, RegionId.Katowice, "S1", true);
            AddRoad(RegionId.BielskoBiala, RegionId.Krakow, "DK52", false);
            AddRoad(RegionId.Katowice, RegionId.Krakow, "A4", true);
            AddRoad(RegionId.Krakow, RegionId.Rzeszow, "A4", true);
            // Wyspa Centralna
            AddRoad(RegionId.Lodz, RegionId.Warszawa, "A2", true);
            // Wyspa Zachodnia
            AddRoad(RegionId.Opole, RegionId.Wroclaw, "A4", true);
            AddRoad(RegionId.Wroclaw, RegionId.ZielonaGora, "S3", true);
            AddRoad(RegionId.Wroclaw, RegionId.Poznan, "S5", true);
            AddRoad(RegionId.ZielonaGora, RegionId.Gorzow, "S3", true);
            AddRoad(RegionId.Gorzow, RegionId.Poznan, "DK24", false);
            // Wyspa Polnocna
            AddRoad(RegionId.Szczecin, RegionId.Gdansk, "S6", true);
            AddRoad(RegionId.Bydgoszcz, RegionId.Torun, "DK10", false);
            AddRoad(RegionId.Torun, RegionId.Gdansk, "A1", true);
            AddRoad(RegionId.Bydgoszcz, RegionId.Gdansk, "S5", true);
            // Wyspa Wschodnia
            AddRoad(RegionId.Kielce, RegionId.Lublin, "DK74", false);
            // Razem: 15 drog ladowych + 3 mosty + 22 trasy morskie.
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

        /// <summary>Czy miedzy regionami da sie przejsc pieszo (ta sama wyspa: droga; rozne: most).</summary>
        public bool CanWalkBetween(RegionId a, RegionId b)
        {
            RegionDefinition ra = GetRegion(a);
            RegionDefinition rb = GetRegion(b);
            if (ra == null || rb == null) return false;
            if (ra.island == rb.island) return true;
            return AreConnectedByBridge(a, b);
        }

        // ---------- Portale NEON-a (rzadka alternatywa; zla karma zamyka portale) ----------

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

        /// <summary>
        /// Teleport portalu. Portale NEON-a sa rzadkie i kaprysne: zla karma gracza
        /// (KarmaSystem.PortalsOpen == false) zamyka je do czasu odkupienia.
        /// </summary>
        public bool TryGetPortalDestination(RegionId from, out Vector3 destination)
        {
            destination = Vector3.zero;
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null && !karma.PortalsOpen) return false;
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

        // ---------- Skala swiata ----------

        /// <summary>Czas obejscia swiata pieszo (obwod / predkosc marszu) - miara historyczna.</summary>
        public float PerimeterWalkTimeHours(float walkSpeedMps)
        {
            if (walkSpeedMps <= 0f) return PerimeterWalkHours;
            return PerimeterMeters / walkSpeedMps / 3600f;
        }

        /// <summary>
        /// Szacunek zwiedzenia calego archipelagu: obejscie wybrzezy wysp pieszo
        /// + przeplyniecie tras miedzy wyspami zaglowka. Projektowo ~5 h.
        /// </summary>
        public float ApproxArchipelagoTourHours(float walkSpeedMps = 1.67f, float boatSpeedMps = 6f)
        {
            float landMeters = 0f;
            foreach (KeyValuePair<IslandId, IslandDefinition> pair in _islands)
                landMeters += pair.Value.PerimeterMeters() * 0.45f; // wybrzeza + przejscia miedzy miastami
            float seaMeters = 0f;
            for (int i = 0; i < _seaRoutes.Count; i++)
            {
                PortDefinition pa = GetPortById(_seaRoutes[i].fromPortId);
                PortDefinition pb = GetPortById(_seaRoutes[i].toPortId);
                if (pa != null && pb != null && pa.island != pb.island) seaMeters += _seaRoutes[i].distanceMeters;
            }
            float hours = landMeters / Mathf.Max(0.1f, walkSpeedMps) / 3600f
                        + seaMeters / Mathf.Max(0.1f, boatSpeedMps) / 3600f;
            return hours;
        }
    }
}
