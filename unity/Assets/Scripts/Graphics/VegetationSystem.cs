// Last Neon - VegetationSystem.cs
// Roslinnosc instancjonowana (Graphics.DrawMeshInstanced): trawa, drzewa, paprocie, kwiaty.
// Rozmieszczanie wg biomu (TerrainBiomes + WorldMap, defensywnie), deterministyczny seed.
// Wiatr: _WindStrength jako globalny parametr shadera + MaterialPropertyBlock
// (ugiecie wymaga shadera z wlasciwoscia _WindStrength, np. Shader Graph - Lit go ignoruje).
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.Graphics
{
    public enum VegetationKind
    {
        Grass = 0,
        Tree = 1,
        Fern = 2,
        Flower = 3
    }

    public class VegetationSystem : MonoBehaviour
    {
        [Header("Rozmieszczanie")]
        public int worldSeed = 20261213;
        public float cellSize = 6f;          // siatka probek (m)
        public float drawRadius = 220f;      // promien rysowania wokol kamery/gracza
        public float rebuildMoveThreshold = 30f;
        [Range(0f, 2f)] public float densityMultiplier = 1.35f; // natura dominuje (sterowane przez QualityManager)

        [Header("Wiatr")]
        [Range(0f, 1f)] public float windStrength = 0.35f;
        public float windSpeed = 1.4f;

        [Header("Odniesienia (opcjonalne)")]
        public Transform followTarget;       // gracz; domyslnie kamera glowna

        private class Batch
        {
            public Mesh mesh;
            public Material material;
            public readonly List<Matrix4x4> matrices = new List<Matrix4x4>(1024);
        }

        private readonly Dictionary<VegetationKind, Batch> _batches = new Dictionary<VegetationKind, Batch>();
        private Batch _trunkBatch;
        private WorldMap _worldMap;
        private Vector3 _lastBuildCenter;
        private bool _built;
        private MaterialPropertyBlock _mpb;
        private static readonly int WindStrengthId = Shader.PropertyToID("_WindStrength");
        private static readonly int WindTimeId = Shader.PropertyToID("_WindTime");
        private const int MaxInstancesPerDraw = 1023;

        private void Awake()
        {
            _worldMap = FindObjectOfType<WorldMap>();
            _mpb = new MaterialPropertyBlock();
            BuildMeshes();
        }

        private void BuildMeshes()
        {
            _batches[VegetationKind.Grass] = new Batch { mesh = CrossQuadMesh(0.9f, 0.55f), material = MaterialLibrary.GetMaterial("VegetationLeaf") };
            _batches[VegetationKind.Fern] = new Batch { mesh = CrossQuadMesh(1.3f, 0.8f), material = MaterialLibrary.GetMaterial("VegetationLeaf") };
            _batches[VegetationKind.Flower] = new Batch { mesh = CrossQuadMesh(0.5f, 0.45f), material = FlowerMaterial() };
            _batches[VegetationKind.Tree] = new Batch { mesh = ConeMesh(2.2f, 5.5f, 8), material = MaterialLibrary.GetMaterial("VegetationLeaf") };
            _trunkBatch = new Batch { mesh = CylinderMesh(0.35f, 2.4f, 6), material = MaterialLibrary.GetMaterial("VegetationTrunk") };
        }

        private Material FlowerMaterial()
        {
            Material m = new Material(MaterialLibrary.GetMaterial("VegetationLeaf"));
            m.name = "LN_Flower";
            m.SetColor("_BaseColor", new Color(1f, 0.75f, 0.85f));
            return m;
        }

        // ---------------- Rozmieszczanie wg biomu ----------------

        public void RebuildAround(Vector3 center)
        {
            foreach (KeyValuePair<VegetationKind, Batch> kv in _batches) kv.Value.matrices.Clear();
            _trunkBatch.matrices.Clear();

            int steps = Mathf.CeilToInt(drawRadius / cellSize);
            int cx = Mathf.FloorToInt(center.x / cellSize);
            int cz = Mathf.FloorToInt(center.z / cellSize);

            for (int gz = -steps; gz <= steps; gz++)
            {
                for (int gx = -steps; gx <= steps; gx++)
                {
                    int cellX = cx + gx;
                    int cellZ = cz + gz;
                    float jitterX = Hash01(cellX, cellZ, 1);
                    float jitterZ = Hash01(cellX, cellZ, 2);
                    float wx = (cellX + jitterX) * cellSize;
                    float wz = (cellZ + jitterZ) * cellSize;
                    if (Vector2.Distance(new Vector2(wx, wz), new Vector2(center.x, center.z)) > drawRadius) continue;

                    BiomeType biome = BiomeAt(wx, wz);
                    BiomeParameters p = TerrainBiomes.Get(biome);
                    float height = TerrainBiomes.SampleHeight(biome, new Vector2(wx, wz), worldSeed);
                    if (height < 0.3f) continue; // pod woda / brzeg bez roslinnosci
                    if (TerrainBiomes.IsNearRiver(new Vector2(wx, wz), 6f)) continue;

                    float vegetation = p.treeDensity;
                    if (_worldMap != null)
                    {
                        RegionDefinition region = _worldMap.GetRegionAtPosition(new Vector3(wx, 0f, wz));
                        if (region != null) vegetation = Mathf.Clamp01(vegetation * 0.6f + region.vegetationLevel * 0.4f);
                    }
                    vegetation *= densityMultiplier;

                    float roll = Hash01(cellX, cellZ, 3);
                    float rot = Hash01(cellX, cellZ, 4) * 360f;
                    float scale = 0.75f + Hash01(cellX, cellZ, 5) * 0.6f;
                    Vector3 pos = new Vector3(wx, height, wz);
                    Quaternion q = Quaternion.Euler(0f, rot, 0f);

                    // Drzewa: najrzadsze, wg treeDensity biomu (Puszcza najgestniej).
                    if (roll < vegetation * 0.22f)
                    {
                        _batches[VegetationKind.Tree].matrices.Add(Matrix4x4.TRS(pos + Vector3.up * 2.2f * scale, q, Vector3.one * scale));
                        _trunkBatch.matrices.Add(Matrix4x4.TRS(pos, q, Vector3.one * scale));
                    }
                    else if (roll < vegetation * 0.45f)
                    {
                        _batches[VegetationKind.Fern].matrices.Add(Matrix4x4.TRS(pos, q, Vector3.one * scale));
                    }
                    else if (roll < vegetation * 0.60f && biome != BiomeType.Mountains)
                    {
                        _batches[VegetationKind.Flower].matrices.Add(Matrix4x4.TRS(pos, q, Vector3.one * scale));
                    }
                    else if (roll < vegetation * 1.6f)
                    {
                        _batches[VegetationKind.Grass].matrices.Add(Matrix4x4.TRS(pos, q, Vector3.one * scale));
                    }
                }
            }

            _lastBuildCenter = center;
            _built = true;
        }

        private BiomeType BiomeAt(float wx, float wz)
        {
            if (_worldMap != null)
            {
                RegionDefinition region = _worldMap.GetRegionAtPosition(new Vector3(wx, 0f, wz));
                if (region != null) return region.biome;
            }
            // Fallback bez WorldMap: proste pasy geograficzne.
            if (wz > 3000f) return BiomeType.BalticCoast;
            if (wz < -2200f) return BiomeType.Mountains;
            return BiomeType.Lowland;
        }

        private float Hash01(int x, int z, int salt)
        {
            int h = unchecked(x * 374761393 + z * 668265263 + salt * (int)2246822519u + worldSeed * (int)3266489917u);
            h = unchecked((h ^ (h >> 13)) * 1274126177);
            return ((h ^ (h >> 16)) & 0xFFFF) / 65535f;
        }

        // ---------------- Rysowanie ----------------

        private void Update()
        {
            Vector3 center = followTarget != null ? followTarget.position
                : (Camera.main != null ? Camera.main.transform.position : transform.position);
            if (!_built || Vector3.Distance(center, _lastBuildCenter) > rebuildMoveThreshold)
            {
                RebuildAround(center);
            }

            float gust = windStrength * (0.75f + 0.25f * Mathf.Sin(Time.time * windSpeed * 0.6f));
            Shader.SetGlobalFloat(WindStrengthId, gust);
            Shader.SetGlobalFloat(WindTimeId, Time.time * windSpeed);
            _mpb.SetFloat(WindStrengthId, gust);
            _mpb.SetFloat(WindTimeId, Time.time * windSpeed);

            DrawBatch(_batches[VegetationKind.Grass], false);
            DrawBatch(_batches[VegetationKind.Fern], false);
            DrawBatch(_batches[VegetationKind.Flower], false);
            DrawBatch(_batches[VegetationKind.Tree], true);
            DrawBatch(_trunkBatch, true);
        }

        private void DrawBatch(Batch batch, bool castShadow)
        {
            if (batch == null || batch.mesh == null || batch.material == null || batch.matrices.Count == 0) return;
            var shadowMode = castShadow ? UnityEngine.Rendering.ShadowCastingMode.On : UnityEngine.Rendering.ShadowCastingMode.Off;
            for (int i = 0; i < batch.matrices.Count; i += MaxInstancesPerDraw)
            {
                int count = Mathf.Min(MaxInstancesPerDraw, batch.matrices.Count - i);
                Matrix4x4[] slice = batch.matrices.GetRange(i, count).ToArray();
                Graphics.DrawMeshInstanced(batch.mesh, 0, batch.material, slice, count, _mpb,
                    shadowMode, true, 0, null, UnityEngine.Rendering.LightProbeUsage.Off);
            }
        }

        public int InstanceCount(VegetationKind kind)
        {
            Batch b;
            return _batches.TryGetValue(kind, out b) ? b.matrices.Count : 0;
        }

        // ---------------- Proceduralne siatki ----------------

        private static Mesh CrossQuadMesh(float width, float height)
        {
            float hw = width * 0.5f;
            var vertices = new[]
            {
                new Vector3(-hw, 0f, 0f), new Vector3(hw, 0f, 0f), new Vector3(hw, height, 0f), new Vector3(-hw, height, 0f),
                new Vector3(0f, 0f, -hw), new Vector3(0f, 0f, hw), new Vector3(0f, height, hw), new Vector3(0f, height, -hw)
            };
            var uvs = new[]
            {
                new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(1f, 1f), new Vector2(0f, 1f),
                new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(1f, 1f), new Vector2(0f, 1f)
            };
            var triangles = new[] { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };
            var mesh = new Mesh();
            mesh.name = "LN_CrossQuad";
            mesh.vertices = vertices;
            mesh.uv = uvs;
            mesh.triangles = triangles;
            mesh.RecalculateNormals();
            mesh.RecalculateBounds();
            return mesh;
        }

        private static Mesh ConeMesh(float radius, float height, int segments)
        {
            var vertices = new List<Vector3>();
            var uvs = new List<Vector2>();
            var triangles = new List<int>();
            vertices.Add(new Vector3(0f, height, 0f));
            uvs.Add(new Vector2(0.5f, 1f));
            for (int i = 0; i < segments; i++)
            {
                float a = (float)i / segments * Mathf.PI * 2f;
                vertices.Add(new Vector3(Mathf.Cos(a) * radius, 0f, Mathf.Sin(a) * radius));
                uvs.Add(new Vector2((float)i / segments, 0f));
            }
            for (int i = 0; i < segments; i++)
            {
                int next = (i + 1) % segments;
                triangles.Add(0);
                triangles.Add(1 + next);
                triangles.Add(1 + i);
            }
            var mesh = new Mesh();
            mesh.name = "LN_TreeCone";
            mesh.vertices = vertices.ToArray();
            mesh.uv = uvs.ToArray();
            mesh.triangles = triangles.ToArray();
            mesh.RecalculateNormals();
            mesh.RecalculateBounds();
            return mesh;
        }

        private static Mesh CylinderMesh(float radius, float height, int segments)
        {
            var vertices = new List<Vector3>();
            var uvs = new List<Vector2>();
            var triangles = new List<int>();
            for (int i = 0; i < segments; i++)
            {
                float a = (float)i / segments * Mathf.PI * 2f;
                float a2 = (float)(i + 1) / segments * Mathf.PI * 2f;
                int baseIndex = vertices.Count;
                vertices.Add(new Vector3(Mathf.Cos(a) * radius, 0f, Mathf.Sin(a) * radius));
                vertices.Add(new Vector3(Mathf.Cos(a2) * radius, 0f, Mathf.Sin(a2) * radius));
                vertices.Add(new Vector3(Mathf.Cos(a2) * radius, height, Mathf.Sin(a2) * radius));
                vertices.Add(new Vector3(Mathf.Cos(a) * radius, height, Mathf.Sin(a) * radius));
                uvs.Add(new Vector2(0f, 0f)); uvs.Add(new Vector2(1f, 0f)); uvs.Add(new Vector2(1f, 1f)); uvs.Add(new Vector2(0f, 1f));
                triangles.Add(baseIndex); triangles.Add(baseIndex + 1); triangles.Add(baseIndex + 2);
                triangles.Add(baseIndex); triangles.Add(baseIndex + 2); triangles.Add(baseIndex + 3);
            }
            var mesh = new Mesh();
            mesh.name = "LN_Trunk";
            mesh.vertices = vertices.ToArray();
            mesh.uv = uvs.ToArray();
            mesh.triangles = triangles.ToArray();
            mesh.RecalculateNormals();
            mesh.RecalculateBounds();
            return mesh;
        }
    }
}
