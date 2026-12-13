// Last Neon — SCIPanel: Self-Critical Intelligence view. Claims with
// confidence and evidence, the error journal, and NEON's self-critique
// sentence. Cycle: generate → criticise → verify → correct.
using System.Text;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.UI; // Branding: transparent monochrome UI

namespace LastNeon.NEON
{
    public class SCIPanel : MonoBehaviour
    {
        [Header("UI")]
        public GameObject panelRoot;
        public Text titleText;
        public Text claimsText;
        public Text errorsText;
        public Text selfCritiqueText;
        public Button refreshButton;

        private void Awake()
        {
            // Panel NEON-a: widoczny wylacznie w sesji admina (ukryte logowanie).
            if (GetComponent<LastNeon.Core.AdminGate>() == null) gameObject.AddComponent<LastNeon.Core.AdminGate>();
            if (titleText != null) titleText.text = "SCI — samokrytyczna inteligencja NEON-a";
            if (refreshButton != null) refreshButton.onClick.AddListener(Refresh);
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
                if (claimsText != null) claimsText.text = "SCI niedostępne: brak klienta NEON.";
                return;
            }
            client.FetchSciClaims(RenderClaims);
            client.FetchSciErrors(RenderErrors);
        }

        private void RenderClaims(SciClaimsResponse resp)
        {
            if (claimsText == null) return;
            if (resp == null || resp.claims == null || resp.claims.Length == 0)
            {
                claimsText.text = "TWIERDZENIA: brak danych (offline?).";
                return;
            }
            var sb = new StringBuilder();
            sb.AppendLine("TWIERDZENIA NEON-a:");
            foreach (var c in resp.claims)
            {
                if (c == null) continue;
                sb.AppendLine($"• [{StatusPl(c.status)}] {c.claim}");
                sb.AppendLine($"   pewność: {c.confidence:P0} | dowód: {c.evidence}");
                if (!string.IsNullOrEmpty(c.correction))
                    sb.AppendLine($"   poprawka: {c.correction}");
            }
            claimsText.text = sb.ToString();
        }

        private void RenderErrors(SciErrorsResponse resp)
        {
            if (errorsText != null)
            {
                if (resp == null || resp.errors == null || resp.errors.Length == 0)
                {
                    errorsText.text = "DZIENNIK BŁĘDÓW: pusty — brak wykrytych błędów.";
                }
                else
                {
                    var sb = new StringBuilder();
                    sb.AppendLine("DZIENNIK BŁĘDÓW I POPRAWEK:");
                    foreach (var e in resp.errors)
                    {
                        if (e == null) continue;
                        sb.AppendLine($"• {e.claimId}: {e.error}");
                        sb.AppendLine($"   naprawa: {e.fix}");
                    }
                    errorsText.text = sb.ToString();
                }
            }
            if (selfCritiqueText != null)
            {
                selfCritiqueText.text = resp != null && !string.IsNullOrEmpty(resp.selfCritiqueSentence)
                    ? "Samokrytyka NEON-a: „" + resp.selfCritiqueSentence + "”"
                    : "Samokrytyka NEON-a: brak zdania.";
            }
        }

        private static string StatusPl(string status)
        {
            switch (status)
            {
                case "Verified": return "zweryfikowane";
                case "Corrected": return "poprawione";
                case "Refuted": return "obalone";
                default: return "niezweryfikowane";
            }
        }
    }
}
