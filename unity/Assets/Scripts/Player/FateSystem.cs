// Last Neon - FateSystem.cs
// Moralnoscc -100..100, czyny z wagami, sciezki czysty/neutralny/winny.
// Kazdy czyn zglaszany do NEON-a przez GameManager.NeonClient (null-check:
// klient NeonCoreClient z LastNeon.NEON moze jeszcze nie byc podpiety).
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class FateSystem : MonoBehaviour
    {
        public const int MinMorality = -100;
        public const int MaxMorality = 100;
        public const int CleanThreshold = 25;
        public const int GuiltyThreshold = -25;

        public int Morality { get; private set; }

        public FatePath CurrentPath
        {
            get
            {
                if (Morality >= CleanThreshold) return FatePath.Clean;
                if (Morality <= GuiltyThreshold) return FatePath.Guilty;
                return FatePath.Neutral;
            }
        }

        public event Action<DeedType, int, FatePath> OnDeedCommitted; // czyn, moralnosc po, sciezka
        public event Action<FatePath, FatePath> OnFatePathChanged;    // stara, nowa

        /// <summary>Wykonaj czyn: zmienia moralnosc wg wagi i zglasza go NEON-owi.</summary>
        public void CommitDeed(DeedType deed, string note = null)
        {
            if (deed == DeedType.None) return;
            FatePath before = CurrentPath;
            int weight = DeedWeights.GetWeight(deed);
            Morality = Mathf.Clamp(Morality + weight, MinMorality, MaxMorality);
            FatePath after = CurrentPath;

            ReportToNeon(deed, note);

            // NEON jest karma: kazdy czyn odklada sie tez w ksiedze karmy i wroci w czasie.
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null) karma.RegisterDeed(deed, weight);

            if (OnDeedCommitted != null) OnDeedCommitted.Invoke(deed, Morality, after);
            if (after != before && OnFatePathChanged != null) OnFatePathChanged.Invoke(before, after);
        }

        /// <summary>Wina = -moralnosc (CoreBridge.GetFateScore czyta Guilt i neguje). Dodatnia = winny.</summary>
        public int Guilt { get { return -Morality; } }

        /// <summary>
        /// Alias dla CoreBridge.ReportDeedToFate: nazwa czynu + severity (dodatnie = dobry czyn).
        /// Rozpoznaje nazwy DeedType i synonimy innych torow (np. KillNPC).
        /// </summary>
        public void RegisterDeed(string deedTypeName, float severity)
        {
            DeedType deed;
            if (TryParseDeed(deedTypeName, out deed))
            {
                CommitDeed(deed, "RegisterDeed severity=" + severity.ToString("0.00"));
                return;
            }
            int delta = Mathf.RoundToInt(Mathf.Clamp(severity, -2.5f, 2.5f) * 5f);
            if (delta != 0) AdjustMorality(delta);
        }

        private static bool TryParseDeed(string name, out DeedType deed)
        {
            deed = DeedType.None;
            if (string.IsNullOrWhiteSpace(name)) return false;
            string n = name.Trim();
            if (Enum.TryParse<DeedType>(n, true, out deed) && deed != DeedType.None) return true;
            if (n.Equals("KillNPC", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.KillInnocent; return true; }
            if (n.Equals("Help", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.HelpNPC; return true; }
            if (n.Equals("Heal", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.HealPlayer; return true; }
            if (n.Equals("Rescue", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.RescueFromEarthquake; return true; }
            if (n.Equals("Loot", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.LootRuin; return true; }
            if (n.Equals("Quest", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.CompleteQuest; return true; }
            if (n.Equals("BuriedCorpse", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.BuryCorpse; return true; }
            if (n.Equals("BuryCorpse", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.BuryCorpse; return true; }
            if (n.Equals("LootedCorpse", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.LootEarthquakeRuin; return true; }
            if (n.Equals("SelfDefense", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.KillInSelfDefense; return true; }
            if (n.Equals("Capture", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.CaptureBountyTarget; return true; }
            if (n.Equals("BountyContract", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.CompleteBountyContract; return true; }
            if (n.Equals("AssassinContract", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.CompleteAssassinContract; return true; }
            if (n.Equals("Poison", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.PoisonKill; return true; }
            if (n.Equals("Protect", StringComparison.OrdinalIgnoreCase)) { deed = DeedType.ProtectNPC; return true; }
            return false;
        }

        /// <summary>Bezposrednia korekta moralnosci (np. decyzja NEON-a / quest). Bez zglaszania czynu.</summary>
        public void AdjustMorality(int delta)
        {
            FatePath before = CurrentPath;
            Morality = Mathf.Clamp(Morality + delta, MinMorality, MaxMorality);
            FatePath after = CurrentPath;
            if (after != before && OnFatePathChanged != null) OnFatePathChanged.Invoke(before, after);
        }

        private void ReportToNeon(DeedType deed, string note)
        {
            GameManager gm = GameManager.Instance;
            if (gm == null) return;
            if (gm.NeonClient == null) return; // NeonCoreClient (LastNeon.NEON) jeszcze nie podpiety - gra dziala lokalnie

            string accountId = gm.CurrentAccount != null ? gm.CurrentAccount.accountId : "unknown";
            string playerName = gm.CurrentAccount != null ? gm.CurrentAccount.displayName : "Player";
            RegionId region = gm.CurrentPlayerRegion();
            var report = new DeedReport(accountId, playerName, deed, Morality, region, transform.position, note);
            gm.ReportDeedToNeon(report);
        }

        /// <summary>Modyfikator cen u handlarzy NPC wg sciezki losu (czysty taniej, winny drozej).</summary>
        public float TraderPriceMultiplier
        {
            get
            {
                switch (CurrentPath)
                {
                    case FatePath.Clean: return 0.85f;
                    case FatePath.Guilty: return 1.30f;
                    default: return 1.0f;
                }
            }
        }

        /// <summary>Czy NPC powinni pomoc za darmo (leczenie/schronienie) - tylko czysta sciezka.</summary>
        public bool GetsFreeNpcHelp { get { return CurrentPath == FatePath.Clean; } }

        /// <summary>Wysoka wina: lowcy nagrod moga scigac gracza.</summary>
        public bool IsWantedByBountyHunters { get { return Morality <= -60; } }

        // ---------- Zapis ----------

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            Morality = Mathf.Clamp(save.morality, MinMorality, MaxMorality);
        }

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.morality = Morality;
        }
    }
}
