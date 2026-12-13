// Last Neon — QPYVisualizer: renders the QPY SPATIAL program in-world.
// KOD JAK WZORY ATOMOW (art direction Wiktora): wezly QPY jako atomy
// (jadro + orbity elektronow: pierscienie i krazace elektrony), pola wplywu
// jako chmury atomowe (polprzezroczyste chmury prawdopodobienstwa), krawedzie
// jako wiazania molekularne (pojedyncze/podwojne/potrojne wg sily polaczenia).
// Admin commands: Show / Hide / AddNode (Marcus only).
using System.Collections.Generic;
using UnityEngine;

namespace LastNeon.NEON
{
    public class QPYVisualizer : MonoBehaviour
    {
        [Header("Rendering")]
        public Material nodeMaterial;
        public Material fieldMaterial;
        public Material pathMaterial;
        public float nodeScale = 1.2f;
        public float nodeHoverHeight = 12f;
        public Color wardColor = new Color(0.2f, 1f, 0.9f);
        public Color amplifierColor = new Color(1f, 0.6f, 0.2f);
        public Color sensorColor = new Color(0.6f, 0.4f, 1f);

        [Header("Region anchors (name -> world position)")]
        public List<RegionAnchor> regionAnchors = new List<RegionAnchor>();

        [System.Serializable]
        public class RegionAnchor
        {
            public string region = "BielskoBiala";
            public Vector3 position;
        }

        public bool Visible { get; private set; } = true;

        private readonly List<GameObject> _spawned = new List<GameObject>();
        private QpyProgramResponse _program;
        private float _pulsePhase;

        // Atomowa wizualizacja: elektrony krazace po orbitach + chmury prawdopodobienstwa.
        private class Electron
        {
            public GameObject go;
            public Vector3 center;
            public float radius;
            public float speed;
            public float phase;
            public Vector3 axisU;
            public Vector3 axisV;
        }

        private class ProbabilityCloud
        {
            public GameObject go;
            public float baseScale;
            public float phase;
            public Material material;
            public Color baseColor;
        }

        private readonly List<Electron> _electrons = new List<Electron>();
        private readonly List<ProbabilityCloud> _clouds = new List<ProbabilityCloud>();
        private readonly List<GameObject> _orbitRings = new List<GameObject>();

        private void Start()
        {
            // Wizualizacja QPY i komendy admina: tylko sesja admina.
            if (GetComponent<LastNeon.Core.AdminGate>() == null) gameObject.AddComponent<LastNeon.Core.AdminGate>();
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnQpyProgram += ApplyProgram;
            Refresh();
        }

        private void OnDestroy()
        {
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnQpyProgram -= ApplyProgram;
        }

        private void Update()
        {
            _pulsePhase += Time.deltaTime * 2f;
            float pulse = 1f + Mathf.Sin(_pulsePhase) * 0.08f;
            foreach (var go in _spawned)
            {
                if (go == null) continue;
                if (go.name.StartsWith("QPY_Node"))
                    go.transform.localScale = Vector3.one * nodeScale * pulse;
            }
            // Elektrony kraza po orbitach atomow QPY.
            for (int i = 0; i < _electrons.Count; i++)
            {
                Electron e = _electrons[i];
                if (e.go == null) continue;
                float angle = e.phase + Time.time * e.speed;
                e.go.transform.position = e.center + (e.axisU * Mathf.Cos(angle) + e.axisV * Mathf.Sin(angle)) * e.radius;
            }
            // Pierscienie orbitalne powoli sie obracaja (precesja orbit).
            for (int i = 0; i < _orbitRings.Count; i++)
            {
                if (_orbitRings[i] == null) continue;
                _orbitRings[i].transform.Rotate(Vector3.up, Time.deltaTime * 12f, Space.World);
            }
            // Chmury prawdopodobienstwa: pulsowanie skali i gestosci (atomowa niepewnosc pola).
            for (int i = 0; i < _clouds.Count; i++)
            {
                ProbabilityCloud cloud = _clouds[i];
                if (cloud.go == null) continue;
                float wave = 1f + Mathf.Sin(_pulsePhase * 0.7f + cloud.phase) * 0.12f;
                cloud.go.transform.localScale = Vector3.one * cloud.baseScale * wave;
                if (cloud.material != null)
                {
                    Color c = cloud.baseColor;
                    c.a = cloud.baseColor.a * (0.75f + 0.25f * Mathf.Sin(_pulsePhase + cloud.phase));
                    cloud.material.color = c;
                }
            }
        }

        public void Refresh()
        {
            NeonCoreClient.Instance?.FetchQpyProgram(ApplyProgram);
        }

        public void ApplyProgram(QpyProgramResponse program)
        {
            if (program == null) return;
            _program = program;
            Rebuild();
        }

        private void Rebuild()
        {
            ClearSpawned();
            if (_program == null || _program.nodes == null) return;

            var byId = new Dictionary<string, Vector3>();
            foreach (var node in _program.nodes)
            {
                if (node == null) continue;
                Vector3 pos = NodeWorldPosition(node);
                byId[node.id] = pos;
                SpawnNode(node, pos);
                SpawnField(node, pos);
            }

            // Migration / influence paths as lines between linked nodes.
            if (_program.edges != null)
            {
                foreach (var edge in _program.edges)
                {
                    if (string.IsNullOrEmpty(edge)) continue;
                    var parts = edge.Split(new[] { "->" }, System.StringSplitOptions.None);
                    if (parts.Length != 2) continue;
                    if (byId.TryGetValue(parts[0].Trim(), out var a) && byId.TryGetValue(parts[1].Trim(), out var b))
                        SpawnPath(a, b);
                }
            }
            ApplyVisibility();
        }

        private Vector3 NodeWorldPosition(QpyNode node)
        {
            // Explicit coordinates win; otherwise anchor above the region.
            if (node.x != 0f || node.y != 0f || node.z != 0f)
                return new Vector3(node.x, node.y + nodeHoverHeight, node.z);
            foreach (var a in regionAnchors)
                if (string.Equals(a.region, node.region, System.StringComparison.OrdinalIgnoreCase))
                    return a.position + Vector3.up * nodeHoverHeight;
            return transform.position + Vector3.up * nodeHoverHeight;
        }

        private Color KindColor(string kind)
        {
            if (string.Equals(kind, "Amplifier", System.StringComparison.OrdinalIgnoreCase)) return amplifierColor;
            if (string.Equals(kind, "Sensor", System.StringComparison.OrdinalIgnoreCase)) return sensorColor;
            return wardColor;
        }

        private void SpawnNode(QpyNode node, Vector3 pos)
        {
            var go = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            go.name = "QPY_Node_" + node.id;
            go.transform.position = pos;
            go.transform.localScale = Vector3.one * nodeScale;
            var col = go.GetComponent<Collider>();
            if (col != null) Destroy(col);
            var rend = go.GetComponent<Renderer>();
            if (rend != null)
            {
                rend.material = nodeMaterial != null ? new Material(nodeMaterial) : new Material(Shader.Find("Universal Render Pipeline/Lit"));
                rend.material.color = KindColor(node.kind);
                if (rend.material.HasProperty("_EmissionColor"))
                {
                    rend.material.EnableKeyword("_EMISSION");
                    rend.material.SetColor("_EmissionColor", KindColor(node.kind) * 2f);
                }
            }
            var lightGo = new GameObject("QPY_NodeLight");
            lightGo.transform.SetParent(go.transform, false);
            var light = lightGo.AddComponent<Light>();
            light.type = LightType.Point;
            light.color = KindColor(node.kind);
            light.intensity = 1.5f;
            light.range = 10f;
            go.transform.SetParent(transform, true);
            _spawned.Add(go);
            SpawnOrbits(node, pos);
        }

        /// <summary>Orbity elektronow atomu QPY: 3 pierscienie orbitalne + krazace elektrony (atomowe czastki).</summary>
        private void SpawnOrbits(QpyNode node, Vector3 center)
        {
            Color color = KindColor(node.kind);
            int orbitCount = 3;
            for (int o = 0; o < orbitCount; o++)
            {
                float radius = nodeScale * (2.2f + o * 1.1f) * Mathf.Clamp(node.strength, 0.5f, 2f);
                Quaternion tilt = Quaternion.Euler(o * 55f, o * 70f, o * 25f);
                Vector3 axisU = tilt * Vector3.right;
                Vector3 axisV = tilt * Vector3.forward;

                // Pierscien orbitalny (LineRenderer po okregu).
                var ringGo = new GameObject("QPY_Orbit_" + node.id + "_" + o);
                ringGo.transform.SetParent(transform, true);
                ringGo.transform.position = center;
                var line = ringGo.AddComponent<LineRenderer>();
                int segments = 48;
                line.positionCount = segments + 1;
                line.useWorldSpace = false;
                for (int s = 0; s <= segments; s++)
                {
                    float angle = (float)s / segments * Mathf.PI * 2f;
                    line.SetPosition(s, (axisU * Mathf.Cos(angle) + axisV * Mathf.Sin(angle)) * radius);
                }
                line.startWidth = 0.06f;
                line.endWidth = 0.06f;
                if (pathMaterial != null) line.material = pathMaterial;
                line.startColor = color;
                line.endColor = color;
                _spawned.Add(ringGo);
                _orbitRings.Add(ringGo);

                // Elektron: mala swiecaca kula krazaca po orbicie.
                var electronGo = GameObject.CreatePrimitive(PrimitiveType.Sphere);
                electronGo.name = "QPY_Electron_" + node.id + "_" + o;
                electronGo.transform.localScale = Vector3.one * nodeScale * 0.28f;
                var col = electronGo.GetComponent<Collider>();
                if (col != null) Destroy(col);
                var rend = electronGo.GetComponent<Renderer>();
                if (rend != null)
                {
                    rend.material = nodeMaterial != null ? new Material(nodeMaterial) : new Material(Shader.Find("Universal Render Pipeline/Lit"));
                    rend.material.color = color;
                    if (rend.material.HasProperty("_EmissionColor"))
                    {
                        rend.material.EnableKeyword("_EMISSION");
                        rend.material.SetColor("_EmissionColor", color * 3f);
                    }
                }
                electronGo.transform.SetParent(transform, true);
                _spawned.Add(electronGo);
                _electrons.Add(new Electron
                {
                    go = electronGo,
                    center = center,
                    radius = radius,
                    speed = 1.6f + o * 0.5f,
                    phase = o * 2.1f,
                    axisU = axisU,
                    axisV = axisV
                });
            }
        }

        /// <summary>Pole wplywu jako chmura atomowa: dwie polprzezroczyste powloki prawdopodobienstwa (wewnetrzna gestsza).</summary>
        private void SpawnField(QpyNode node, Vector3 pos)
        {
            float diameter = Mathf.Max(2f, node.radius * 2f * Mathf.Clamp(node.strength, 0.2f, 3f));
            SpawnCloudShell(node, pos, diameter, 0.10f);
            SpawnCloudShell(node, pos, diameter * 0.62f, 0.18f);
        }

        private void SpawnCloudShell(QpyNode node, Vector3 pos, float diameter, float alpha)
        {
            var go = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            go.name = "QPY_Field_" + node.id;
            go.transform.position = pos - Vector3.up * nodeHoverHeight * 0.5f;
            go.transform.localScale = Vector3.one * diameter;
            var col = go.GetComponent<Collider>();
            if (col != null) Destroy(col);
            Material mat = null;
            Color c = KindColor(node.kind);
            c.a = alpha;
            var rend = go.GetComponent<Renderer>();
            if (rend != null)
            {
                mat = fieldMaterial != null ? new Material(fieldMaterial) : new Material(Shader.Find("Universal Render Pipeline/Lit"));
                mat.color = c;
                mat.SetFloat("_Surface", 1f); // transparent in URP Lit
                rend.material = mat;
                rend.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            }
            go.transform.SetParent(transform, true);
            _spawned.Add(go);
            _clouds.Add(new ProbabilityCloud
            {
                go = go,
                baseScale = diameter,
                phase = UnityEngine.Random.Range(0f, Mathf.PI * 2f),
                material = mat,
                baseColor = c
            });
        }

        /// <summary>
        /// Wiazanie molekularne miedzy atomami QPY: krotkie polaczenie = wiazanie potrojne,
        /// srednie = podwojne, dlugie = pojedyncze (sila wiazania jak w chemii).
        /// </summary>
        private void SpawnPath(Vector3 a, Vector3 b)
        {
            float distance = Vector3.Distance(a, b);
            int bondOrder = distance < 400f ? 3 : distance < 1200f ? 2 : 1;
            Vector3 dir = (b - a).normalized;
            Vector3 side = Vector3.Cross(dir, Vector3.up);
            if (side.sqrMagnitude < 0.01f) side = Vector3.right;
            side.Normalize();
            float offsetStep = 0.5f;
            for (int i = 0; i < bondOrder; i++)
            {
                float offset = bondOrder == 1 ? 0f : (i - (bondOrder - 1) * 0.5f) * offsetStep;
                var go = new GameObject("QPY_Bond_x" + bondOrder);
                go.transform.SetParent(transform, true);
                var line = go.AddComponent<LineRenderer>();
                line.positionCount = 3;
                Vector3 mid = (a + b) * 0.5f + Vector3.up * 3f + side * offset;
                line.SetPositions(new[] { a + side * offset, mid, b + side * offset });
                line.startWidth = 0.14f;
                line.endWidth = 0.14f;
                if (pathMaterial != null) line.material = pathMaterial;
                line.startColor = wardColor;
                line.endColor = amplifierColor;
                _spawned.Add(go);
            }
        }

        private void ClearSpawned()
        {
            foreach (var go in _spawned)
                if (go != null) Destroy(go);
            _spawned.Clear();
            _electrons.Clear();
            _clouds.Clear();
            _orbitRings.Clear();
        }

        private void ApplyVisibility()
        {
            foreach (var go in _spawned)
                if (go != null) go.SetActive(Visible);
        }

        // ------------------------------------------------ admin commands
        /// <summary>Admin command: Show. Marcus (admin) only.</summary>
        public void Show()
        {
            Visible = true;
            ApplyVisibility();
        }

        /// <summary>Admin command: Hide.</summary>
        public void Hide()
        {
            Visible = false;
            ApplyVisibility();
        }

        /// <summary>Admin command: AddNode — places a QPY node in-world and re-evaluates the field.</summary>
        public void AddNode(string region, string kind, Vector3 worldPosition, float radius = 50f, float strength = 1f)
        {
            if (!CoreBridge.IsPlayerAdmin())
            {
                Debug.LogWarning("[QPY] AddNode denied: admin only.");
                return;
            }
            if (_program == null) _program = new QpyProgramResponse { ok = true };
            var nodes = new List<QpyNode>(_program.nodes ?? System.Array.Empty<QpyNode>());
            nodes.Add(new QpyNode
            {
                id = "admin_" + System.DateTimeOffset.UtcNow.ToUnixTimeSeconds(),
                region = region,
                kind = kind,
                x = worldPosition.x,
                y = worldPosition.y,
                z = worldPosition.z,
                radius = radius,
                strength = strength
            });
            _program.nodes = nodes.ToArray();
            Rebuild();
            NeonCoreClient.Instance?.EvaluateQpy(region, kind == "Ward" ? "SeismicShield" : "Amplify", resp =>
            {
                if (resp != null)
                    Debug.Log("[QPY] " + region + ": " + resp.verdict + " (field " + resp.fieldStrength + ")");
            });
            NeonCoreClient.Instance?.SendAdminMessage("QPY AddNode: " + kind + " @ " + region);
        }

        /// <summary>Parses a text admin command: "Show", "Hide", "AddNode &lt;region&gt; &lt;kind&gt;".</summary>
        public void ExecuteAdminCommand(string command, Vector3 atPosition)
        {
            if (string.IsNullOrEmpty(command)) return;
            var parts = command.Trim().Split(' ');
            if (parts.Length == 0) return;
            if (string.Equals(parts[0], "Show", System.StringComparison.OrdinalIgnoreCase)) Show();
            else if (string.Equals(parts[0], "Hide", System.StringComparison.OrdinalIgnoreCase)) Hide();
            else if (string.Equals(parts[0], "AddNode", System.StringComparison.OrdinalIgnoreCase))
            {
                string region = parts.Length > 1 ? parts[1] : CoreBridge.GetCurrentRegionName();
                string kind = parts.Length > 2 ? parts[2] : "Ward";
                AddNode(region, kind, atPosition);
            }
        }
    }
}
