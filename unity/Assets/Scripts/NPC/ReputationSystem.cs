// Last Neon — ReputationSystem: witnesses (30 m + line of sight), rumour
// propagation (home region after 0.25 day, neighbours daily at x0.55 strength,
// max 3 hops, bad news x1.15), bounties at evaluation <= -60, sync with the
// NEON core (/witness, /reputation). NEON knows the truth; NPCs only ever
// know reputation.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.NEON;

namespace LastNeon.NPC
{
    [Serializable]
    public class Rumour
    {
        public string deedType = "Neutral";
        public float signedSeverity;
        public string originRegion = "BielskoBiala";
        public string currentRegion = "BielskoBiala";
        public int hops;
        public float strength = 1f;
        public float ageDays;
        public bool spreadToHomeRegion;
    }

    public class ReputationSystem : MonoBehaviour
    {
        public static ReputationSystem Instance { get; private set; }

        [Header("Witnesses")]
        public float witnessRadius = 30f;

        [Header("Rumour propagation")]
        public float homeRegionDelayDays = 0.25f;
        public float neighbourHopDays = 1f;
        public float hopStrengthFactor = 0.55f;
        public int maxHops = 3;
        public float badNewsFactor = 1.15f;
        public float daysPerSecond = 0.01f;

        [Header("Bounty")]
        public float bountyThreshold = -60f;   // average evaluation at/below => bounty
        public int bountyRewardXp = 0;         // bounty is claimed by hunters, not paid to player

        public List<Rumour> ActiveRumours { get; } = new List<Rumour>();

        public event Action<string> OnBountyIssued;
        public event Action<string> OnBountyCleared;
        public event Action<Rumour> OnRumourSpread;

        private readonly HashSet<string> _activeBounties = new HashSet<string>();
        private float _syncTimer;

        // Neighbour graph for the 19 Meta Universum regions (simplified adjacency).
        private static readonly Dictionary<string, string[]> Neighbours = new Dictionary<string, string[]>
        {
            // Adjacency for the 19 RegionId regions of Meta Universum.
            { "BielskoBiala", new[] { "Katowice", "Krakow", "Opole" } },
            { "Katowice", new[] { "BielskoBiala", "Krakow", "Opole", "Lodz" } },
            { "Krakow", new[] { "Katowice", "BielskoBiala", "Rzeszow", "Kielce" } },
            { "Rzeszow", new[] { "Krakow", "Lublin", "Kielce" } },
            { "Kielce", new[] { "Krakow", "Rzeszow", "Warszawa", "Lublin", "Lodz" } },
            { "Opole", new[] { "Katowice", "BielskoBiala", "Wroclaw", "Lodz" } },
            { "Wroclaw", new[] { "Opole", "Poznan", "ZielonaGora", "Lodz" } },
            { "ZielonaGora", new[] { "Wroclaw", "Poznan", "Gorzow" } },
            { "Gorzow", new[] { "ZielonaGora", "Poznan", "Szczecin" } },
            { "Poznan", new[] { "Wroclaw", "ZielonaGora", "Gorzow", "Szczecin", "Bydgoszcz", "Lodz" } },
            { "Szczecin", new[] { "Gorzow", "Poznan", "Gdansk" } },
            { "Gdansk", new[] { "Szczecin", "Bydgoszcz", "Olsztyn" } },
            { "Bydgoszcz", new[] { "Gdansk", "Poznan", "Torun", "Lodz" } },
            { "Torun", new[] { "Bydgoszcz", "Warszawa", "Olsztyn" } },
            { "Olsztyn", new[] { "Gdansk", "Torun", "Warszawa", "Bialystok" } },
            { "Bialystok", new[] { "Olsztyn", "Warszawa", "Lublin" } },
            { "Lublin", new[] { "Bialystok", "Warszawa", "Kielce", "Rzeszow" } },
            { "Warszawa", new[] { "Torun", "Olsztyn", "Bialystok", "Lublin", "Kielce", "Lodz" } },
            { "Lodz", new[] { "Warszawa", "Bydgoszcz", "Poznan", "Wroclaw", "Opole", "Katowice", "Kielce" } },
        };

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
        }

        private void Update()
        {
            float days = Time.deltaTime * daysPerSecond;
            // Emergencja: krucza poczta plotek przyspiesza propagacje reputacji.
            var emergent = LastNeon.NEON.EmergentSystem.Instance;
            if (emergent != null) days *= emergent.RumorSpeedMultiplier();
            TickRumours(days);

            _syncTimer -= Time.deltaTime;
            if (_syncTimer <= 0f)
            {
                _syncTimer = 20f;
                SyncWithCore();
            }
        }

        // ------------------------------------------------ witnesses
        /// <summary>
        /// Registers a deed at a world position: NPCs within 30 m with line of
        /// sight witness it directly; a rumour starts regardless.
        /// signedSeverity: positive = good deed, negative = bad deed.
        /// </summary>
        public void ReportDeedWitnessed(string deedType, float signedSeverity, Vector3 position, string region)
        {
            var npcs = FindObjectsOfType<NPCPsychology>();
            foreach (var npc in npcs)
            {
                if (npc == null) continue;
                float dist = Vector3.Distance(position, npc.transform.position);
                if (dist > witnessRadius) continue;
                if (!HasLineOfSight(npc.transform.position + Vector3.up, position + Vector3.up)) continue;
                npc.WitnessDeed(deedType, signedSeverity);
                NeonCoreClient.Instance?.ReportWitness(npc.npcId, deedType, region, Mathf.Abs(signedSeverity), true);
            }

            ActiveRumours.Add(new Rumour
            {
                deedType = deedType,
                signedSeverity = signedSeverity,
                originRegion = region,
                currentRegion = region,
                hops = 0,
                strength = 1f,
                ageDays = 0f,
                spreadToHomeRegion = false
            });
            UpdateBounty();
        }

        private static bool HasLineOfSight(Vector3 from, Vector3 to)
        {
            Vector3 dir = to - from;
            if (Physics.Raycast(from, dir.normalized, out var hit, dir.magnitude))
            {
                // Blocked only by solid geometry tagged as occluding walls.
                return !hit.collider.CompareTag("Wall");
            }
            return true;
        }

        // ------------------------------------------------ rumours
        private void TickRumours(float days)
        {
            for (int i = ActiveRumours.Count - 1; i >= 0; i--)
            {
                var r = ActiveRumours[i];
                r.ageDays += days;

                // Home region hears it after 0.25 day.
                if (!r.spreadToHomeRegion && r.ageDays >= homeRegionDelayDays)
                {
                    r.spreadToHomeRegion = true;
                    SpreadToRegion(r, r.originRegion, r.strength);
                }

                // Neighbours: one hop per day, strength x0.55, max 3 hops.
                if (r.hops < maxHops && r.ageDays >= homeRegionDelayDays + neighbourHopDays * (r.hops + 1))
                {
                    r.hops++;
                    float factor = hopStrengthFactor * (r.signedSeverity < 0f ? badNewsFactor : 1f);
                    r.strength *= factor;
                    if (Neighbours.TryGetValue(r.currentRegion, out var next))
                    {
                        foreach (var region in next) SpreadToRegion(r, region, r.strength);
                        if (next.Length > 0) r.currentRegion = next[0];
                    }
                    OnRumourSpread?.Invoke(r);
                }

                if (r.hops >= maxHops && r.ageDays > homeRegionDelayDays + neighbourHopDays * (maxHops + 2))
                    ActiveRumours.RemoveAt(i);
            }
        }

        private void SpreadToRegion(Rumour rumour, string region, float strength)
        {
            var npcs = FindObjectsOfType<NPCPsychology>();
            foreach (var npc in npcs)
            {
                if (npc == null) continue;
                if (!string.Equals(npc.homeRegion, region, StringComparison.OrdinalIgnoreCase)) continue;
                // NPCs who witnessed it directly already know; rumour still reinforces slightly.
                npc.HearRumour(rumour.deedType, rumour.signedSeverity, strength);
            }
        }

        // ------------------------------------------------ evaluation & bounty
        /// <summary>Average NPC evaluation of the player across the world, -100..100.</summary>
        public float AverageEvaluation()
        {
            var npcs = FindObjectsOfType<NPCPsychology>();
            if (npcs.Length == 0) return 0f;
            float sum = 0f;
            int n = 0;
            foreach (var npc in npcs)
            {
                if (npc == null) continue;
                sum += npc.PlayerEvaluation * Mathf.Max(0.15f, npc.EvaluationConfidence);
                n++;
            }
            return n == 0 ? 0f : Mathf.Clamp(sum / n, -100f, 100f);
        }

        public bool HasBounty(string player) => _activeBounties.Contains(player ?? "Marcus");

        /// <summary>Kwota nagrody za glowe gracza (zlom), rosnie z kazdym widocznym zabojstwem.</summary>
        public int BountyAmountScrap { get; private set; }

        /// <summary>Czy ktos widzial zdarzenie w punkcie (30 m + linia wzroku, bez samego sprawcy).</summary>
        public bool HasWitnessNear(Vector3 position, GameObject exclude = null)
        {
            var npcs = FindObjectsOfType<NPCPsychology>();
            foreach (var npc in npcs)
            {
                if (npc == null) continue;
                if (exclude != null && npc.gameObject == exclude) continue;
                if (Vector3.Distance(position, npc.transform.position) > witnessRadius) continue;
                if (!HasLineOfSight(npc.transform.position + Vector3.up, position + Vector3.up)) continue;
                return true;
            }
            return false;
        }

        /// <summary>Wymus nagrode za glowe (karma NEON-a, zdrada gildii, wykryty zabojca).</summary>
        public void ForceBounty(int amountScrap, string reason)
        {
            string player = NeonCoreClient.Instance != null ? NeonCoreClient.Instance.playerName : "Marcus";
            BountyAmountScrap += Mathf.Max(0, amountScrap);
            if (!_activeBounties.Contains(player))
            {
                _activeBounties.Add(player);
                OnBountyIssued?.Invoke(player);
            }
            NeonCoreClient.Instance?.SendAdminMessage("Nagroda za gracza " + player + ": " + BountyAmountScrap + " złomu (" + reason + ").");
        }

        /// <summary>Zdejmij nagrode (falszywa tozsamosc gildii, odkupienie, splacenie dlugu).</summary>
        public void ClearBounty(string reason)
        {
            string player = NeonCoreClient.Instance != null ? NeonCoreClient.Instance.playerName : "Marcus";
            if (_activeBounties.Remove(player))
            {
                BountyAmountScrap = 0;
                OnBountyCleared?.Invoke(player);
                NeonCoreClient.Instance?.SendAdminMessage("Nagroda za gracza " + player + " zdjęta: " + reason + ".");
            }
        }

        private void UpdateBounty()
        {
            string player = NeonCoreClient.Instance != null ? NeonCoreClient.Instance.playerName : "Marcus";
            bool shouldHave = AverageEvaluation() <= bountyThreshold;
            if (shouldHave && !_activeBounties.Contains(player))
            {
                _activeBounties.Add(player);
                if (BountyAmountScrap <= 0) BountyAmountScrap = 150;
                OnBountyIssued?.Invoke(player);
                NeonCoreClient.Instance?.SendAdminMessage("Nagroda wyznaczona za gracza " + player + " (ocena <= " + bountyThreshold + ").");
            }
            else if (!shouldHave && _activeBounties.Contains(player) && BountyAmountScrap <= 0)
            {
                // Nagroda z karmy/zdrady (ForceBounty) nie znika sama z poprawa reputacji.
                _activeBounties.Remove(player);
                OnBountyCleared?.Invoke(player);
            }
        }

        // ------------------------------------------------ core sync
        /// <summary>Push local witness data, pull NEON's reputation view.</summary>
        public void SyncWithCore()
        {
            var client = NeonCoreClient.Instance;
            if (client == null) return;
            client.FetchReputation(null, resp =>
            {
                if (resp == null) return;
                // NEON's reputation nudges NPCs who have no direct evidence yet:
                // they trust the world's memory a little. Direct witnesses keep
                // their own judgement — reputation is not truth.
                var npcs = FindObjectsOfType<NPCPsychology>();
                foreach (var npc in npcs)
                {
                    if (npc == null || npc.EvaluationConfidence > 0.4f) continue;
                    float sev = resp.reputation / 25f;
                    if (Mathf.Abs(sev) > 0.5f) npc.HearRumour("NeonReputation", sev, 0.4f);
                }
                UpdateBounty();
            });
        }
    }
}
