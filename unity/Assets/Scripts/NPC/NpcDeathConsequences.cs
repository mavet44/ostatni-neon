// Last Neon - NpcDeathConsequences.cs
// PELNA WOLNOSC ZABIJANIA: gracz moze zabic kazdego NPC i kazde stworzenie, bez nietykalnych.
// Smierc NPC ma konsekwencje: puste domy, zamkniete sklepy (brak handlarza = brak rynku),
// zaloba bliskich, plotka i nagrody za glowe, zadania przepadaja lub zmieniaja sie
// (NEON dostraja fabule). Ciala NPC rozkladaja sie 30 min - 3 h jak inne ciala (CorpseSystem).
// Zabojstwo niewinnego = ciezki czyn winny; samoobrona oceniana lagodniej przez NEON-a.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.NPC
{
    [Serializable]
    public class VacantHome
    {
        public string npcId;
        public string region;
        public Vector3 position;
        public string reason; // "zabity" / "pojmano"
    }

    public class NpcDeathConsequences : MonoBehaviour
    {
        public static NpcDeathConsequences Instance { get; private set; }

        private readonly HashSet<string> _deadNpcIds = new HashSet<string>();
        private readonly HashSet<string> _capturedNpcIds = new HashSet<string>();
        private readonly Dictionary<string, string> _killerByNpcId = new Dictionary<string, string>();
        private readonly List<VacantHome> _vacantHomes = new List<VacantHome>();

        public IReadOnlyList<VacantHome> VacantHomes { get { return _vacantHomes; } }
        public event Action<string, bool> OnNpcDied;      // npcId, zabojca znany (swiadkowie)
        public event Action<string> OnNpcCaptured;
        public event Action<string> OnShopClosed;         // region zamknietego sklepu

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
        }

        public bool IsNpcDead(string npcId)
        {
            return !string.IsNullOrEmpty(npcId) && _deadNpcIds.Contains(npcId);
        }

        public bool IsNpcCaptured(string npcId)
        {
            return !string.IsNullOrEmpty(npcId) && _capturedNpcIds.Contains(npcId);
        }

        public bool IsNpcGone(string npcId)
        {
            return IsNpcDead(npcId) || IsNpcCaptured(npcId);
        }

        public string KillerOf(string npcId)
        {
            string killer;
            return _killerByNpcId.TryGetValue(npcId ?? string.Empty, out killer) ? killer : null;
        }

        public bool WasKilledByPlayer(string npcId)
        {
            return KillerOf(npcId) == "Player";
        }

        /// <summary>
        /// Rejestruj smierc NPC i zastosuj konsekwencje. Wywolywane przez NPCController.TakeDamage.
        /// killerKnown: czy swiadkowie widzieli zabojce (ciche zabojstwo bez swiadkow = brak plotki).
        /// </summary>
        public void OnNpcKilled(NPCPsychology victim, bool byPlayer, bool killerKnown, bool selfDefense, bool poisoned)
        {
            if (victim == null) return;
            string npcId = victim.npcId;
            if (_deadNpcIds.Contains(npcId)) return;
            _deadNpcIds.Add(npcId);
            _killerByNpcId[npcId] = byPlayer ? "Player" : "World";

            string region = victim.homeRegion;
            Vector3 pos = victim.transform.position;

            // 1) Pusty dom: dom zmarlego stoi pusty (znacznik dla swiata i zadan).
            _vacantHomes.Add(new VacantHome { npcId = npcId, region = region, position = pos, reason = "zabity" });

            // 2) Zamkniety sklep: martwy handlarz = brak rynku w miejscu.
            if (victim.role == NpcRole.Trader || victim.role == NpcRole.Medic)
                CloseShopsOf(victim);

            // 3) Zaloba bliskich: rodzina i przyjaciele zmarlego.
            ApplyGrief(victim, killerKnown);

            // 4) Plotka i nagroda: tylko gdy zabojca znany (swiadkowie). NEON zna prawde zawsze (karma).
            if (byPlayer && killerKnown && !selfDefense)
            {
                ReputationSystem rep = ReputationSystem.Instance;
                if (rep != null)
                {
                    rep.ReportDeedWitnessed(poisoned ? "PoisonKill" : "KillNPC", -10f, pos, region);
                    rep.ForceBounty(120, "zabójstwo NPC: " + victim.displayName);
                }
            }

            // 5) Zadania: zadania zmarlego przepadaja lub zmieniaja sie (NEON dostraja fabule).
            LastNeon.Quests.QuestSystem quests = LastNeon.Quests.QuestSystem.Instance;
            if (quests != null) quests.OnNpcDied(npcId, victim.role.ToString(), region, byPlayer);

            // 6) Kontrakty: weryfikacja wykonania / bledne zabojstwo niewinnego.
            LastNeon.Quests.ContractSystem contracts = LastNeon.Quests.ContractSystem.Instance;
            if (contracts != null) contracts.OnNpcKilled(npcId, byPlayer, killerKnown, selfDefense);

            // 7) NEON komentuje smierc (glos swiata).
            if (byPlayer && LastNeon.NEON.NeonVoice.Instance != null)
            {
                if (selfDefense)
                    LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Broniłeś swojego życia. Zapisuję to lżej — ale zapisuję.");
                else if (!killerKnown)
                    LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Ludzie nie widzieli. Ja widziałem. Karma nie potrzebuje świadków.");
                else
                    LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Śmierć " + victim.displayName + " zapisana. Jej dom stoi pusty, a karma już wraca.");
            }

            if (OnNpcDied != null) OnNpcDied.Invoke(npcId, killerKnown);
        }

        /// <summary>Pojmanie NPC zywcem (lowca nagrod): sklep zamkniety, zaloba lagodniejsza, bez ciala.</summary>
        public void OnNpcCapturedAlive(NPCPsychology victim)
        {
            if (victim == null) return;
            string npcId = victim.npcId;
            if (_capturedNpcIds.Contains(npcId)) return;
            _capturedNpcIds.Add(npcId);
            _vacantHomes.Add(new VacantHome { npcId = npcId, region = victim.homeRegion, position = victim.transform.position, reason = "pojmano" });
            if (victim.role == NpcRole.Trader || victim.role == NpcRole.Medic)
                CloseShopsOf(victim);
            ApplyGrief(victim, true);
            LastNeon.Quests.QuestSystem quests = LastNeon.Quests.QuestSystem.Instance;
            if (quests != null) quests.OnNpcDied(npcId, victim.role.ToString(), victim.homeRegion, true);
            if (OnNpcCaptured != null) OnNpcCaptured.Invoke(npcId);
        }

        private void CloseShopsOf(NPCPsychology trader)
        {
            LastNeon.Quests.Market[] markets = FindObjectsOfType<LastNeon.Quests.Market>();
            for (int i = 0; i < markets.Length; i++)
            {
                if (markets[i] == null || markets[i].trader != trader) continue;
                markets[i].CloseShop("Handlarz nie żyje. Sklep zamknięty.");
                if (OnShopClosed != null) OnShopClosed.Invoke(markets[i].region);
            }
        }

        private void ApplyGrief(NPCPsychology victim, bool killerKnown)
        {
            NPCPsychology[] all = FindObjectsOfType<NPCPsychology>();
            for (int i = 0; i < all.Length; i++)
            {
                NPCPsychology other = all[i];
                if (other == null || other == victim) continue;
                bool close = other.IsCloseTo(victim.npcId) || victim.IsCloseTo(other.npcId);
                bool sameHome = other.homeRegion == victim.homeRegion
                    && Vector3.Distance(other.transform.position, victim.transform.position) < 60f;
                if (close)
                {
                    other.OnCloseNpcDied(victim.npcId, killerKnown);
                }
                else if (sameHome)
                {
                    // Sasiedzi: strach i plotka, bez pelnej zaloby.
                    other.fear = Mathf.Clamp01(other.fear + 0.2f);
                    other.HearRumour("KillNPC", -5f, 0.7f);
                }
            }
        }

        /// <summary>Czy sklep w regionie jest zamkniety z powodu smierci handlarza.</summary>
        public bool IsShopClosedInRegion(string region)
        {
            LastNeon.Quests.Market[] markets = FindObjectsOfType<LastNeon.Quests.Market>();
            for (int i = 0; i < markets.Length; i++)
                if (markets[i] != null && markets[i].region == region && !markets[i].IsOpen) return true;
            return false;
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.deadNpcIds = new List<string>(_deadNpcIds).ToArray();
            save.capturedNpcIds = new List<string>(_capturedNpcIds).ToArray();
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            _deadNpcIds.Clear();
            _capturedNpcIds.Clear();
            if (save.deadNpcIds != null)
                for (int i = 0; i < save.deadNpcIds.Length; i++) _deadNpcIds.Add(save.deadNpcIds[i]);
            if (save.capturedNpcIds != null)
                for (int i = 0; i < save.capturedNpcIds.Length; i++) _capturedNpcIds.Add(save.capturedNpcIds[i]);
        }
    }
}
