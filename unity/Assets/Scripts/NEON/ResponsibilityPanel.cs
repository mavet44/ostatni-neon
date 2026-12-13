// Last Neon — ResponsibilityPanel: Algorithmic Responsibility ledger.
// Every NEON decision records premises, expected/actual effects and errors,
// chained by hashes; the admin (Marcus) can audit the chain for tampering.
using System.Text;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.UI; // Branding: transparent monochrome UI

namespace LastNeon.NEON
{
    public class ResponsibilityPanel : MonoBehaviour
    {
        [Header("UI")]
        public GameObject panelRoot;
        public Text titleText;
        public Text decisionsText;
        public Text auditText;
        public Button refreshButton;
        public Button auditButton;

        private void Awake()
        {
            // Panel NEON-a: widoczny wylacznie w sesji admina (ukryte logowanie).
            if (GetComponent<LastNeon.Core.AdminGate>() == null) gameObject.AddComponent<LastNeon.Core.AdminGate>();
            if (titleText != null) titleText.text = "Odpowiedzialność algorytmiczna — księga decyzji NEON-a";
            if (refreshButton != null) refreshButton.onClick.AddListener(Refresh);
            if (auditButton != null) auditButton.onClick.AddListener(RunAudit);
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
                if (decisionsText != null) decisionsText.text = "Księga niedostępna: brak klienta NEON.";
                return;
            }
            client.FetchResponsibilityDecisions(RenderDecisions);
        }

        private void RenderDecisions(ResponsibilityDecisionsResponse resp)
        {
            if (decisionsText == null) return;
            // Ksiega lokalna: karma i kontrakty NEON-a (decyzje karmiczne zapisywane zawsze, takze offline).
            string localLedger = string.Empty;
            if (KarmaSystem.Instance != null) localLedger += "\n" + KarmaSystem.Instance.GetLedgerText(6);
            if (LastNeon.Quests.ContractSystem.Instance != null) localLedger += "\n" + LastNeon.Quests.ContractSystem.Instance.GetLedgerText(6);
            if (resp == null || resp.decisions == null || resp.decisions.Length == 0)
            {
                decisionsText.text = "KSIĘGA DECYZJI: brak wpisów z serwera (offline?)." + localLedger;
                return;
            }
            var sb = new StringBuilder();
            sb.AppendLine("KSIĘGA DECYZJI NEON-a:");
            foreach (var d in resp.decisions)
            {
                if (d == null) continue;
                sb.AppendLine($"• [{d.id}] {d.decision}");
                sb.AppendLine($"   przesłanki: {d.premises}");
                sb.AppendLine($"   oczekiwany skutek: {d.expectedEffect}");
                sb.AppendLine($"   rzeczywisty skutek: {d.actualEffect}");
                if (!string.IsNullOrEmpty(d.error))
                    sb.AppendLine($"   BŁĄD: {d.error}");
                sb.AppendLine($"   hash: {ShortHash(d.hash)}");
            }
            decisionsText.text = sb.ToString() + localLedger;
        }

        public void RunAudit()
        {
            if (!CoreBridge.IsPlayerAdmin())
            {
                if (auditText != null) auditText.text = "Audyt dostępny tylko dla admina (Marcus).";
                return;
            }
            if (auditText != null) auditText.text = "Weryfikuję łańcuch hashy...";
            NeonCoreClient.Instance?.FetchResponsibilityAudit(resp =>
            {
                if (auditText == null) return;
                if (resp == null)
                {
                    auditText.text = "Audyt nieudany (offline?).";
                    return;
                }
                auditText.text = resp.chainIntact
                    ? $"AUDYT: łańcuch nienaruszony. {resp.verdict}"
                    : $"AUDYT: WYKRYTO MANIPULACJĘ — uszkodzone wpisy: {resp.tamperedEntries}. {resp.verdict}";
            });
        }

        private static string ShortHash(string hash)
        {
            if (string.IsNullOrEmpty(hash)) return "—";
            return hash.Length <= 12 ? hash : hash.Substring(0, 12) + "…";
        }
    }
}
