// Last Neon - WaterSystem.cs
// Woda URP: plaszczyzna + material przezroczysty, animowane normalne (offset), ReflectionProbe,
// opcjonalne falowanie wierzcholkow w kodzie. Poziomy: Baltyk / jeziora Mazur / rzeki.
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace LastNeon.Graphics
{
    public enum WaterBodyType
    {
        BalticSea = 0,
        Lake = 1,
        River = 2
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

        public float LevelFor(WaterBodyType type)
        {
            switch (type)
            {
                case WaterBodyType.BalticSea: return balticLevel;
                case WaterBodyType.Lake: return lakeLevel;
                case WaterBodyType.River: return riverLevel;
                default: return 0f;
            }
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

        /// <summary>Domyslne akweny swiata: Baltyk (polnoc), jeziora Mazur, pasy rzek (uproszczenie).</summary>
        public void CreateDefaultWaters()
        {
            CreateWaterBody(WaterBodyType.BalticSea, new Vector3(0f, 0f, 3400f), new Vector2(7500f, 900f), 32);
            CreateWaterBody(WaterBodyType.Lake, new Vector3(900f, 0f, 1900f), new Vector2(700f, 500f), 32);
            CreateWaterBody(WaterBodyType.Lake, new Vector3(600f, 0f, 2200f), new Vector2(400f, 300f), 24);
            CreateWaterBody(WaterBodyType.River, new Vector3(800f, 0f, -200f), new Vector2(120f, 2600f), 32); // Wisla (pion)
            CreateWaterBody(WaterBodyType.River, new Vector3(-2400f, 0f, 700f), new Vector2(120f, 2200f), 32); // Odra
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
                    float amp = body.type == WaterBodyType.BalticSea ? waveAmplitude * 1.8f : waveAmplitude;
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
