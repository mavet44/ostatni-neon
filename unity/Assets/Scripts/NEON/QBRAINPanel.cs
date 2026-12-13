// Last Neon — QBRAINPanel: Q-BRAIN 4D view. Time is a computational
// variable: the panel shows the world timeline, variant projections
// (simulations a few generations ahead) and forecasts (seismic risk,
// species migrations).
using System.Text;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.UI; // Branding: transparent monochrome UI

namespace LastNeon.NEON
{
    public class QBRAINPanel : MonoBehaviour
    {
        [Header("UI")]
        public GameObject panelRoot;
        public Text titleText;
        public Text timelineText;
        public Text projectionText;
        public Text forecastText;
        public Button refreshButton;
        public Button projectButton;
        public Dropdown subjectDropdown;

        [Header("Projection")]
        public int generationsAhead = 5;
        public string[] subjects = { "NeonWolf", "RustGolem", "RuneCrow", "Seismicity" };
        public string[] variants = { "baseline", "guilty-world", "clean-world" };

        private int _variantIndex;

        private void Awake()
        {
            // Panel NEON-a: widoczny wylacznie w sesji admina (ukryte logowanie).
            if (GetComponent<LastNeon.Core.AdminGate>() == null) gameObject.AddComponent<LastNeon.Core.AdminGate>();
            if (titleText != null) titleText.text = "Q-BRAIN 4D — czas jako zmienna obliczeniowa";
            if (refreshButton != null) refreshButton.onClick.AddListener(Refresh);
            if (projectButton != null) projectButton.onClick.AddListener(ProjectSelected);
            if (subjectDropdown != null)
            {
                subjectDropdown.ClearOptions();
                subjectDropdown.AddOptions(new System.Collections.Generic.List<string>(subjects));
            }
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
            var client = NeonCoreClient.Instance;
            if (client == null)
            {
                SetText(timelineText, "Q-BRAIN niedostępny: brak klienta NEON.");
                return;
            }
            client.FetchQBrainTimeline(RenderTimeline);
            client.FetchQBrainForecast(RenderForecast);
        }

        private void RenderTimeline(QBrainTimelineResponse resp)
        {
            if (timelineText == null) return;
            if (resp == null || resp.entries == null || resp.entries.Length == 0)
            {
                timelineText.text = "Oś czasu: brak danych (offline?).";
                return;
            }
            var sb = new StringBuilder();
            sb.AppendLine("OŚ CZASU (przeszłość → projekcje):");
            foreach (var e in resp.entries)
            {
                if (e == null) continue;
                sb.AppendLine($"[{e.timeOffsetDays:+0.0;-0.0} d] {e.label}: {e.eventText} (p={e.probability:P0})");
            }
            timelineText.text = sb.ToString();
        }

        private void RenderForecast(QBrainForecastResponse resp)
        {
            if (forecastText == null) return;
            if (resp == null)
            {
                forecastText.text = "Prognoza niedostępna.";
                return;
            }
            forecastText.text =
                "PROGNOZY Q-BRAIN:\n" +
                $"Ryzyko sejsmiczne: {resp.seismicRiskRegion} ({resp.seismicRisk:P0})\n" +
                $"Migracja: {resp.migrationSpecies} → {resp.migrationDirection}\n" +
                resp.summary;
        }

        public void ProjectSelected()
        {
            var client = NeonCoreClient.Instance;
            if (client == null) return;
            string subject = subjects[0];
            if (subjectDropdown != null && subjectDropdown.value < subjects.Length)
                subject = subjects[subjectDropdown.value];
            string variant = variants[_variantIndex % variants.Length];
            _variantIndex++;
            SetText(projectionText, $"Symuluję wariant '{variant}' dla {subject} ({generationsAhead} pokoleń w przód)...");
            client.ProjectQBrain(subject, generationsAhead, variant, resp =>
            {
                if (projectionText == null) return;
                projectionText.text = resp == null
                    ? "Projekcja nieudana."
                    : $"PROJEKCJA [{variant}] {resp.subject} (pewność {resp.confidence:P0}):\n{resp.projection}";
            });
        }

        private static void SetText(Text t, string value)
        {
            if (t != null) t.text = value;
        }
    }
}
