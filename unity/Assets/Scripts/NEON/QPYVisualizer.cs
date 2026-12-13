// Last Neon — QPYVisualizer: renders the QPY SPATIAL program in-world.
// Nodes are glowing spheres/structures above regions, influence fields are
// translucent spheres, migration paths are lines. Admin commands:
// Show / Hide / AddNode (Marcus only).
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
        }

        private void SpawnField(QpyNode node, Vector3 pos)
        {
            var go = GameObject.CreatePrimitive(PrimitiveType.Sphere);
            go.name = "QPY_Field_" + node.id;
            go.transform.position = pos - Vector3.up * nodeHoverHeight * 0.5f;
            float diameter = Mathf.Max(2f, node.radius * 2f * Mathf.Clamp(node.strength, 0.2f, 3f));
            go.transform.localScale = Vector3.one * diameter;
            var col = go.GetComponent<Collider>();
            if (col != null) Destroy(col);
            var rend = go.GetComponent<Renderer>();
            if (rend != null)
            {
                rend.material = fieldMaterial != null ? new Material(fieldMaterial) : new Material(Shader.Find("Universal Render Pipeline/Lit"));
                Color c = KindColor(node.kind);
                c.a = 0.12f;
                rend.material.color = c;
                rend.material.SetFloat("_Surface", 1f); // transparent in URP Lit
                rend.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            }
            go.transform.SetParent(transform, true);
            _spawned.Add(go);
        }

        private void SpawnPath(Vector3 a, Vector3 b)
        {
            var go = new GameObject("QPY_Path");
            go.transform.SetParent(transform, true);
            var line = go.AddComponent<LineRenderer>();
            line.positionCount = 3;
            Vector3 mid = (a + b) * 0.5f + Vector3.up * 3f;
            line.SetPositions(new[] { a, mid, b });
            line.startWidth = 0.25f;
            line.endWidth = 0.25f;
            if (pathMaterial != null) line.material = pathMaterial;
            line.startColor = wardColor;
            line.endColor = amplifierColor;
            _spawned.Add(go);
        }

        private void ClearSpawned()
        {
            foreach (var go in _spawned)
                if (go != null) Destroy(go);
            _spawned.Clear();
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
