// Last Neon - KarmaSystem.cs
// NEON JEST KARMA: los = kim jestes (FateSystem, moralnosc), karma = co do ciebie wraca.
// Kazdy czyn odkłada sie w ksiedze karmy i wraca po czasie (Q-BRAIN: konsekwencje
// odroczone i proporcjonalne - wiekszy czyn wraca pozniej, ale mocniej).
// Zla karma: lowcy nagrod, wrogosc NPC, zamkniete portale, burze, agresja stworzen, pech w lootach.
// Dobra karma: blogoslawienstwa NEON-a, bezpieczne morze, zaufanie NPC, lepszy loot.
// NEON komentuje karme glosem (NeonVoice); decyzje karmiczne trafiaja do ksiegi decyzji.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.NEON
{
    [Serializable]
    public class KarmaLedgerEntry
    {
        public string deedType;
        public int amount;               // + dobra, - zla
        public float dueGameMinutes;     // termin powrotu (minuty czasu gry)
        public string createdUtc;
        public bool returned;
        public string returnDescription; // co wrocilo do gracza
    }

    public class KarmaSystem : MonoBehaviour
    {
        public static KarmaSystem Instance { get; private set; }

        [Header("Karma")]
        public int MinKarma = -100;
        public int MaxKarma = 100;
        [Tooltip("Ile minut czasu gry mija w 1 sekundzie rzeczywistej (jak CorpseSystem).")]
        public float gameMinutesPerRealSecond = 0.5f;
        [Tooltip("Bazowe opoznienie powrotu karmy (minuty gry); wieksze czyny wracaja pozniej.")]
        public float baseReturnDelayMinutes = 60f;
        public float delayPerKarmaPoint = 12f;

        [Header("Progi")]
        public int portalLockThreshold = -40;   // karma <= -40 zamyka portale NEON-a
        public int bountyKarmaThreshold = -55;  // powrot zlej karmy <= -55 moze wezwac lowcow

        /// <summary>Biezaca karma -100..100 (odrebna od moralnosci losu).</summary>
        public int KarmaScore { get; private set; }

        public float GameMinutes { get; private set; }

        private readonly List<KarmaLedgerEntry> _ledger = new List<KarmaLedgerEntry>();
        public IReadOnlyList<KarmaLedgerEntry> Ledger { get { return _ledger; } }

        public event Action<int, int> OnKarmaChanged;                 // stara, nowa
        public event Action<KarmaLedgerEntry> OnKarmaReturned;        // powrot karmy do gracza
        public event Action<KarmaLedgerEntry> OnKarmaRecorded;        // nowy wpis w ksiedze

        private float _decayTimer;

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
        }

        private void Update()
        {
            GameMinutes += Time.deltaTime * gameMinutesPerRealSecond;
            ProcessReturns();
            // Karma powoli sie wyrownuje (po powrocie konsekwencji bilans wraca ku zeru).
            _decayTimer += Time.deltaTime;
            if (_decayTimer >= 30f)
            {
                _decayTimer = 0f;
                if (KarmaScore > 0) SetKarma(KarmaScore - 1);
                else if (KarmaScore < 0) SetKarma(KarmaScore + 1);
            }
        }

        // ---------- Rejestracja czynow ----------

        /// <summary>Zarejestruj czyn w ksiedze karmy (wywolywane z FateSystem.CommitDeed).</summary>
        public void RegisterDeed(DeedType deed, int weight)
        {
            if (deed == DeedType.None || weight == 0) return;
            AddKarma(weight, deed.ToString());
        }

        /// <summary>Dodaj karme: zmienia bilans i odklada powrot konsekwencji w czasie.</summary>
        public void AddKarma(int amount, string deedType)
        {
            if (amount == 0) return;
            SetKarma(KarmaScore + amount);
            float delay = baseReturnDelayMinutes + Mathf.Abs(amount) * delayPerKarmaPoint;
            var entry = new KarmaLedgerEntry
            {
                deedType = deedType ?? "Deed",
                amount = amount,
                dueGameMinutes = GameMinutes + delay,
                createdUtc = DateTime.UtcNow.ToString("o"),
                returned = false,
                returnDescription = string.Empty
            };
            _ledger.Add(entry);
            if (OnKarmaRecorded != null) OnKarmaRecorded.Invoke(entry);
            AnnounceKarmaPending(entry);
            ReportKarmaDecision(entry, "karma odlozona do powrotu");
        }

        private void SetKarma(int value)
        {
            int clamped = Mathf.Clamp(value, MinKarma, MaxKarma);
            if (clamped == KarmaScore) return;
            int before = KarmaScore;
            KarmaScore = clamped;
            if (OnKarmaChanged != null) OnKarmaChanged.Invoke(before, KarmaScore);
        }

        // ---------- Powroty karmy ----------

        private void ProcessReturns()
        {
            for (int i = 0; i < _ledger.Count; i++)
            {
                KarmaLedgerEntry entry = _ledger[i];
                if (entry.returned || GameMinutes < entry.dueGameMinutes) continue;
                entry.returned = true;
                entry.returnDescription = entry.amount < 0 ? ApplyBadKarmaReturn(entry) : ApplyGoodKarmaReturn(entry);
                if (OnKarmaReturned != null) OnKarmaReturned.Invoke(entry);
                ReportKarmaDecision(entry, entry.returnDescription);
            }
        }

        private string ApplyBadKarmaReturn(KarmaLedgerEntry entry)
        {
            int severity = Mathf.Abs(entry.amount);
            var effects = new List<string>();

            // Lowcy nagrod: powrot ciezkiej zlej karmy wyznacza nagrode za glowe.
            if (KarmaScore <= bountyKarmaThreshold || severity >= 20)
            {
                LastNeon.NPC.ReputationSystem rep = LastNeon.NPC.ReputationSystem.Instance;
                if (rep != null) rep.ForceBounty(100 + severity * 10, "karma NEON-a: " + entry.deedType);
                effects.Add("łowcy nagród ruszają na twój trop");
            }
            // Wrogosc NPC: plotka o powrocie karmy.
            LastNeon.NPC.ReputationSystem reputation = LastNeon.NPC.ReputationSystem.Instance;
            if (reputation != null)
            {
                GameManager gm = GameManager.Instance;
                Vector3 pos = gm != null && gm.PlayerObject != null ? gm.PlayerObject.transform.position : Vector3.zero;
                string region = gm != null ? gm.CurrentPlayerRegion().ToString() : "BielskoBiala";
                reputation.ReportDeedWitnessed("KarmaReturn", -Mathf.Clamp(severity * 0.2f, 1f, 5f), pos, region);
                effects.Add("NPC czują twój ciężar");
            }
            if (!PortalsOpen) effects.Add("portale NEON-a pozostają zamknięte");
            effects.Add("burze i stworzenia cię nie oszczędzą");
            if (NeonVoice.Instance != null) NeonVoice.Instance.AnnounceKarmaReturn(false, entry.deedType);
            return "Zła karma wraca: " + string.Join(", ", effects.ToArray()) + ".";
        }

        private string ApplyGoodKarmaReturn(KarmaLedgerEntry entry)
        {
            var effects = new List<string>();
            GameManager gm = GameManager.Instance;
            if (gm != null && gm.PlayerObject != null)
            {
                SurvivalStats stats = gm.PlayerObject.GetComponent<SurvivalStats>();
                if (stats != null && stats.IsAlive)
                {
                    stats.Heal(10f + entry.amount);
                    stats.RestoreMana(15f);
                    effects.Add("błogosławieństwo NEON-a leczy i ładuje manę");
                }
            }
            LastNeon.NPC.ReputationSystem reputation = LastNeon.NPC.ReputationSystem.Instance;
            if (reputation != null && gm != null && gm.PlayerObject != null)
            {
                reputation.ReportDeedWitnessed("KarmaBlessing", Mathf.Clamp(entry.amount * 0.2f, 1f, 4f),
                    gm.PlayerObject.transform.position, gm.CurrentPlayerRegion().ToString());
                effects.Add("NPC ufają ci bardziej");
            }
            effects.Add("morze jest dla ciebie łagodniejsze");
            if (NeonVoice.Instance != null) NeonVoice.Instance.AnnounceKarmaReturn(true, entry.deedType);
            return "Dobra karma wraca: " + string.Join(", ", effects.ToArray()) + ".";
        }

        private void AnnounceKarmaPending(KarmaLedgerEntry entry)
        {
            if (NeonVoice.Instance == null) return;
            if (entry.amount <= -15)
                NeonVoice.Instance.Speak("NEON: Zapisałem twój czyn. Karma wraca do każdego — do ciebie też wróci.");
            else if (entry.amount >= 10)
                NeonVoice.Instance.Speak("NEON: Widzę twoje dobro. Nie pozostanie bez odpowiedzi.");
        }

        /// <summary>Decyzja karmiczna do ksiegi odpowiedzialnosci (NEON core / lokalnie).</summary>
        private void ReportKarmaDecision(KarmaLedgerEntry entry, string effect)
        {
            GameManager gm = GameManager.Instance;
            if (gm == null || gm.NeonClient == null) return;
            string accountId = gm.CurrentAccount != null ? gm.CurrentAccount.accountId : "unknown";
            string playerName = gm.CurrentAccount != null ? gm.CurrentAccount.displayName : "Player";
            var report = new DeedReport
            {
                accountId = accountId,
                playerName = playerName,
                deedType = "Karma:" + entry.deedType,
                weight = entry.amount,
                moralityAfter = KarmaScore,
                regionId = gm.CurrentPlayerRegion().ToString(),
                timestampUtc = DateTime.UtcNow.ToString("o"),
                note = effect
            };
            gm.ReportDeedToNeon(report);
        }

        // ---------- Wplywy karmy na swiat ----------

        /// <summary>Czy portale NEON-a sa otwarte (zla karma je zamyka).</summary>
        public bool PortalsOpen { get { return KarmaScore > portalLockThreshold; } }

        /// <summary>Mnoznik bezpieczenstwa morza: dobra karma <1 (lagodnie), zla >1 (burzliwie).</summary>
        public float SeaSafetyMultiplier { get { return Mathf.Clamp(1f - KarmaScore / 200f, 0.55f, 1.5f); } }

        /// <summary>Mnoznik agresji stworzen: zla karma przyciaga ataki.</summary>
        public float CreatureAggressionMultiplier { get { return Mathf.Clamp(1f - KarmaScore / 180f, 0.7f, 1.6f); } }

        /// <summary>Mnoznik szczescia w lootach: dobra karma nagradza, zla karze pechem.</summary>
        public float LootLuckMultiplier { get { return Mathf.Clamp(1f + KarmaScore / 250f, 0.6f, 1.4f); } }

        /// <summary>Zaufanie NPC z karmy (dodatek do reputacji; NPC czuja karme, choc nie znaja prawdy).</summary>
        public float NpcTrustBonus { get { return KarmaScore * 0.15f; } }

        public string KarmaPathName
        {
            get { return KarmaScore >= 25 ? "Błogosławiona" : KarmaScore <= -25 ? "Przeklęta" : "Neutralna"; }
        }

        /// <summary>Tekst ksiegi karmy (panele NEON-a / HUD admina).</summary>
        public string GetLedgerText(int maxEntries = 12)
        {
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("KSIĘGA KARMY NEON-a (karma: " + KarmaScore + ", " + KarmaPathName + ")");
            int shown = 0;
            for (int i = _ledger.Count - 1; i >= 0 && shown < maxEntries; i--, shown++)
            {
                KarmaLedgerEntry e = _ledger[i];
                sb.AppendLine("• " + e.deedType + " (" + (e.amount >= 0 ? "+" : "") + e.amount + ")"
                    + (e.returned ? " → wróciła: " + e.returnDescription : " → wróci za " + Mathf.Max(0f, e.dueGameMinutes - GameMinutes).ToString("0") + " min gry"));
            }
            if (_ledger.Count == 0) sb.AppendLine("Brak wpisów. Karma każdego czynu wróci w swoim czasie.");
            return sb.ToString();
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.karmaScore = KarmaScore;
            var amounts = new List<int>();
            var dues = new List<float>();
            for (int i = 0; i < _ledger.Count; i++)
            {
                if (_ledger[i].returned) continue;
                amounts.Add(_ledger[i].amount);
                dues.Add(Mathf.Max(0f, _ledger[i].dueGameMinutes - GameMinutes));
            }
            save.karmaPendingAmounts = amounts.ToArray();
            save.karmaPendingDue = dues.ToArray();
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            KarmaScore = Mathf.Clamp(save.karmaScore, MinKarma, MaxKarma);
            _ledger.Clear();
            if (save.karmaPendingAmounts != null)
            {
                for (int i = 0; i < save.karmaPendingAmounts.Length; i++)
                {
                    float due = save.karmaPendingDue != null && i < save.karmaPendingDue.Length ? save.karmaPendingDue[i] : baseReturnDelayMinutes;
                    _ledger.Add(new KarmaLedgerEntry
                    {
                        deedType = "RestoredKarma",
                        amount = save.karmaPendingAmounts[i],
                        dueGameMinutes = GameMinutes + due,
                        createdUtc = DateTime.UtcNow.ToString("o"),
                        returned = false,
                        returnDescription = string.Empty
                    });
                }
            }
        }
    }
}
