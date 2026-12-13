// Last Neon - TerrainBiomes.cs
// Parametry generacji biomow + ProceduralWorldGenerator (deterministyczny seed):
// niziny / gory / Mazury / rzeki Wisla-Odra-Warta / Puszcza Bialowieska / Baltyk / wyzyny.
// Rozmieszczanie ruin, drzew, wrakow, kamieni runicznych i stworzen.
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

    public static class TerrainBiomes
    {
        private static readonly Dictionary<BiomeType, BiomeParameters> Table = new Dictionary<BiomeType, BiomeParameters>
        {
            { BiomeType.Lowland, new BiomeParameters(BiomeType.Lowland, 0f, 25f, 0.004f, 0.35f, 0.25f, 0.30f, new Color(0.35f, 0.50f, 0.25f)) },
            { BiomeType.Mountains, new BiomeParameters(BiomeType.Mountains, 80f, 420f, 0.008f, 0.25f, 0.10f, 0.35f, new Color(0.45f, 0.42f, 0.40f)) },
            { BiomeType.LakeDistrict, new BiomeParameters(BiomeType.LakeDistrict, -5f, 30f, 0.006f, 0.55f, 0.10f, 0.30f, new Color(0.30f, 0.50f, 0.35f)) },
            { BiomeType.RiverValley, new BiomeParameters(BiomeType.RiverValley, -3f, 15f, 0.005f, 0.45f, 0.20f, 0.30f, new Color(0.35f, 0.55f, 0.30f)) },
            { BiomeType.PrimevalForest, new BiomeParameters(BiomeType.PrimevalForest, 5f, 40f, 0.005f, 0.95f, 0.08f, 0.45f, new Color(0.15f, 0.35f, 0.15f)) },
            { BiomeType.BalticCoast, new BiomeParameters(BiomeType.BalticCoast, -8f, 10f, 0.004f, 0.15f, 0.20f, 0.20f, new Color(0.75f, 0.70f, 0.50f)) },
            { BiomeType.Highlands, new BiomeParameters(BiomeType.Highlands, 30f, 140f, 0.006f, 0.40f, 0.20f, 0.30f, new Color(0.45f, 0.50f, 0.28f)) },
            { BiomeType.NeonRuins, new BiomeParameters(BiomeType.NeonRuins, 0f, 20f, 0.007f, 0.05f, 0.90f, 0.55f, new Color(0.25f, 0.22f, 0.30f)) }
        };

        public static BiomeParameters Get(BiomeType biome)
        {
            BiomeParameters p;
            return Table.TryGetValue(biome, out p) ? p : Table[BiomeType.Lowland];
        }

        /// <summary>Rzeki Meta Universum jako polilinie (x,z) - Wisla, Odra, Warta.</summary>
        public static readonly Vector2[][] Rivers =
        {
            // Wisla: poludnie -> Warszawa -> Gdansk
            new[] { new Vector2(300f, -2600f), new Vector2(1100f, -1400f), new Vector2(800f, -200f), new Vector2(-600f, 1200f), new Vector2(-200f, 3000f) },
            // Odra: Wroclaw -> Szczecin
            new[] { new Vector2(-1900f, -1500f), new Vector2(-2400f, -400f), new Vector2(-2600f, 700f), new Vector2(-2800f, 1800f) },
            // Warta: Poznan -> Odra
            new[] { new Vector2(-1700f, 300f), new Vector2(-2100f, 500f), new Vector2(-2600f, 700f) }
        };

        /// <summary>Odleglosc punktu od najblizszej rzeki (metry). < 40 m = brzeg / most.</summary>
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

        /// <summary>Wysokosc terenu z szumu Perlina, deterministyczna dla seeda.</summary>
        public static float SampleHeight(BiomeType biome, Vector2 worldXZ, int seed)
        {
            BiomeParameters p = Get(biome);
            float offset = seed * 0.137f;
            float n = Mathf.PerlinNoise(worldXZ.x * p.noiseScale + offset, worldXZ.y * p.noiseScale + offset);
            float detail = Mathf.PerlinNoise(worldXZ.x * p.noiseScale * 4f + offset, worldXZ.y * p.noiseScale * 4f + offset) * 0.25f;
            float t = Mathf.Clamp01(n + detail);
            float height = Mathf.Lerp(p.minHeight, p.maxHeight, t);

            // Doliny rzek obnizaja teren, Baltyk schodzi pod wode na polnocy.
            float riverDist = DistanceToNearestRiver(worldXZ);
            if (riverDist < 60f) height = Mathf.Lerp(-2f, height, riverDist / 60f);
            if (biome == BiomeType.BalticCoast && worldXZ.y > 3200f) height = -6f;
            return height;
        }
    }

    /// <summary>Deterministyczny generator swiata: ten sam seed = ten sam swiat dla wszystkich graczy.</summary>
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

        [Header("Ilosc na region")]
        public int treesPerRegion = 60;
        public int ruinsPerRegion = 8;
        public int wrecksPerRegion = 4;
        public int runeStonesPerRegion = 5;
        public int creaturesPerRegion = 6;

        private WorldMap _worldMap;

        private void Awake()
        {
            _worldMap = GetComponent<WorldMap>();
            if (_worldMap == null) _worldMap = FindObjectOfType<WorldMap>();
        }

        public void GenerateWorld()
        {
            if (_worldMap == null) return;
            foreach (KeyValuePair<RegionId, RegionDefinition> pair in _worldMap.Regions)
            {
                GenerateRegion(pair.Value);
            }
        }

        public void GenerateRegion(RegionDefinition region)
        {
            if (region == null) return;
            System.Random rng = new System.Random(worldSeed + (int)region.id * 7919);
            BiomeParameters biome = TerrainBiomes.Get(region.biome);
            Transform parent = new GameObject("Region_" + region.id).transform;
            parent.SetParent(transform, false);

            int trees = Mathf.RoundToInt(treesPerRegion * biome.treeDensity * (0.5f + region.vegetationLevel));
            int ruins = Mathf.RoundToInt(ruinsPerRegion * biome.ruinDensity * 2f);
            int creatures = Mathf.RoundToInt(creaturesPerRegion * biome.creatureDensity * (0.5f + region.dangerLevel));

            for (int i = 0; i < trees; i++)
                SpawnDestructible(region, rng, parent, treePrefab, "Tree", ResourceType.Wood, 3, 30f, PrimitiveType.Cylinder);
            for (int i = 0; i < ruins; i++)
                SpawnDestructible(region, rng, parent, ruinPrefab, "Ruin", ResourceType.Stone, 4, 80f, PrimitiveType.Cube);
            for (int i = 0; i < wrecksPerRegion; i++)
                SpawnDestructible(region, rng, parent, wreckPrefab, "Wreck", ResourceType.MetalScrap, 4, 60f, PrimitiveType.Cube);
            for (int i = 0; i < runeStonesPerRegion; i++)
                SpawnDestructible(region, rng, parent, runeStonePrefab, "RuneStone", ResourceType.RuneStone, 2, 50f, PrimitiveType.Capsule);
            for (int i = 0; i < creatures; i++)
                SpawnCreature(region, rng, parent);
        }

        private Vector3 RandomPositionInRegion(RegionDefinition region, System.Random rng)
        {
            float x = region.center.x + (float)(rng.NextDouble() - 0.5) * region.size.x;
            float z = region.center.y + (float)(rng.NextDouble() - 0.5) * region.size.y;
            float y = TerrainBiomes.SampleHeight(region.biome, new Vector2(x, z), worldSeed);
            return new Vector3(x, Mathf.Max(0.5f, y), z);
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
