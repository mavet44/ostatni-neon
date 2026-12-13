// Last Neon - WaterSystem.cs
// Woda URP: plaszczyzna + material przezroczysty, animowane normalne (offset), ReflectionProbe,
// falowanie wierzcholkow w kodzie. ARCHIPELAG: morze miedzy wyspami (fale wg pogody i karmy),
// jeziora Mazur, rzeki wyspowe, wodospady, kaluze po deszczu (mokry swiat natury i wody).
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace LastNeon.Graphics
{
    public enum WaterBodyType
    {
        BalticSea = 0,
        Lake = 1,
        River = 2,
        ArchipelagoSea = 3, // morze miedzy wyspami (cala plaszczyzna swiata)
        Waterfall = 4,      // wodospad gorski
        Puddle = 5          // kaluza po deszczu (odbicia, mokre powierzchnie)
    }

    public class WaterSystem : MonoBehaviour
    {
        [Header("Poziomy wody (metry, swiat Meta Universum)")]
        public float balticLevel = 0f;    // Baltyk na polnocy (teren schodzi do -6 m)
        public float lakeLevel = 1.5f;    // jeziora Mazur
        public float riverLevel = -0.5f;  // Wisla / Odra / Warta (doliny do -2 m)

        [Header("Fale")]
        public bool animateVertices = true;
        public float waveAmplitude = 0.18f;
        public float waveFrequency = 0.35f;
        public float waveSpeed = 1.2f;
        public Vector2 normalScrollSpeed = new Vector2(0.015f, 0.010f);

        [Header("Odbicia")]
        public bool useReflectionProbe = true;
        public float probeUpdateInterval = 2f;

        private class WaterBody
        {
            public WaterBodyType type;
            public Mesh mesh;
            public Vector3[] baseVertices;
            public Material material; // instancja per akwen (niezalezny offset)
            public float phase;
        }

        private readonly List<WaterBody> _bodies = new List<WaterBody>();
        private ReflectionProbe _probe;
        private float _probeTimer;
        private static readonly int BaseMapId = Shader.PropertyToID("_BaseMap");
        private static readonly int BumpMapId = Shader.PropertyToID("_BumpMap");

        /// <summary>Aktualny stan morza 0..1 (pogoda + karma): fale, ryzyko zeglugi.</summary>
        public float SeaState { get; private set; } = 0.2f;

        /// <summary>Wysokosc fali morza archipelagu (metry) - kolysanie lodzi.</summary>
        public float CurrentWaveHeight { get { return waveAmplitude * (0.6f + SeaState * 2.2f); } }

        public float LevelFor(WaterBodyType type)
        {
            switch (type)
            {
                case WaterBodyType.BalticSea: return balticLevel;
                case WaterBodyType.ArchipelagoSea: return balticLevel;
                case WaterBodyType.Lake: return lakeLevel;
                case WaterBodyType.River: return riverLevel;
                default: return 0f;
            }
        }

        /// <summary>Ustaw stan morza wg pogody (burza neonowa = wysokie fale).</summary>
        public void SetSeaState(LastNeon.Core.WeatherType weather)
        {
            switch (weather)
            {
                case LastNeon.Core.WeatherType.NeonStorm: SeaState = 1f; break;
                case LastNeon.Core.WeatherType.Rain: SeaState = 0.55f; break;
                case LastNeon.Core.WeatherType.Snow: SeaState = 0.45f; break;
                case LastNeon.Core.WeatherType.Drizzle: SeaState = 0.3f; break;
                default: SeaState = 0.15f; break;
            }
            // Dobra karma NEON-a uspokaja morze, zla je wzburza (karma wraca takze na wodzie).
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null) SeaState = Mathf.Clamp01(SeaState * karma.SeaSafetyMultiplier);
        }

        /// <summary>Wysokosc fali w punkcie swiata (do kolysania lodzi i pływania).</summary>
        public float GetWaveHeightAt(Vector3 worldPos)
        {
            float amp = CurrentWaveHeight;
            float time = Time.time;
            return Mathf.Sin(worldPos.x * waveFrequency * 0.05f + time * waveSpeed) * amp
                 + Mathf.Cos(worldPos.z * waveFrequency * 0.04f + time * waveSpeed * 0.7f) * amp * 0.6f;
        }

        /// <summary>Tworzy akwen: siatka NxN (fale wierzcholkow) + material wody + opcjonalny probe.</summary>
        public GameObject CreateWaterBody(WaterBodyType type, Vector3 center, Vector2 size, int resolution = 48)
        {
            center.y = LevelFor(type);
            resolution = Mathf.Clamp(resolution, 2, 128);

            var go = new GameObject("Water_" + type);
            go.transform.position = center;
            go.transform.SetParent(transform, false);

            Mesh mesh = BuildPlaneMesh(size, resolution);
            var filter = go.AddComponent<MeshFilter>();
            filter.sharedMesh = mesh;
            var renderer = go.AddComponent<MeshRenderer>();
            Material mat = new Material(MaterialLibrary.GetMaterial("Water"));
            mat.name = "LN_Water_" + type;
            renderer.sharedMaterial = mat;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            renderer.receiveShadows = false;

            _bodies.Add(new WaterBody
            {
                type = type,
                mesh = mesh,
                baseVertices = mesh.vertices,
                material = mat,
                phase = Random.Range(0f, 10f)
            });

            if (useReflectionProbe) EnsureProbe(center, size);
            return go;
        }

        /// <summary>Morze archipelagu: jedna plaszczyzna 7,5x7,5 km na poziomie 0 (wyspy wystaja ponad nia).</summary>
        public GameObject CreateArchipelagoSea()
        {
            return CreateWaterBody(WaterBodyType.ArchipelagoSea, Vector3.zero,
                new Vector2(LastNeon.Core.WorldConstants.WorldSizeMeters, LastNeon.Core.WorldConstants.WorldSizeMeters), 64);
        }

        /// <summary>Wodospad: pionowa plaszczyzna wody z szybkim przewijaniem normalnych.</summary>
        public GameObject CreateWaterfall(Vector3 topPosition, float height)
        {
            var go = new GameObject("Water_Waterfall");
            go.transform.position = topPosition;
            go.transform.SetParent(transform, false);
            Mesh mesh = BuildPlaneMesh(new Vector2(4f, height), 8);
            var filter = go.AddComponent<MeshFilter>();
            filter.sharedMesh = mesh;
            var renderer = go.AddComponent<MeshRenderer>();
            Material mat = new Material(MaterialLibrary.GetMaterial("Water"));
            mat.name = "LN_Waterfall";
            renderer.sharedMaterial = mat;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            go.transform.rotation = Quaternion.Euler(90f, 0f, 0f); // pionowa sciana wody
            go.transform.position = topPosition - Vector3.up * height * 0.5f;
            _bodies.Add(new WaterBody
            {
                type = WaterBodyType.Waterfall,
                mesh = mesh,
                baseVertices = mesh.vertices,
                material = mat,
                phase = Random.Range(0f, 10f)
            });
            return go;
        }

        /// <summary>Kaluza po deszczu: dysk wody z odbiciami; skala rosnie z poziomem kaluz pogody.</summary>
        public GameObject CreatePuddle(Vector3 center, float radius)
        {
            var go = new GameObject("Water_Puddle");
            go.transform.position = center + Vector3.up * 0.05f;
            go.transform.SetParent(transform, false);
            Mesh mesh = BuildPlaneMesh(new Vector2(radius * 2f, radius * 2f), 12);
            var filter = go.AddComponent<MeshFilter>();
            filter.sharedMesh = mesh;
            var renderer = go.AddComponent<MeshRenderer>();
            Material mat = new Material(MaterialLibrary.GetMaterial("Water"));
            mat.name = "LN_Puddle";
            renderer.sharedMaterial = mat;
            renderer.shadowCastingMode = ShadowCastingMode.Off;
            _bodies.Add(new WaterBody
            {
                type = WaterBodyType.Puddle,
                mesh = mesh,
                baseVertices = mesh.vertices,
                material = mat,
                phase = Random.Range(0f, 10f)
            });
            _puddles.Add(go);
            return go;
        }

        private readonly List<GameObject> _puddles = new List<GameObject>();

        /// <summary>Poziom kaluz 0..1 (z WeatherSystem): kaluze rosna po deszczu, wysychaja w sloncu.</summary>
        public void SetPuddleLevel(float level)
        {
            float scale = Mathf.Clamp01(level);
            for (int i = 0; i < _puddles.Count; i++)
            {
                if (_puddles[i] == null) continue;
                _puddles[i].SetActive(scale > 0.05f);
                _puddles[i].transform.localScale = new Vector3(scale, 1f, scale);
            }
        }

        /// <summary>Domyslne akweny archipelagu: morze, jeziora Mazur, ujscia rzek wyspowych.</summary>
        public void CreateDefaultWaters()
        {
            CreateArchipelagoSea();
            CreateWaterBody(WaterBodyType.Lake, new Vector3(1900f, 0f, 2300f), new Vector2(460f, 340f), 32);
            CreateWaterBody(WaterBodyType.Lake, new Vector3(1650f, 0f, 2050f), new Vector2(230f, 180f), 24);
            CreateWaterBody(WaterBodyType.River, new Vector3(850f, 0f, 100f), new Vector2(90f, 900f), 24);   // Wisla Centralna
            CreateWaterBody(WaterBodyType.River, new Vector3(-100f, 0f, 2400f), new Vector2(90f, 1100f), 24); // Wisla Polnocna
            CreateWaterBody(WaterBodyType.River, new Vector3(-2400f, 0f, -800f), new Vector2(90f, 1400f), 24); // Odra
        }

        private Mesh BuildPlaneMesh(Vector2 size, int resolution)
        {
            int verts = (resolution + 1) * (resolution + 1);
            var vertices = new Vector3[verts];
            var uvs = new Vector2[verts];
            var triangles = new int[resolution * resolution * 6];
            for (int z = 0; z <= resolution; z++)
            {
                for (int x = 0; x <= resolution; x++)
                {
                    int i = z * (resolution + 1) + x;
                    float u = (float)x / resolution;
                    float v = (float)z / resolution;
                    vertices[i] = new Vector3((u - 0.5f) * size.x, 0f, (v - 0.5f) * size.y);
                    uvs[i] = new Vector2(u, v);
                }
            }
            int t = 0;
            for (int z = 0; z < resolution; z++)
            {
                for (int x = 0; x < resolution; x++)
                {
                    int a = z * (resolution + 1) + x;
                    int b = a + 1;
                    int c = a + resolution + 1;
                    int d = c + 1;
                    triangles[t++] = a; triangles[t++] = c; triangles[t++] = b;
                    triangles[t++] = b; triangles[t++] = c; triangles[t++] = d;
                }
            }
            var mesh = new Mesh();
            mesh.name = "LN_WaterPlane";
            mesh.vertices = vertices;
            mesh.uv = uvs;
            mesh.triangles = triangles;
            mesh.RecalculateNormals();
            mesh.RecalculateBounds();
            if (animateVertices) mesh.MarkDynamic();
            return mesh;
        }

        private void EnsureProbe(Vector3 center, Vector2 size)
        {
            if (_probe != null) return;
            var probeGo = new GameObject("WaterReflectionProbe");
            probeGo.transform.SetParent(transform, false);
            probeGo.transform.position = new Vector3(center.x, center.y + 2f, center.z);
            _probe = probeGo.AddComponent<ReflectionProbe>();
            _probe.mode = ReflectionProbeMode.Realtime;
            _probe.refreshMode = ReflectionProbeRefreshMode.ViaScripting;
            _probe.timeSlicingMode = ReflectionProbeTimeSlicingMode.IndividualFaces;
            _probe.size = new Vector3(Mathf.Max(size.x, 100f), 60f, Mathf.Max(size.y, 100f));
            _probe.resolution = 256;
            _probe.hdr = true;
            _probe.RenderProbe();
        }

        private void Update()
        {
            float time = Time.time;
            for (int i = 0; i < _bodies.Count; i++)
            {
                WaterBody body = _bodies[i];
                if (body.material != null)
                {
                    Vector2 offset = new Vector2(time * normalScrollSpeed.x, time * normalScrollSpeed.y);
                    body.material.SetTextureOffset(BaseMapId, offset);
                    body.material.SetTextureOffset(BumpMapId, offset * 1.7f);
                }
                if (animateVertices && body.mesh != null)
                {
                    Vector3[] verts = body.mesh.vertices;
                    float amp = body.type == WaterBodyType.BalticSea || body.type == WaterBodyType.ArchipelagoSea
                        ? CurrentWaveHeight : waveAmplitude;
                    if (body.type == WaterBodyType.Puddle) amp = waveAmplitude * 0.15f; // kaluze prawie spokojne (odbicia)
                    for (int v = 0; v < verts.Length; v++)
                    {
                        Vector3 p = body.baseVertices[v];
                        float y = Mathf.Sin(p.x * waveFrequency + time * waveSpeed + body.phase) * amp
                                + Mathf.Cos(p.z * waveFrequency * 0.8f + time * waveSpeed * 0.7f) * amp * 0.6f;
                        verts[v] = new Vector3(p.x, y, p.z);
                    }
                    body.mesh.vertices = verts;
                    body.mesh.RecalculateNormals();
                }
            }

            if (_probe != null)
            {
                _probeTimer += Time.deltaTime;
                if (_probeTimer >= probeUpdateInterval)
                {
                    _probeTimer = 0f;
                    _probe.RenderProbe();
                }
            }
        }

        private void OnDestroy()
        {
            for (int i = 0; i < _bodies.Count; i++)
            {
                if (_bodies[i].material != null) Destroy(_bodies[i].material);
                if (_bodies[i].mesh != null) Destroy(_bodies[i].mesh);
            }
            _bodies.Clear();
        }
    }
}
