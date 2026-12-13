// Last Neon - TerrainBiomes.cs
// ARCHIPELAG: parametry biomow + ProceduralWorldGenerator (deterministyczny seed).
// Teren wysp: wybrzeza, plaze, klify, zatoki; morze miedzy wyspami z dnem i skarbami;
// rzeki wyspowe (Wisla/Odra/Warta/Narew), wodospady w gorach, strumienie.
// Natura dominuje (art direction): geste lasy, miasta jako wyspy cywilizacji w morzu zieleni.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.World
{
    [Serializable]
    public class BiomeParameters
    {
        public BiomeType biome;
        public float minHeight;
        public float maxHeight;
        public float noiseScale;
        public float treeDensity;      // 0..1
        public float ruinDensity;      // 0..1
        public float creatureDensity;  // 0..1
        public Color groundColor = Color.gray;

        public BiomeParameters(BiomeType biome, float minH, float maxH, float noise, float trees, float ruins, float creatures, Color color)
        {
            this.biome = biome;
            minHeight = minH;
            maxHeight = maxH;
            noiseScale = noise;
            treeDensity = trees;
            ruinDensity = ruins;
            creatureDensity = creatures;
            groundColor = color;
        }
    }

    /// <summary>Rodzaj powierzchni w punkcie swiata (do materialow, minimapy i rozgrywki).</summary>
    public enum SurfaceKind
    {
        SeaFloor = 0,  // dno morza (nurkowanie, skarby)
        Beach = 1,     // plaza (ladowanie lodzi, piasek)
        Coast = 2,     // niskie wybrzeze
        Cliff = 3,     // klif (gorskie wybrzeze, strome zejscie do morza)
        Land = 4,      // lad wyspy
        RiverBed = 5   // dolina rzeki
    }

    public static class TerrainBiomes
    {
        private static readonly Dictionary<BiomeType, BiomeParameters> Table = new Dictionary<BiomeType, BiomeParameters>
        {
            // Natura dominuje: gestsze lasy niz w wersji ladowej (art direction).
            { BiomeType.Lowland, new BiomeParameters(BiomeType.Lowland, 2f, 25f, 0.004f, 0.55f, 0.20f, 0.30f, new Color(0.32f, 0.52f, 0.24f)) },
            { BiomeType.Mountains, new BiomeParameters(BiomeType.Mountains, 80f, 420f, 0.008f, 0.35f, 0.08f, 0.35f, new Color(0.45f, 0.42f, 0.40f)) },
            { BiomeType.LakeDistrict, new BiomeParameters(BiomeType.LakeDistrict, 1f, 30f, 0.006f, 0.70f, 0.08f, 0.30f, new Color(0.28f, 0.52f, 0.34f)) },
            { BiomeType.RiverValley, new BiomeParameters(BiomeType.RiverValley, 1f, 15f, 0.005f, 0.60f, 0.16f, 0.30f, new Color(0.33f, 0.57f, 0.29f)) },
            { BiomeType.PrimevalForest, new BiomeParameters(BiomeType.PrimevalForest, 5f, 40f, 0.005f, 0.98f, 0.06f, 0.45f, new Color(0.14f, 0.36f, 0.14f)) },
            { BiomeType.BalticCoast, new BiomeParameters(BiomeType.BalticCoast, 0.5f, 10f, 0.004f, 0.20f, 0.16f, 0.20f, new Color(0.75f, 0.70f, 0.50f)) },
            { BiomeType.Highlands, new BiomeParameters(BiomeType.Highlands, 30f, 140f, 0.006f, 0.55f, 0.16f, 0.30f, new Color(0.43f, 0.52f, 0.27f)) },
            { BiomeType.NeonRuins, new BiomeParameters(BiomeType.NeonRuins, 2f, 20f, 0.007f, 0.12f, 0.85f, 0.55f, new Color(0.25f, 0.24f, 0.30f)) }
        };

        public static BiomeParameters Get(BiomeType biome)
        {
            BiomeParameters p;
            return Table.TryGetValue(biome, out p) ? p : Table[BiomeType.Lowland];
        }

        /// <summary>
        /// Rzeki wyspowe jako polilinie (x,z): kazda rzeka plynie w obrebie swojej wyspy
        /// od zrodla do wybrzeza (archipelag: rzeki nie przekraczaja morza).
        /// </summary>
        public static readonly Vector2[][] Rivers =
        {
            // Wisla Centralna: Warszawa -> polnocne wybrzeze Wyspy Centralnej
            new[] { new Vector2(900f, -500f), new Vector2(780f, -120f), new Vector2(850f, 300f), new Vector2(950f, 480f) },
            // Wisla Polnocna: Torun -> Gdansk -> Baltyk
            new[] { new Vector2(-550f, 1900f), new Vector2(-550f, 2050f), new Vector2(100f, 2350f), new Vector2(350f, 2620f), new Vector2(420f, 3100f) },
            // Wisla Poludniowa: Krakow -> wschodnie wybrzeze Wyspy Poludniowej
            new[] { new Vector2(100f, -2700f), new Vector2(420f, -2520f), new Vector2(900f, -2400f), new Vector2(1500f, -2450f) },
            // Odra Zachodnia: Opole -> Wroclaw -> Zielona Gora -> wybrzeze
            new[] { new Vector2(-1750f, -1650f), new Vector2(-2250f, -1000f), new Vector2(-2650f, -550f), new Vector2(-3000f, -300f) },
            // Warta: Poznan -> Gorzow -> polnocne wybrzeze Wyspy Zachodniej
            new[] { new Vector2(-2150f, 250f), new Vector2(-2300f, 550f), new Vector2(-2350f, 850f), new Vector2(-2450f, 1100f) },
            // Narew: Bialystok -> zachodnie wybrzeze Wyspy Puszczy
            new[] { new Vector2(2800f, 700f), new Vector2(2650f, 550f), new Vector2(2300f, 500f), new Vector2(1950f, 480f) },
            // Strumien gorski: Bielsko-Biala -> poludniowe wybrzeze (wodospady)
            new[] { new Vector2(-1150f, -2600f), new Vector2(-1200f, -2800f), new Vector2(-1300f, -3100f), new Vector2(-1350f, -3350f) }
        };

        /// <summary>Odleglosc punktu od najblizszej rzeki (metry). &lt; 40 m = brzeg / most.</summary>
        public static float DistanceToNearestRiver(Vector2 point)
        {
            float best = float.MaxValue;
            for (int r = 0; r < Rivers.Length; r++)
            {
                Vector2[] line = Rivers[r];
                for (int i = 0; i < line.Length - 1; i++)
                {
                    float d = DistancePointToSegment(point, line[i], line[i + 1]);
                    if (d < best) best = d;
                }
            }
            return best;
        }

        public static bool IsNearRiver(Vector2 point, float radiusMeters)
        {
            return DistanceToNearestRiver(point) <= radiusMeters;
        }

        private static float DistancePointToSegment(Vector2 p, Vector2 a, Vector2 b)
        {
            Vector2 ab = b - a;
            float lenSq = ab.sqrMagnitude;
            if (lenSq <= 0f) return Vector2.Distance(p, a);
            float t = Mathf.Clamp01(Vector2.Dot(p - a, ab) / lenSq);
            Vector2 projection = a + ab * t;
            return Vector2.Distance(p, projection);
        }

        /// <summary>Maska ladu archipelagu 0..1 (0 = morze, pas 0..1 = wybrzeze).</summary>
        public static float IslandMask(Vector2 worldXZ, int seed)
        {
            return ArchipelagoData.IslandMask(worldXZ, seed);
        }

        public static SurfaceKind SurfaceAt(BiomeType biome, Vector2 worldXZ, int seed)
        {
            float mask = IslandMask(worldXZ, seed);
            if (mask <= 0.01f) return SurfaceKind.SeaFloor;
            if (DistanceToNearestRiver(worldXZ) < 25f) return SurfaceKind.RiverBed;
            if (mask < 0.35f)
            {
                // Gorskie wybrzeze = klif; pozostale = plaza.
                return biome == BiomeType.Mountains ? SurfaceKind.Cliff : SurfaceKind.Beach;
            }
            if (mask < 0.7f) return SurfaceKind.Coast;
            return SurfaceKind.Land;
        }

        /// <summary>
        /// Wysokosc terenu archipelagu: wysokosc biomu przycieta maska wyspy.
        /// Morze: dno -10..-28 m. Plaza: 0,3..1,6 m. Klif: gory schodza stromo do morza.
        /// Doliny rzek obnizaja teren do poziomu wody.
        /// </summary>
        public static float SampleHeight(BiomeType biome, Vector2 worldXZ, int seed)
        {
            BiomeParameters p = Get(biome);
            float offset = seed * 0.137f;
            float n = Mathf.PerlinNoise(worldXZ.x * p.noiseScale + offset, worldXZ.y * p.noiseScale + offset);
            float detail = Mathf.PerlinNoise(worldXZ.x * p.noiseScale * 4f + offset, worldXZ.y * p.noiseScale * 4f + offset) * 0.25f;
            float t = Mathf.Clamp01(n + detail);
            float landHeight = Mathf.Lerp(p.minHeight, p.maxHeight, t);

            float mask = IslandMask(worldXZ, seed);
            float height;
            if (mask <= 0.01f)
            {
                // Dno morza: lagodne obnizenie z glebią rosnąca od wybrzeza.
                float coastDist = ArchipelagoData.DistanceToCoast(worldXZ);
                float seabedNoise = Mathf.PerlinNoise(worldXZ.x * 0.002f + offset, worldXZ.y * 0.002f + offset) * 6f;
                height = -10f - Mathf.Clamp(coastDist * 0.02f, 0f, 18f) - seabedNoise;
            }
            else if (biome == BiomeType.Mountains && mask < 0.5f)
            {
                // Klif: teren gorski trzyma wysokosc do samej krawedzi, potem spada.
                float cliffT = Mathf.Clamp01(mask / 0.5f);
                height = Mathf.Lerp(-4f, Mathf.Max(landHeight, 60f), Mathf.Pow(cliffT, 0.35f));
            }
            else
            {
                // Wybrzeze/plaza: przy brzegu teren schodzi do 0,3..1,6 m (ladowanie lodzi).
                float beachHeight = Mathf.Lerp(0.3f, 1.6f, t);
                float coastT = Mathf.SmoothStep(0f, 1f, Mathf.Clamp01(mask / 0.55f));
                height = Mathf.Lerp(beachHeight, landHeight, coastT);
                if (mask < 0.08f) height = Mathf.Lerp(-2.5f, height, mask / 0.08f); // plytka woda przy brzegu
            }

            // Doliny rzek obnizaja teren do poziomu wody (tylko na ladzie).
            if (mask > 0.05f)
            {
                float riverDist = DistanceToNearestRiver(worldXZ);
                if (riverDist < 60f) height = Mathf.Lerp(-0.5f, height, riverDist / 60f);
            }
            return height;
        }
    }

    /// <summary>
    /// Deterministyczny generator archipelagu: ten sam seed = ten sam swiat dla wszystkich graczy.
    /// Generuje wyspy (regiony, wybrzeza, plaze, klify), porty z tablicami ogloszen,
    /// mosty, morze z falami (WaterSystem), dno ze skarbami, wodospady.
    /// </summary>
    public class ProceduralWorldGenerator : MonoBehaviour
    {
        [Header("Seed")]
        public int worldSeed = 20261213;

        [Header("Prefaby (opcjonalne - bez nich powstaja prymitywy)")]
        public GameObject treePrefab;
        public GameObject ruinPrefab;
        public GameObject wreckPrefab;
        public GameObject runeStonePrefab;
        public GameObject creaturePrefab;

        [Header("Ilosc na region (natura dominuje)")]
        public int treesPerRegion = 110;
        public int ruinsPerRegion = 7;
        public int wrecksPerRegion = 4;
        public int runeStonesPerRegion = 5;
        public int creaturesPerRegion = 6;
        public int beachPropsPerRegion = 10;   // dryfujace drewno, muszle, skaly plazowe
        public int seaFloorCachesPerIsland = 6; // skarby pod woda (nurkowanie)

        private WorldMap _worldMap;

        private void Awake()
        {
            _worldMap = GetComponent<WorldMap>();
            if (_worldMap == null) _worldMap = FindObjectOfType<WorldMap>();
        }

        public void GenerateWorld()
        {
            if (_worldMap == null) return;
            foreach (KeyValuePair<IslandId, IslandDefinition> pair in _worldMap.Islands)
                GenerateIsland(pair.Value);
            GeneratePorts();
            GenerateBridges();
            GenerateSea();
        }

        public void GenerateIsland(IslandDefinition island)
        {
            if (island == null || _worldMap == null) return;
            Transform parent = new GameObject("Island_" + island.id).transform;
            parent.SetParent(transform, false);
            List<RegionDefinition> regions = _worldMap.GetRegionsOnIsland(island.id);
            for (int i = 0; i < regions.Count; i++)
                GenerateRegion(regions[i], parent);
            GenerateSeaFloorCaches(island, parent);
        }

        public void GenerateRegion(RegionDefinition region)
        {
            GenerateRegion(region, transform);
        }

        public void GenerateRegion(RegionDefinition region, Transform parent)
        {
            if (region == null) return;
            System.Random rng = new System.Random(worldSeed + (int)region.id * 7919);
            BiomeParameters biome = TerrainBiomes.Get(region.biome);
            Transform regionParent = new GameObject("Region_" + region.id).transform;
            regionParent.SetParent(parent, false);

            int trees = Mathf.RoundToInt(treesPerRegion * biome.treeDensity * (0.5f + region.vegetationLevel));
            int ruins = Mathf.RoundToInt(ruinsPerRegion * biome.ruinDensity * 2f);
            int creatures = Mathf.RoundToInt(creaturesPerRegion * biome.creatureDensity * (0.5f + region.dangerLevel));

            for (int i = 0; i < trees; i++)
                SpawnDestructible(region, rng, regionParent, treePrefab, "Tree", ResourceType.Wood, 3, 30f, PrimitiveType.Cylinder);
            for (int i = 0; i < ruins; i++)
                SpawnDestructible(region, rng, regionParent, ruinPrefab, "Ruin", ResourceType.Stone, 4, 80f, PrimitiveType.Cube);
            for (int i = 0; i < wrecksPerRegion; i++)
                SpawnDestructible(region, rng, regionParent, wreckPrefab, "Wreck", ResourceType.MetalScrap, 4, 60f, PrimitiveType.Cube);
            for (int i = 0; i < runeStonesPerRegion; i++)
                SpawnDestructible(region, rng, regionParent, runeStonePrefab, "RuneStone", ResourceType.RuneStone, 2, 50f, PrimitiveType.Capsule);
            for (int i = 0; i < creatures; i++)
                SpawnCreature(region, rng, regionParent);

            GenerateCoastProps(region, rng, regionParent);
            if (region.biome == BiomeType.Mountains) GenerateWaterfalls(region, rng, regionParent);
        }

        /// <summary>Rekwizyty wybrzeza: dryfujace drewno (zasob), skaly plazowe/klifowe, wraki lodzi.</summary>
        private void GenerateCoastProps(RegionDefinition region, System.Random rng, Transform parent)
        {
            for (int i = 0; i < beachPropsPerRegion; i++)
            {
                Vector3 pos;
                if (!TryRandomCoastPosition(region, rng, out pos)) continue;
                SurfaceKind surface = TerrainBiomes.SurfaceAt(region.biome, new Vector2(pos.x, pos.z), worldSeed);
                if (surface == SurfaceKind.Cliff)
                {
                    SpawnDestructibleAt(pos, parent, null, "CliffRock", ResourceType.Stone, 3, 60f, PrimitiveType.Sphere);
                }
                else if (surface == SurfaceKind.Beach || surface == SurfaceKind.Coast)
                {
                    if (rng.NextDouble() < 0.5)
                        SpawnDestructibleAt(pos, parent, null, "Driftwood", ResourceType.Wood, 2, 20f, PrimitiveType.Cylinder);
                    else
                        SpawnDestructibleAt(pos, parent, null, "BeachWreck", ResourceType.MetalScrap, 3, 50f, PrimitiveType.Cube);
                }
            }
        }

        /// <summary>Wodospady gorskie: marker + plaszczyzna wody (WaterSystem.CreateWaterfall).</summary>
        private void GenerateWaterfalls(RegionDefinition region, System.Random rng, Transform parent)
        {
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            for (int i = 0; i < 2; i++)
            {
                Vector3 pos;
                if (!TryRandomCoastPosition(region, rng, out pos)) continue;
                pos.y = Mathf.Max(pos.y, 30f);
                GameObject marker = new GameObject("Waterfall_" + region.id);
                marker.transform.SetParent(parent, false);
                marker.transform.position = pos;
                if (water != null) water.CreateWaterfall(pos, 25f);
            }
        }

        /// <summary>Skarby dna morskiego przy wyspie: nurkowanie po krysztaly neonu i zlom.</summary>
        private void GenerateSeaFloorCaches(IslandDefinition island, Transform parent)
        {
            System.Random rng = new System.Random(worldSeed + (int)island.id * 104729);
            for (int i = 0; i < seaFloorCachesPerIsland; i++)
            {
                float angle = (float)rng.NextDouble() * Mathf.PI * 2f;
                Vector2 dir = new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
                Vector2 coast = island.CoastPoint(dir, 1.05f + (float)rng.NextDouble() * 0.25f);
                float y = TerrainBiomes.SampleHeight(BiomeType.Lowland, coast, worldSeed);
                Vector3 pos = new Vector3(coast.x, y + 0.5f, coast.y);
                ResourceType loot = rng.NextDouble() < 0.4 ? ResourceType.NeonCrystal : ResourceType.MetalScrap;
                SpawnDestructibleAt(pos, parent, null, "SeaFloorCache", loot, 2, 30f, PrimitiveType.Cube);
            }
        }

        /// <summary>Porty: pomost, skrzynie, punkt spawnu lodzi, tablica ogloszen (kontrakty).</summary>
        public void GeneratePorts()
        {
            if (_worldMap == null) return;
            Transform parent = new GameObject("Ports").transform;
            parent.SetParent(transform, false);
            for (int i = 0; i < _worldMap.Ports.Count; i++)
            {
                PortDefinition port = _worldMap.Ports[i];
                GameObject portGo = new GameObject("Port_" + port.region);
                portGo.transform.SetParent(parent, false);
                portGo.transform.position = port.position;

                GameObject pier = GameObject.CreatePrimitive(PrimitiveType.Cube);
                pier.name = "Pier";
                pier.transform.SetParent(portGo.transform, false);
                pier.transform.localPosition = new Vector3(0f, 0.4f, 0f);
                pier.transform.localScale = new Vector3(14f, 0.8f, 4f);

                GameObject boatSpawn = new GameObject("BoatSpawn");
                boatSpawn.transform.SetParent(portGo.transform, false);
                boatSpawn.transform.localPosition = new Vector3(0f, 0.3f, 6f);

                if (port.hasNoticeBoard)
                {
                    GameObject board = GameObject.CreatePrimitive(PrimitiveType.Cube);
                    board.name = "NoticeBoard_" + port.region;
                    board.transform.SetParent(portGo.transform, false);
                    board.transform.localPosition = new Vector3(4f, 1.5f, -3f);
                    board.transform.localScale = new Vector3(2.2f, 2f, 0.2f);
                    board.AddComponent<LastNeon.Quests.NoticeBoardInteractable>().portRegion = port.region;
                }

                // Interakcja portowa na pomoscie: budowa/kupno lodzi, naprawa, rejsy.
                pier.AddComponent<PortInteractable>().portRegion = port.region;

                GameObject crates = GameObject.CreatePrimitive(PrimitiveType.Cube);
                crates.name = "PortCrates";
                crates.transform.SetParent(portGo.transform, false);
                crates.transform.localPosition = new Vector3(-4f, 0.8f, -2f);
                crates.transform.localScale = new Vector3(2f, 1.6f, 2f);
            }
        }

        /// <summary>Mosty miedzy wyspami: przeslo + filary nad ciesnina.</summary>
        public void GenerateBridges()
        {
            if (_worldMap == null) return;
            Transform parent = new GameObject("Bridges").transform;
            parent.SetParent(transform, false);
            for (int i = 0; i < _worldMap.Bridges.Count; i++)
            {
                BridgeConnection bridge = _worldMap.Bridges[i];
                GameObject go = GameObject.CreatePrimitive(PrimitiveType.Cube);
                go.name = "Bridge_" + bridge.fromRegion + "_" + bridge.toRegion;
                go.transform.SetParent(parent, false);
                go.transform.position = bridge.Midpoint;
                Vector3 dir = bridge.toPoint - bridge.fromPoint;
                float length = dir.magnitude;
                go.transform.localScale = new Vector3(length, 1f, 6f);
                go.transform.rotation = Quaternion.LookRotation(dir.normalized, Vector3.up) * Quaternion.Euler(0f, 90f, 0f);

                int pillars = Mathf.Max(2, Mathf.RoundToInt(length / 80f));
                for (int p = 0; p < pillars; p++)
                {
                    float t = pillars <= 1 ? 0.5f : (float)p / (pillars - 1);
                    GameObject pillar = GameObject.CreatePrimitive(PrimitiveType.Cylinder);
                    pillar.name = "BridgePillar";
                    pillar.transform.SetParent(parent, false);
                    Vector3 pos = Vector3.Lerp(bridge.fromPoint, bridge.toPoint, t);
                    pillar.transform.position = new Vector3(pos.x, -4f, pos.z);
                    pillar.transform.localScale = new Vector3(3f, 8f, 3f);
                }
            }
        }

        /// <summary>Morze archipelagu: jedna plaszczyzna morza + jeziora Mazur + ujscia rzek.</summary>
        public void GenerateSea()
        {
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            if (water == null) return;
            water.CreateArchipelagoSea();
            // Jeziora Mazur (Wyspa Jezior)
            water.CreateWaterBody(LastNeon.Graphics.WaterBodyType.Lake, new Vector3(1900f, 0f, 2300f), new Vector2(460f, 340f), 32);
            water.CreateWaterBody(LastNeon.Graphics.WaterBodyType.Lake, new Vector3(1650f, 0f, 2050f), new Vector2(230f, 180f), 24);
            water.CreateWaterBody(LastNeon.Graphics.WaterBodyType.Lake, new Vector3(2150f, 0f, 2500f), new Vector2(250f, 190f), 24);
        }

        private bool TryRandomCoastPosition(RegionDefinition region, System.Random rng, out Vector3 pos)
        {
            pos = Vector3.zero;
            IslandDefinition island = ArchipelagoData.GetIsland(region.island);
            if (island == null) return false;
            for (int attempt = 0; attempt < 12; attempt++)
            {
                float angle = (float)rng.NextDouble() * Mathf.PI * 2f;
                Vector2 dir = new Vector2(Mathf.Cos(angle), Mathf.Sin(angle));
                Vector2 coast = island.CoastPoint(dir, 0.9f + (float)rng.NextDouble() * 0.12f);
                // Rekwizyt musi nalezec do regionu (prostokat granic albo bliski srodek).
                float dx = Mathf.Abs(coast.x - region.center.x);
                float dz = Mathf.Abs(coast.y - region.center.y);
                if (dx > region.size.x * 0.75f || dz > region.size.y * 0.75f) continue;
                float y = TerrainBiomes.SampleHeight(region.biome, coast, worldSeed);
                pos = new Vector3(coast.x, Mathf.Max(0.3f, y), coast.y);
                return true;
            }
            return false;
        }

        private Vector3 RandomPositionInRegion(RegionDefinition region, System.Random rng)
        {
            // Losuj do skutku na ladzie (maska > 0,25 i wysokosc nad morzem) - archipelag nie ma ladu wszedzie.
            for (int attempt = 0; attempt < 16; attempt++)
            {
                float x = region.center.x + (float)(rng.NextDouble() - 0.5) * region.size.x;
                float z = region.center.y + (float)(rng.NextDouble() - 0.5) * region.size.y;
                Vector2 xz = new Vector2(x, z);
                if (TerrainBiomes.IslandMask(xz, worldSeed) < 0.25f) continue;
                float y = TerrainBiomes.SampleHeight(region.biome, xz, worldSeed);
                if (y < 0.4f) continue;
                return new Vector3(x, y, z);
            }
            return region.Center3D(Mathf.Max(0.5f, TerrainBiomes.SampleHeight(region.biome, region.center, worldSeed)));
        }

        private void SpawnDestructible(RegionDefinition region, System.Random rng, Transform parent,
            GameObject prefab, string namePrefix, ResourceType resource, int amount, float health, PrimitiveType fallback)
        {
            Vector3 pos = RandomPositionInRegion(region, rng);
            GameObject obj = prefab != null
                ? Instantiate(prefab, pos, Quaternion.Euler(0f, (float)rng.NextDouble() * 360f, 0f), parent)
                : CreatePrimitive(fallback, pos, parent);
            obj.name = namePrefix + "_" + region.id;
            DestructibleObject destructible = obj.GetComponent<DestructibleObject>();
            if (destructible == null) destructible = obj.AddComponent<DestructibleObject>();
            destructible.Configure(resource, amount, health, 180f);
            if (resource == ResourceType.RuneStone) destructible.bonusResourceType = ResourceType.NeonCrystal;
        }

        private void SpawnDestructibleAt(Vector3 pos, Transform parent, GameObject prefab,
            string namePrefix, ResourceType resource, int amount, float health, PrimitiveType fallback)
        {
            GameObject obj = prefab != null
                ? Instantiate(prefab, pos, Quaternion.identity, parent)
                : CreatePrimitive(fallback, pos, parent);
            obj.name = namePrefix;
            DestructibleObject destructible = obj.GetComponent<DestructibleObject>();
            if (destructible == null) destructible = obj.AddComponent<DestructibleObject>();
            destructible.Configure(resource, amount, health, 180f);
        }

        private void SpawnCreature(RegionDefinition region, System.Random rng, Transform parent)
        {
            Vector3 pos = RandomPositionInRegion(region, rng);
            GameObject obj = creaturePrefab != null
                ? Instantiate(creaturePrefab, pos, Quaternion.identity, parent)
                : CreatePrimitive(PrimitiveType.Sphere, pos + Vector3.up, parent);
            obj.name = "Creature_" + PickCreatureType(region, rng) + "_" + region.id;
        }

        private CreatureType PickCreatureType(RegionDefinition region, System.Random rng)
        {
            if (region.biome == BiomeType.PrimevalForest) return rng.NextDouble() < 0.5 ? CreatureType.NeonWolf : CreatureType.RunicRaven;
            if (region.biome == BiomeType.NeonRuins) return rng.NextDouble() < 0.5 ? CreatureType.Golem : CreatureType.HostileMutant;
            if (region.biome == BiomeType.LakeDistrict) return CreatureType.RunicFirefly;
            return CreatureType.NeonWolf;
        }

        private GameObject CreatePrimitive(PrimitiveType type, Vector3 pos, Transform parent)
        {
            GameObject obj = GameObject.CreatePrimitive(type);
            obj.transform.SetParent(parent, false);
            obj.transform.position = pos;
            return obj;
        }
    }
}
