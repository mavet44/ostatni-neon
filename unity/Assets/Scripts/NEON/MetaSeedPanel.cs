// Last Neon — MetaSeedPanel: METASeed digital-brain view. Seven layers of
// the cognitive cycle: perception, memory, learning, reasoning, planning,
// world model, reflection — unifying Q-BRAIN, QPY and SCI.
using System.Text;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.UI; // Branding: transparent monochrome UI

namespace LastNeon.NEON
{
    public class MetaSeedPanel : MonoBehaviour
    {
        [Header("UI")]
        public GameObject panelRoot;
        public Text titleText;
        public Text layersText;
        public Text focusText;
        public Button refreshButton;
        public Button runCycleButton;

        [Header("Layer activity bars (optional, 7 sliders)")]
        public Slider[] layerSliders;

        [Header("METASeedy (optional)")]
        public Text seedsText;
        public Button evolveSeedButton;
        public Button rollbackSeedButton;
        public Button freezeSeedButton;

        private static readonly string[] LayerNamesPl =
        {
            "Percepcja", "Pamięć", "Uczenie", "Rozumowanie",
            "Planowanie", "Model świata", "Refleksja"
        };

        private void Awake()
        {
            // Panel NEON-a: widoczny wylacznie w sesji admina (ukryte logowanie).
            if (GetComponent<LastNeon.Core.AdminGate>() == null) gameObject.AddComponent<LastNeon.Core.AdminGate>();
            if (titleText != null) titleText.text = "METASeed — cykl poznawczy NEON-a";
            if (refreshButton != null) refreshButton.onClick.AddListener(Refresh);
            if (runCycleButton != null) runCycleButton.onClick.AddListener(RunCycle);
            if (evolveSeedButton != null) evolveSeedButton.onClick.AddListener(EvolveSeed);
            if (rollbackSeedButton != null) rollbackSeedButton.onClick.AddListener(RollbackSeed);
            if (freezeSeedButton != null) freezeSeedButton.onClick.AddListener(ToggleFreezeSeed);
            if (MetaSeedSystem.Instance != null)
                MetaSeedSystem.Instance.OnCoreSeedChanged += RenderSeeds;
        }

        private void OnDestroy()
        {
            if (MetaSeedSystem.Instance != null)
                MetaSeedSystem.Instance.OnCoreSeedChanged -= RenderSeeds;
        }

        public void EvolveSeed()
        {
            if (seedsText != null) seedsText.text = "Ewolucja METASeedów: mutacja, symulacja, SCI, selekcja...";
            MetaSeedSystem.Instance?.EvolveSeeds(force: true);
            RenderSeeds();
        }

        public void RollbackSeed()
        {
            MetaSeedSystem.Instance?.RollbackSeed();
            RenderSeeds();
        }

        public void ToggleFreezeSeed()
        {
            var system = MetaSeedSystem.Instance;
            if (system != null) system.FreezeSeed(!system.Frozen);
            RenderSeeds();
        }

        public void RenderSeeds()
        {
            if (seedsText == null) return;
            seedsText.text = MetaSeedSystem.Instance != null
                ? MetaSeedSystem.Instance.AdminText()
                : "METASeedy niedostępne: brak systemu seedów.";
        }

        private void OnEnable() { Branding.ApplyMonochrome(transform); Branding.ApplyAtomPattern(transform); Refresh(); }

        public void SetVisible(bool visible)
        {
            if (panelRoot != null) panelRoot.SetActive(visible);
            else gameObject.SetActive(visible);
            if (visible) Refresh();
        }

        public void Refresh()
        {
            NeonCoreClient.Instance?.FetchMetaSeedState(Render);
            MetaSeedSystem.Instance?.SyncWithCore();
            RenderSeeds();
            if (NeonCoreClient.Instance == null && layersText != null)
                layersText.text = "METASeed niedostępny: brak klienta NEON.";
        }

        public void RunCycle()
        {
            if (focusText != null) focusText.text = "Uruchamiam pełny cykl poznawczy...";
            NeonCoreClient.Instance?.RunMetaSeedCycle(Render);
        }

        private void Render(MetaSeedStateResponse resp)
        {
            if (resp == null)
            {
                if (layersText != null) layersText.text = "Brak danych METASeed.";
                return;
            }

            var sb = new StringBuilder();
            sb.AppendLine($"Cykl poznawczy nr {resp.cycleCount}:");
            for (int i = 0; i < LayerNamesPl.Length; i++)
            {
                MetaSeedLayer layer = FindLayer(resp, i);
                float activity = layer != null ? layer.activity : 0f;
                string output = layer != null ? layer.lastOutput : "—";
                sb.AppendLine($"{i + 1}. {LayerNamesPl[i]} [{Bar(activity)}] {activity:P0}");
                sb.AppendLine($"    {output}");
                if (layerSliders != null && i < layerSliders.Length && layerSliders[i] != null)
                    layerSliders[i].value = activity;
            }
            if (layersText != null) layersText.text = sb.ToString();
            if (focusText != null)
                focusText.text = "Aktualny fokus NEON-a: " + (string.IsNullOrEmpty(resp.currentFocus) ? "—" : resp.currentFocus);
        }

        private static MetaSeedLayer FindLayer(MetaSeedStateResponse resp, int index)
        {
            if (resp.layers == null) return null;
            string[] keys = { "Perception", "Memory", "Learning", "Reasoning", "Planning", "WorldModel", "Reflection" };
            foreach (var l in resp.layers)
            {
                if (l == null) continue;
                if (string.Equals(l.name, keys[index], System.StringComparison.OrdinalIgnoreCase)) return l;
            }
            return index < resp.layers.Length ? resp.layers[index] : null;
        }

        private static string Bar(float value)
        {
            int filled = Mathf.RoundToInt(Mathf.Clamp01(value) * 10f);
            return new string('█', filled) + new string('░', 10 - filled);
        }
    }
}
