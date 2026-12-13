// Last Neon - ContractSystem.cs
// SCIEZKI KARIERY: LOWCA NAGROD (kontrakty na winnych, tablice ogloszen w portach,
// pojmanie zywcem = wieksza nagroda i lepsza karma) oraz PLATNY ZABOJCA (tajne kontrakty
// gildii, ciche zabojstwa, trucizny, kryjowki i falszywe tozsamosci).
// System kontraktow: generowanie (NEON/swiat), przyjmowanie/porzucanie, weryfikacja
// (cialo, swiadkowie, NEON jako karma zna prawde), wyplaty, reputacja kariery i rangi.
// Lowca vs zabojca = przeciwstawne sciezki; zmiana przez odkupienie / zdrade gildii.
// Integracja: karma, reputacja NPC, ksiega decyzji NEON-a.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.NPC;
using LastNeon.Player;
using LastNeon.World;

namespace LastNeon.Quests
{
    public enum CareerPath
    {
        None = 0,
        BountyHunter = 1,  // lowca nagrod
        Assassin = 2       // platny zabojca (gildia cieni)
    }

    public enum ContractType
    {
        Bounty = 0,        // publiczny kontrakt na winnego (list gonczy)
        Assassination = 1  // tajny kontrakt gildii
    }

    public enum ContractState
    {
        Available = 0,
        Active = 1,
        Completed = 2,
        Failed = 3,
        Abandoned = 4
    }

    [Serializable]
    public class Contract
    {
        public string id;
        public ContractType type;
        public string targetNpcId;
        public string targetName;
        public string targetRegion;
        public string issuer;              // "Tablica ogłoszeń: Gdańsk" / "Gildia Cieni"
        public int rewardScrap;
        public string rewardResource = ""; // dodatkowa nagroda (artefakt/zasob)
        public int rewardAmount;
        public int requiredRank;           // minimalna ranga kariery
        public bool captureAllowed = true; // lowca: pojmanie zywcem (x1,5 nagrody)
        public string wantedReason = "";
        public ContractState state = ContractState.Available;
        public string issuedUtc;
        public string completionNote = "";
    }

    /// <summary>Kryjowka gildii zabojcow na wyspie (ukryta siedziba).</summary>
    [Serializable]
    public class GuildHideout
    {
        public IslandId island;
        public string displayName;
        public Vector3 position;
        public float protectionRadius = 60f; // lowcy nagrod nie poluja w kryjowce
    }

    /// <summary>Tablica ogloszen w porcie: interakcja otwiera kontrakty lowcow.</summary>
    public class NoticeBoardInteractable : MonoBehaviour, IInteractable
    {
        public RegionId portRegion;
        public string InteractionPrompt { get { return "Tablica ogłoszeń: kontrakty łowców (E)"; } }

        public void Interact(GameObject user)
        {
            ContractSystem contracts = ContractSystem.Instance;
            if (contracts != null) contracts.OpenNoticeBoard(portRegion);
        }
    }

    /// <summary>Kontakt gildii zabojcow w kryjowce: tajne kontrakty i uslugi gildii.</summary>
    public class GuildContactInteractable : MonoBehaviour, IInteractable
    {
        public IslandId island;
        public string InteractionPrompt { get { return "Kontakt Gildii Cieni (E)"; } }

        public void Interact(GameObject user)
        {
            ContractSystem contracts = ContractSystem.Instance;
            if (contracts != null) contracts.OpenGuildContact(island);
        }
    }

    public class ContractSystem : MonoBehaviour
    {
        public static ContractSystem Instance { get; private set; }

        [Header("Kariery")]
        public float captureRewardMultiplier = 1.5f;  // pojmanie zywcem placi wiecej
        public int falseIdentityCostScrap = 200;      // falszywa tozsamosc gildii (zdjecie nagrody)
        public int maxActiveContracts = 3;

        public CareerPath Career { get; private set; } = CareerPath.None;
        public int HunterReputation { get; private set; }
        public int AssassinReputation { get; private set; }

        /// <summary>Czy zabojca zostal wykryty (NPC wiedza, kim jest - strach i nagroda).</summary>
        public bool AssassinKnown { get; private set; }

        /// <summary>Gildia poluje na gracza po zdradzie.</summary>
        public bool GuildHuntsPlayer { get; private set; }

        private readonly List<Contract> _contracts = new List<Contract>();
        private readonly List<GuildHideout> _hideouts = new List<GuildHideout>();
        private readonly List<string> _ledger = new List<string>();

        public IReadOnlyList<Contract> Contracts { get { return _contracts; } }
        public IReadOnlyList<GuildHideout> Hideouts { get { return _hideouts; } }
        public IReadOnlyList<string> Ledger { get { return _ledger; } }

        public event Action<Contract> OnContractAccepted;
        public event Action<Contract> OnContractCompleted;
        public event Action<Contract> OnContractFailed;
        public event Action<CareerPath, CareerPath> OnCareerChanged;
        public event Action<RegionId, List<Contract>> OnNoticeBoardOpened;
        public event Action<IslandId, List<Contract>> OnGuildContactOpened;

        // Rangi lowcy: 0 Nowicjusz, 1 Lowca, 2 Tropieciel, 3 Mistrz Lowow, 4 Legenda NEON-a.
        public int HunterRank { get { return RankFor(HunterReputation); } }
        // Rangi gildii: 0 Cien, 1 Sztylet, 2 Widmo, 3 Mistrz Cieni, 4 Nocny Mistrz.
        public int AssassinRank { get { return RankFor(AssassinReputation); } }

        private static int RankFor(int reputation)
        {
            if (reputation >= 1000) return 4;
            if (reputation >= 600) return 3;
            if (reputation >= 300) return 2;
            if (reputation >= 100) return 1;
            return 0;
        }

        public string HunterRankName
        {
            get
            {
                switch (HunterRank)
                {
                    case 4: return "Legenda NEON-a";
                    case 3: return "Mistrz Łowów";
                    case 2: return "Tropiciel";
                    case 1: return "Łowca";
                    default: return "Nowicjusz";
                }
            }
        }

        public string AssassinRankName
        {
            get
            {
                switch (AssassinRank)
                {
                    case 4: return "Nocny Mistrz";
                    case 3: return "Mistrz Cieni";
                    case 2: return "Widmo";
                    case 1: return "Sztylet";
                    default: return "Cień";
                }
            }
        }

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
            BuildHideouts();
            GenerateContracts();
        }

        private void Start()
        {
            // Kryjowki gildii jako obiekty swiata: dyskretny znacznik + kontakt gildii (E).
            for (int i = 0; i < _hideouts.Count; i++)
            {
                GuildHideout hideout = _hideouts[i];
                GameObject marker = GameObject.CreatePrimitive(PrimitiveType.Cube);
                marker.name = "GuildHideout_" + hideout.island;
                marker.transform.position = hideout.position;
                marker.transform.localScale = new Vector3(1.2f, 2.2f, 1.2f);
                marker.AddComponent<GuildContactInteractable>().island = hideout.island;
            }
        }

        private void BuildHideouts()
        {
            _hideouts.Clear();
            _hideouts.Add(new GuildHideout { island = IslandId.Poludniowa, displayName = "Kryjówka w ruinach Katowic", position = new Vector3(-420f, 2f, -2250f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Centralna, displayName = "Kryjówka na Starym Mieście Warszawy", position = new Vector3(850f, 2f, -250f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Zachodnia, displayName = "Kryjówka przy kanale Wrocławia", position = new Vector3(-2350f, 2f, -900f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Polnocna, displayName = "Kryjówka w porcie Gdańska", position = new Vector3(420f, 2f, 2500f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Jezior, displayName = "Kryjówka nad jeziorem Mazur", position = new Vector3(1800f, 2f, 2150f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Puszczy, displayName = "Kryjówka w głębi Puszczy", position = new Vector3(2750f, 2f, 450f) });
            _hideouts.Add(new GuildHideout { island = IslandId.Wschodnia, displayName = "Kryjówka pod Lublinem", position = new Vector3(2450f, 2f, -950f) });
        }

        public GuildHideout GetHideout(IslandId island)
        {
            for (int i = 0; i < _hideouts.Count; i++)
                if (_hideouts[i].island == island) return _hideouts[i];
            return null;
        }

        /// <summary>Gildia chroni swoich: w kryjowce lowcy nagrod nie poluja na zabojce.</summary>
        public bool IsPlayerGuildProtected(Vector3 playerPos)
        {
            if (Career != CareerPath.Assassin) return false;
            for (int i = 0; i < _hideouts.Count; i++)
                if (Vector3.Distance(playerPos, _hideouts[i].position) <= _hideouts[i].protectionRadius) return true;
            return false;
        }

        // ---------- Generowanie kontraktow ----------

        /// <summary>
        /// Generuje kontrakty: winni NPC z listami gonczymi (lowcy) i zlecenia gildii (zabojcy).
        /// Winni NPC sa oznaczani deterministycznie (chciwosc + los z npcId), zeby swiat byl spojny.
        /// </summary>
        public void GenerateContracts()
        {
            NPCPsychology[] npcs = FindObjectsOfType<NPCPsychology>();
            for (int i = 0; i < npcs.Length; i++)
            {
                NPCPsychology npc = npcs[i];
                if (npc == null) continue;
                if (NpcDeathConsequences.Instance != null && NpcDeathConsequences.Instance.IsNpcGone(npc.npcId)) continue;
                EnsureWantedFlag(npc);
                if (npc.isWanted && FindContractFor(npc.npcId, ContractType.Bounty) == null)
                {
                    _contracts.Add(new Contract
                    {
                        id = "bounty_" + npc.npcId,
                        type = ContractType.Bounty,
                        targetNpcId = npc.npcId,
                        targetName = npc.displayName,
                        targetRegion = npc.homeRegion,
                        issuer = "Tablica ogłoszeń: " + npc.homeRegion,
                        rewardScrap = npc.wantedRewardScrap,
                        rewardResource = npc.wantedRewardScrap >= 250 ? "Rune" : string.Empty,
                        rewardAmount = npc.wantedRewardScrap >= 250 ? 1 : 0,
                        requiredRank = npc.wantedRewardScrap >= 300 ? 2 : npc.wantedRewardScrap >= 180 ? 1 : 0,
                        captureAllowed = true,
                        wantedReason = npc.wantedReason,
                        issuedUtc = DateTime.UtcNow.ToString("o")
                    });
                }
                // Zlecenia gildii: cele anonimowych zleceniodawcow (handlarze/starsi z wysokim wplywem).
                if ((npc.role == NpcRole.Trader || npc.role == NpcRole.Elder) && FindContractFor(npc.npcId, ContractType.Assassination) == null)
                {
                    _contracts.Add(new Contract
                    {
                        id = "guild_" + npc.npcId,
                        type = ContractType.Assassination,
                        targetNpcId = npc.npcId,
                        targetName = npc.displayName,
                        targetRegion = npc.homeRegion,
                        issuer = "Gildia Cieni (zleceniodawca anonimowy)",
                        rewardScrap = 200 + (Mathf.Abs(npc.npcId.GetHashCode()) % 200),
                        rewardResource = "NeonShard",
                        rewardAmount = 1,
                        requiredRank = npc.role == NpcRole.Elder ? 1 : 0,
                        captureAllowed = false,
                        wantedReason = "zlecenie gildii",
                        issuedUtc = DateTime.UtcNow.ToString("o")
                    });
                }
            }
            // Kontrakty na winnych graczy (MMORPG): lista z NEON core w przyszlosci; lokalnie gracz z nagroda
            // jest celem lowcow NPC (ReputationSystem), a nie wlasnych kontraktow.
        }

        private void EnsureWantedFlag(NPCPsychology npc)
        {
            if (npc.isWanted) return;
            int hash = Mathf.Abs(npc.npcId.GetHashCode());
            bool guilty = npc.traits.greed > 0.72f && npc.role != NpcRole.Guard && npc.role != NpcRole.BountyHunter && hash % 3 == 0;
            if (!guilty) return;
            npc.isWanted = true;
            npc.wantedRewardScrap = 80 + hash % 240;
            npc.wantedReason = hash % 2 == 0 ? "kradzież i oszustwa" : "napady na podróżnych";
        }

        public Contract FindContractFor(string targetNpcId, ContractType type)
        {
            for (int i = 0; i < _contracts.Count; i++)
                if (_contracts[i].targetNpcId == targetNpcId && _contracts[i].type == type) return _contracts[i];
            return null;
        }

        public Contract FindContract(string contractId)
        {
            for (int i = 0; i < _contracts.Count; i++)
                if (_contracts[i].id == contractId) return _contracts[i];
            return null;
        }

        public List<Contract> AvailableContracts(ContractType type, int maxRank)
        {
            var list = new List<Contract>();
            for (int i = 0; i < _contracts.Count; i++)
            {
                Contract c = _contracts[i];
                if (c.type != type || c.state != ContractState.Available) continue;
                if (c.requiredRank > maxRank) continue;
                if (NpcDeathConsequences.Instance != null && NpcDeathConsequences.Instance.IsNpcGone(c.targetNpcId)) continue;
                list.Add(c);
            }
            return list;
        }

        public List<Contract> ActiveContracts()
        {
            var list = new List<Contract>();
            for (int i = 0; i < _contracts.Count; i++)
                if (_contracts[i].state == ContractState.Active) list.Add(_contracts[i]);
            return list;
        }

        // ---------- Tablice i gildia ----------

        public List<Contract> OpenNoticeBoard(RegionId region)
        {
            GenerateContracts();
            List<Contract> available = AvailableContracts(ContractType.Bounty, HunterRank);
            if (OnNoticeBoardOpened != null) OnNoticeBoardOpened.Invoke(region, available);
            Debug.Log("[LastNeon] Tablica ogloszen " + region + ": " + available.Count + " kontraktow lowcow.");
            // Bez panelu UI tablica przyjmuje pierwszy dostepny kontrakt (kolejne E = kolejne).
            if (available.Count > 0 && AcceptContract(available[0].id))
                Debug.Log("[LastNeon] Przyjeto kontrakt: " + available[0].targetName + " (" + available[0].targetRegion + "), nagroda " + available[0].rewardScrap + " zlomu.");
            return available;
        }

        public List<Contract> OpenGuildContact(IslandId island)
        {
            GenerateContracts();
            if (Career != CareerPath.Assassin)
            {
                // Obcy u kontaktu gildii: oferta przysiegi (dolaczenie = sciezka zabojcy).
                if (JoinGuild())
                    Debug.Log("[LastNeon] Gildia Cieni: przysiega zlozona. Kontrakty i trucizny dostepne u kontaktow.");
                if (OnGuildContactOpened != null) OnGuildContactOpened.Invoke(island, new List<Contract>());
                return new List<Contract>();
            }
            List<Contract> available = AvailableContracts(ContractType.Assassination, AssassinRank);
            if (OnGuildContactOpened != null) OnGuildContactOpened.Invoke(island, available);
            Debug.Log("[LastNeon] Gildia Cieni " + island + ": " + available.Count + " zlecen.");
            if (available.Count > 0 && AcceptContract(available[0].id))
                Debug.Log("[LastNeon] Przyjeto zlecenie gildii: " + available[0].targetName + " (" + available[0].targetRegion + "). Bez swiadkow.");
            return available;
        }

        public string BoardText(RegionId region)
        {
            List<Contract> available = AvailableContracts(ContractType.Bounty, HunterRank);
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("TABLICA OGŁOSZEŃ — " + region + " (ranga: " + HunterRankName + ")");
            if (available.Count == 0) sb.AppendLine("Brak kontraktów. NEON czuwa nad sprawiedliwością.");
            foreach (Contract c in available)
                sb.AppendLine("• " + c.targetName + " (" + c.targetRegion + ") — " + c.wantedReason + ": " + c.rewardScrap + " złomu (żywy x" + captureRewardMultiplier + ")");
            return sb.ToString();
        }

        // ---------- Przyjmowanie / porzucanie ----------

        public bool AcceptContract(string contractId)
        {
            Contract contract = FindContract(contractId);
            if (contract == null || contract.state != ContractState.Available) return false;
            if (ActiveContracts().Count >= maxActiveContracts) return false;
            if (contract.type == ContractType.Bounty)
            {
                if (Career == CareerPath.Assassin) return false; // gildia nie pozwala polowac na swoich klientow
                if (HunterRank < contract.requiredRank) return false;
                if (Career == CareerPath.None) SetCareer(CareerPath.BountyHunter, "pierwszy kontrakt łowcy");
            }
            else
            {
                if (Career != CareerPath.Assassin) return false;
                if (AssassinRank < contract.requiredRank) return false;
            }
            contract.state = ContractState.Active;
            _ledger.Add("Przyjęto kontrakt: " + contract.id + " → " + contract.targetName);
            if (OnContractAccepted != null) OnContractAccepted.Invoke(contract);
            return true;
        }

        public bool AbandonContract(string contractId)
        {
            Contract contract = FindContract(contractId);
            if (contract == null || contract.state != ContractState.Active) return false;
            contract.state = ContractState.Abandoned;
            // Porzucenie kontraktu kosztuje reputacje kariery.
            if (contract.type == ContractType.Bounty) HunterReputation = Mathf.Max(0, HunterReputation - 10);
            else AssassinReputation = Mathf.Max(0, AssassinReputation - 15);
            _ledger.Add("Porzucono kontrakt: " + contract.id);
            return true;
        }

        // ---------- Weryfikacja i wyplaty ----------

        /// <summary>
        /// Smierc NPC: weryfikacja kontraktow. Dowod: cialo/rozklad, swiadkowie albo prawda NEON-a
        /// (karma zna sprawce nawet bez swiadkow). Bledne zabojstwo niewinnego karze lowce.
        /// </summary>
        public void OnNpcKilled(string npcId, bool byPlayer, bool killerKnown, bool selfDefense)
        {
            if (!byPlayer) return;
            bool matchedContract = false;
            foreach (Contract contract in ActiveContracts())
            {
                if (contract.targetNpcId != npcId) continue;
                matchedContract = true;
                bool verified = VerifyKill(contract, npcId, killerKnown);
                if (!verified)
                {
                    FailContract(contract, "Brak dowodu wykonania (NEON nie potwierdził sprawcy).");
                    continue;
                }
                CompleteContract(contract, captured: false, witnessed: killerKnown);
            }
            // Bledne zabojstwo: lowca zabil niewinnego (bez kontraktu i bez samoobrony).
            if (!matchedContract && !selfDefense && Career == CareerPath.BountyHunter)
            {
                HunterReputation = Mathf.Max(0, HunterReputation - 40);
                _ledger.Add("Błędne zabójstwo niewinnego: " + npcId + " (reputacja łowcy -40)");
                if (LastNeon.NEON.NeonVoice.Instance != null)
                    LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Łowco, zabiłeś niewinnego. Sprawiedliwość nie zna pomyłek bez ceny.");
            }
            // Wykryty zabojca: swiadkowie cichego zabojstwa zglaszaja gildie.
            if (Career == CareerPath.Assassin && killerKnown && !selfDefense)
            {
                AssassinKnown = true;
                ReputationSystem rep = ReputationSystem.Instance;
                if (rep != null) rep.ForceBounty(180, "wykryty płatny zabójca");
                _ledger.Add("Zabójca wykryty przy " + npcId + ": nagroda za głowę zabójcy.");
            }
        }

        private bool VerifyKill(Contract contract, string npcId, bool killerKnown)
        {
            // NEON jako karma zna prawde: rejestr smierci potwierdza sprawce niezaleznie od swiadkow.
            NpcDeathConsequences consequences = NpcDeathConsequences.Instance;
            if (consequences != null && consequences.WasKilledByPlayer(npcId)) return true;
            // Dowod fizyczny: cialo w swiecie (rozklad 30 min - 3 h) albo swiadkowie.
            if (killerKnown) return true;
            LastNeon.World.CorpseSystem corpses = LastNeon.World.CorpseSystem.Instance;
            if (corpses != null)
            {
                for (int i = 0; i < corpses.Corpses.Count; i++)
                    if (corpses.Corpses[i] != null && corpses.Corpses[i].CreatureType == "NPC") return true;
            }
            return false;
        }

        /// <summary>Pojmanie zywcem: oslabiony cel + lina (Cloth x2). Dostawa do portu konczy kontrakt.</summary>
        public bool TryCaptureNearest()
        {
            GameManager gm = GameManager.Instance;
            if (gm == null || gm.PlayerObject == null) return false;
            if (Career != CareerPath.BountyHunter) return false;
            Inventory inventory = gm.PlayerObject.GetComponent<Inventory>();
            if (inventory == null || !inventory.HasEnough(ResourceType.Cloth, 2)) return false;

            NPCController[] npcs = FindObjectsOfType<NPCController>();
            NPCController best = null;
            float bestDist = 4f;
            for (int i = 0; i < npcs.Length; i++)
            {
                if (npcs[i] == null || !npcs[i].IsAlive || npcs[i].IsCaptured) continue;
                float d = Vector3.Distance(gm.PlayerObject.transform.position, npcs[i].transform.position);
                if (d < bestDist) { bestDist = d; best = npcs[i]; }
            }
            if (best == null) return false;
            NPCPsychology psyche = best.GetComponent<NPCPsychology>();
            Contract contract = psyche != null ? FindContractFor(psyche.npcId, ContractType.Bounty) : null;
            if (contract == null || contract.state != ContractState.Active) return false;
            if (!best.Capture()) return false;
            inventory.TryPayCost(new[] { ResourceType.Cloth }, new[] { 2 });
            return true;
        }

        /// <summary>Dostarczenie pojmanego do portu: kontrakt zakonczony z premia i dobra karma.</summary>
        public bool TryDeliverCaptured()
        {
            GameManager gm = GameManager.Instance;
            if (gm == null || gm.PlayerObject == null) return false;
            BoatTravel boat = gm.PlayerObject.GetComponent<BoatTravel>();
            bool atPort = boat != null && boat.IsAtPort;
            WorldMap map = gm.worldMap;
            if (!atPort && map != null) atPort = map.GetNearestPort(gm.PlayerObject.transform.position, 35f) != null;
            if (!atPort) return false;

            NPCController[] npcs = FindObjectsOfType<NPCController>();
            for (int i = 0; i < npcs.Length; i++)
            {
                if (npcs[i] == null || !npcs[i].IsCaptured) continue;
                if (Vector3.Distance(gm.PlayerObject.transform.position, npcs[i].transform.position) > 12f) continue;
                NPCPsychology psyche = npcs[i].GetComponent<NPCPsychology>();
                if (psyche == null) continue;
                Contract contract = FindContractFor(psyche.npcId, ContractType.Bounty);
                if (contract == null || contract.state != ContractState.Active) continue;
                if (NpcDeathConsequences.Instance != null) NpcDeathConsequences.Instance.OnNpcCapturedAlive(psyche);
                CompleteContract(contract, captured: true, witnessed: true);
                Destroy(npcs[i].gameObject, 1f); // wiezienie portowe przejmuje pojmanego
                return true;
            }
            return false;
        }

        private void CompleteContract(Contract contract, bool captured, bool witnessed)
        {
            contract.state = ContractState.Completed;
            GameManager gm = GameManager.Instance;
            Inventory inventory = gm != null && gm.PlayerObject != null ? gm.PlayerObject.GetComponent<Inventory>() : null;

            float multiplier = captured ? captureRewardMultiplier : 1f;
            // Wykryte zabojstwo gildii: zleceniodawca placi polowe (ryzyko zostaje przy zabojcy).
            if (contract.type == ContractType.Assassination && witnessed) multiplier *= 0.5f;
            int payout = Mathf.RoundToInt(contract.rewardScrap * multiplier);
            if (inventory != null)
            {
                inventory.AddResource(ResourceType.MetalScrap, payout);
                if (!string.IsNullOrEmpty(contract.rewardResource) && contract.rewardAmount > 0)
                    inventory.AddResource(contract.rewardResource, contract.rewardAmount);
            }

            FateSystem fate = gm != null && gm.PlayerObject != null ? gm.PlayerObject.GetComponent<FateSystem>() : null;
            if (contract.type == ContractType.Bounty)
            {
                HunterReputation += captured ? 60 : 40;
                if (fate != null)
                {
                    fate.CommitDeed(captured ? DeedType.CaptureBountyTarget : DeedType.CompleteBountyContract,
                        "Kontrakt łowcy: " + contract.targetName);
                }
                contract.completionNote = captured ? "Pojmano żywcem: większa nagroda, lepsza karma." : "Winny martwy: kontrakt rozliczony.";
            }
            else
            {
                AssassinReputation += witnessed ? 20 : 50; // ciche zabojstwo ceni gildia wyzej
                if (fate != null) fate.CommitDeed(DeedType.CompleteAssassinContract, "Kontrakt gildii: " + contract.targetName);
                contract.completionNote = witnessed ? "Wykryto zabójstwo: połowa zapłaty, nagroda za twoją głowę." : "Ciche zabójstwo: brak świadków, pełna zapłata. NEON jednak widział.";
            }

            _ledger.Add("Kontrakt ukończony: " + contract.id + " (+" + payout + " złomu) " + contract.completionNote);
            ReportContractDecision(contract, payout);
            if (OnContractCompleted != null) OnContractCompleted.Invoke(contract);
        }

        private void FailContract(Contract contract, string reason)
        {
            contract.state = ContractState.Failed;
            contract.completionNote = reason;
            if (contract.type == ContractType.Bounty) HunterReputation = Mathf.Max(0, HunterReputation - 15);
            else AssassinReputation = Mathf.Max(0, AssassinReputation - 20);
            _ledger.Add("Kontrakt nieudany: " + contract.id + " — " + reason);
            if (OnContractFailed != null) OnContractFailed.Invoke(contract);
        }

        /// <summary>Kontrakt NEON-a zapisywany w ksiedze decyzji (odpowiedzialnosc algorytmiczna).</summary>
        private void ReportContractDecision(Contract contract, int payout)
        {
            GameManager gm = GameManager.Instance;
            if (gm == null || gm.NeonClient == null) return;
            var report = new DeedReport
            {
                accountId = gm.CurrentAccount != null ? gm.CurrentAccount.accountId : "unknown",
                playerName = gm.CurrentAccount != null ? gm.CurrentAccount.displayName : "Player",
                deedType = contract.type == ContractType.Bounty ? "CompleteBountyContract" : "CompleteAssassinContract",
                weight = contract.type == ContractType.Bounty ? 8 : -20,
                regionId = contract.targetRegion,
                timestampUtc = DateTime.UtcNow.ToString("o"),
                note = "contract=" + contract.id + "; payout=" + payout + "; " + contract.completionNote
            };
            gm.ReportDeedToNeon(report);
        }

        // ---------- Kariery: dolaczanie, odkupienie, zdrada ----------

        private void SetCareer(CareerPath path, string reason)
        {
            if (Career == path) return;
            CareerPath before = Career;
            Career = path;
            _ledger.Add("Kariera: " + before + " → " + path + " (" + reason + ")");
            if (OnCareerChanged != null) OnCareerChanged.Invoke(before, path);
        }

        /// <summary>Dolacz do Gildii Cieni (kryjowka). Lowca dolaczajacy do gildii traci reputacje lowcy.</summary>
        public bool JoinGuild()
        {
            if (Career == CareerPath.Assassin) return false;
            if (Career == CareerPath.BountyHunter)
            {
                HunterReputation = 0;
                ReputationSystem rep = ReputationSystem.Instance;
                if (rep != null && GameManager.Instance != null && GameManager.Instance.PlayerObject != null)
                    rep.ReportDeedWitnessed("JoinAssassinGuild", -4f, GameManager.Instance.PlayerObject.transform.position,
                        GameManager.Instance.CurrentPlayerRegion().ToString());
            }
            SetCareer(CareerPath.Assassin, "przysięga Gildii Cieni");
            if (LastNeon.NEON.NeonVoice.Instance != null)
                LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Wybrałeś cień. Pamiętaj — ja widzę także w ciemności.");
            return true;
        }

        /// <summary>Odkupienie: zabojca porzuca gildie i zostaje lowca. Gildia poluje na zdrajce.</summary>
        public bool TryRedeem()
        {
            if (Career != CareerPath.Assassin) return false;
            AssassinReputation = 0;
            AssassinKnown = false;
            GuildHuntsPlayer = true;
            SetCareer(CareerPath.BountyHunter, "odkupienie: zdrada gildii");
            GameManager gm = GameManager.Instance;
            FateSystem fate = gm != null && gm.PlayerObject != null ? gm.PlayerObject.GetComponent<FateSystem>() : null;
            if (fate != null)
            {
                fate.CommitDeed(DeedType.RedeemPath, "Odkupienie: porzucenie Gildii Cieni");
                fate.CommitDeed(DeedType.BetrayGuild, "Zdrada gildii (złamanie przysięgi)");
            }
            ReputationSystem rep = ReputationSystem.Instance;
            if (rep != null) rep.ForceBounty(250, "gildia ściga zdrajcę");
            if (LastNeon.NEON.NeonVoice.Instance != null)
                LastNeon.NEON.NeonVoice.Instance.Speak("NEON: Odkupienie jest możliwe, ale gildia nie zapomina. Idź drogą sprawiedliwości.");
            return true;
        }

        /// <summary>Falszywa tozsamosc gildii: zdejmuje nagrode za glowe (koszt zlomu, tylko zabojca).</summary>
        public bool TryFalseIdentity()
        {
            if (Career != CareerPath.Assassin) return false;
            GameManager gm = GameManager.Instance;
            Inventory inventory = gm != null && gm.PlayerObject != null ? gm.PlayerObject.GetComponent<Inventory>() : null;
            if (inventory == null) return false;
            if (!inventory.TryPayCost(new[] { ResourceType.MetalScrap }, new[] { falseIdentityCostScrap })) return false;
            AssassinKnown = false;
            ReputationSystem rep = ReputationSystem.Instance;
            if (rep != null) rep.ClearBounty("fałszywa tożsamość Gildii Cieni");
            _ledger.Add("Fałszywa tożsamość: nagroda zdjęta za " + falseIdentityCostScrap + " złomu.");
            return true;
        }

        /// <summary>Tekst ksiegi kontraktow (panele NEON-a / admin).</summary>
        public string GetLedgerText(int maxEntries = 12)
        {
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("KSIĘGA KONTRAKTÓW (kariera: " + Career + ", łowca: " + HunterRankName + " " + HunterReputation
                + ", gildia: " + AssassinRankName + " " + AssassinReputation + ")");
            int shown = 0;
            for (int i = _ledger.Count - 1; i >= 0 && shown < maxEntries; i--, shown++)
                sb.AppendLine("• " + _ledger[i]);
            if (_ledger.Count == 0) sb.AppendLine("Brak wpisów. Kontrakty czekają na tablicach ogłoszeń i w kryjówkach gildii.");
            return sb.ToString();
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.careerPath = (int)Career;
            save.hunterReputation = HunterReputation;
            save.assassinReputation = AssassinReputation;
            var targets = new List<string>();
            var types = new List<int>();
            foreach (Contract c in ActiveContracts())
            {
                targets.Add(c.targetNpcId);
                types.Add((int)c.type);
            }
            save.activeContractTargets = targets.ToArray();
            save.activeContractTypes = types.ToArray();
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            Career = (CareerPath)save.careerPath;
            HunterReputation = Mathf.Max(0, save.hunterReputation);
            AssassinReputation = Mathf.Max(0, save.assassinReputation);
            GenerateContracts();
            if (save.activeContractTargets != null)
            {
                for (int i = 0; i < save.activeContractTargets.Length; i++)
                {
                    ContractType type = save.activeContractTypes != null && i < save.activeContractTypes.Length
                        ? (ContractType)save.activeContractTypes[i] : ContractType.Bounty;
                    Contract c = FindContractFor(save.activeContractTargets[i], type);
                    if (c != null && c.state == ContractState.Available) c.state = ContractState.Active;
                }
            }
        }
    }
}
