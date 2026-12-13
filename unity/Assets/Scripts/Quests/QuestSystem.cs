// Last Neon — QuestSystem: common / fate / story / seismic-rescue / NPC
// trust & redemption quests. Objectives: gather, destroy, rescue, visit,
// kill, build, craft. Rewards: XP + resources. Feeds the HUD tracker.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.NEON;

namespace LastNeon.Quests
{
    public enum QuestCategory { Common, Fate, Story, SeismicRescue, NpcTrust, Redemption }
    public enum ObjectiveType { Gather, Destroy, Rescue, Visit, Kill, Build, Craft }
    public enum QuestState { Available, Active, Completed, Failed }

    [Serializable]
    public class QuestObjective
    {
        public ObjectiveType type = ObjectiveType.Gather;
        public string targetId = "Food";       // resource name / creature / region / npc id / item id
        public int required = 1;
        public int progress;
        public Vector3 markerPosition;
        public bool hasMarker;

        public bool IsComplete => progress >= required;

        public string Describe()
        {
            string verb = type switch
            {
                ObjectiveType.Gather => "Zbierz",
                ObjectiveType.Destroy => "Zniszcz",
                ObjectiveType.Rescue => "Uratuj",
                ObjectiveType.Visit => "Odwiedź",
                ObjectiveType.Kill => "Zabij",
                ObjectiveType.Build => "Zbuduj",
                ObjectiveType.Craft => "Wytwórz",
                _ => "Wykonaj"
            };
            return $"{verb}: {targetId} ({progress}/{required})";
        }
    }

    [Serializable]
    public class QuestDefinition
    {
        public string id = "quest_001";
        public string title = "Pierwsze kroki";
        public string description = "";
        public QuestCategory category = QuestCategory.Common;
        public List<QuestObjective> objectives = new List<QuestObjective>();
        public int xpReward = 50;
        public string rewardResource = "Food";
        public int rewardAmount = 2;
        public string requiredFatePath = "";   // "", "Clean", "Guilty" (redemption)
        public string region = "";
        public string giverNpcId = "";         // NPC zlecajacy: jego smierc zmienia/przerywa zadanie
        public string failReason = "";         // powod przepadniecia (smierc zlecajacego itd.)
        public QuestState state = QuestState.Available;

        public bool AllObjectivesComplete()
        {
            foreach (var o in objectives)
                if (!o.IsComplete) return false;
            return objectives.Count > 0;
        }
    }

    public class QuestSystem : MonoBehaviour
    {
        public static QuestSystem Instance { get; private set; }

        [Header("Quests")]
        public List<QuestDefinition> quests = new List<QuestDefinition>();
        public int maxTrackedQuests = 3;

        public event Action<QuestDefinition> OnQuestAccepted;
        public event Action<QuestDefinition> OnQuestCompleted;
        public event Action<QuestDefinition> OnQuestFailed;
        public event Action<QuestDefinition, QuestObjective> OnObjectiveProgress;

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
            if (quests.Count == 0) quests = BuildDefaultQuests();
        }

        private void Start()
        {
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnEarthquake += OnEarthquake;
        }

        private void OnDestroy()
        {
            if (NeonCoreClient.Instance != null)
                NeonCoreClient.Instance.OnEarthquake -= OnEarthquake;
        }

        // ------------------------------------------------ default content
        public static List<QuestDefinition> BuildDefaultQuests()
        {
            return new List<QuestDefinition>
            {
                new QuestDefinition
                {
                    id = "common_supplies", title = "Zapas na drogę",
                    description = "Zbierz jedzenie na przetrwanie w Meta Universum.",
                    category = QuestCategory.Common, xpReward = 40, rewardResource = "Scrap", rewardAmount = 3,
                    objectives = { new QuestObjective { type = ObjectiveType.Gather, targetId = "Food", required = 5 } }
                },
                new QuestDefinition
                {
                    id = "common_wolves", title = "Wilcze zagrożenie",
                    description = "Neonowe wilki podchodzą pod osadę. Przegnaj zagrożenie.",
                    category = QuestCategory.Common, xpReward = 80, rewardResource = "NeonShard", rewardAmount = 1,
                    objectives = { new QuestObjective { type = ObjectiveType.Kill, targetId = "NeonWolf", required = 3 } }
                },
                new QuestDefinition
                {
                    id = "common_golem", title = "Rdzawy strażnik",
                    description = "Zniszcz rdzawego golema strzegącego ruin.",
                    category = QuestCategory.Common, xpReward = 150, rewardResource = "Scrap", rewardAmount = 6,
                    objectives = { new QuestObjective { type = ObjectiveType.Destroy, targetId = "RustGolem", required = 1 } }
                },
                new QuestDefinition
                {
                    id = "fate_clean_path", title = "Czysta ścieżka",
                    description = "NEON obserwuje. Pomagaj innym i utrzymaj czysty los.",
                    category = QuestCategory.Fate, requiredFatePath = "Clean",
                    xpReward = 120, rewardResource = "Rune", rewardAmount = 2,
                    objectives = { new QuestObjective { type = ObjectiveType.Rescue, targetId = "NPC", required = 3 } }
                },
                new QuestDefinition
                {
                    id = "story_first_circle", title = "Pierwszy krąg runiczny",
                    description = "Odwiedź krąg runiczny, gdzie gromadzą się świetliki.",
                    category = QuestCategory.Story, xpReward = 60, rewardResource = "Rune", rewardAmount = 1,
                    objectives = { new QuestObjective { type = ObjectiveType.Visit, targetId = "RuneCircle", required = 1 } }
                },
                new QuestDefinition
                {
                    id = "story_shelter", title = "Schronienie",
                    description = "Zbuduj schronienie, zanim nadejdzie noc.",
                    category = QuestCategory.Story, xpReward = 70, rewardResource = "Wood", rewardAmount = 5,
                    objectives = { new QuestObjective { type = ObjectiveType.Build, targetId = "Shelter", required = 1 } }
                },
                new QuestDefinition
                {
                    id = "craft_artifact", title = "Pierwszy artefakt",
                    description = "Wytwórz artefakt ze złomu i run.",
                    category = QuestCategory.Common, xpReward = 90, rewardResource = "NeonShard", rewardAmount = 1,
                    objectives = { new QuestObjective { type = ObjectiveType.Craft, targetId = "NeonLantern", required = 1 } }
                },
                new QuestDefinition
                {
                    id = "npc_trust_elder", title = "Zaufanie starszego",
                    description = "Zdobądź zaufanie starszego osady dobrymi czynami.",
                    category = QuestCategory.NpcTrust, xpReward = 100, rewardResource = "Food", rewardAmount = 4,
                    objectives = { new QuestObjective { type = ObjectiveType.Rescue, targetId = "Elder", required = 1 } }
                },
                new QuestDefinition
                {
                    id = "redemption_path", title = "Droga odkupienia",
                    description = "Winny los można odkupić: ratuj ludzi i odbudowuj to, co zniszczone.",
                    category = QuestCategory.Redemption, requiredFatePath = "Guilty",
                    xpReward = 200, rewardResource = "Rune", rewardAmount = 3,
                    objectives =
                    {
                        new QuestObjective { type = ObjectiveType.Rescue, targetId = "NPC", required = 5 },
                        new QuestObjective { type = ObjectiveType.Build, targetId = "HouseRepair", required = 2 }
                    }
                }
            };
        }

        // ------------------------------------------------ lifecycle
        public bool CanAccept(QuestDefinition quest)
        {
            if (quest == null || quest.state != QuestState.Available) return false;
            if (!string.IsNullOrEmpty(quest.requiredFatePath)
                && CoreBridge.GetFatePathName() != quest.requiredFatePath) return false;
            return true;
        }

        public bool AcceptQuest(string questId)
        {
            var quest = FindQuest(questId);
            if (!CanAccept(quest)) return false;
            quest.state = QuestState.Active;
            OnQuestAccepted?.Invoke(quest);
            return true;
        }

        public QuestDefinition FindQuest(string questId)
        {
            foreach (var q in quests)
                if (q != null && q.id == questId) return q;
            return null;
        }

        public List<QuestDefinition> ActiveQuests()
        {
            var list = new List<QuestDefinition>();
            foreach (var q in quests)
                if (q != null && q.state == QuestState.Active) list.Add(q);
            return list;
        }

        /// <summary>Reports progress for any objective matching type+target.</summary>
        public void ReportProgress(ObjectiveType type, string targetId, int amount = 1, Vector3? atPosition = null)
        {
            foreach (var quest in quests)
            {
                if (quest == null || quest.state != QuestState.Active) continue;
                foreach (var obj in quest.objectives)
                {
                    if (obj.type != type) continue;
                    if (!string.Equals(obj.targetId, targetId, StringComparison.OrdinalIgnoreCase)) continue;
                    if (obj.IsComplete) continue;
                    obj.progress = Mathf.Min(obj.required, obj.progress + amount);
                    if (atPosition.HasValue) { obj.markerPosition = atPosition.Value; obj.hasMarker = true; }
                    OnObjectiveProgress?.Invoke(quest, obj);
                }
                if (quest.AllObjectivesComplete()) CompleteQuest(quest);
            }
        }

        /// <summary>Zadanie przepada (np. smierc zlecajacego NPC). NEON moze dostroic fabule zamiennikiem.</summary>
        public void FailQuest(QuestDefinition quest, string reason)
        {
            if (quest == null || quest.state == QuestState.Completed || quest.state == QuestState.Failed) return;
            quest.state = QuestState.Failed;
            quest.failReason = reason ?? "Zadanie przepadło.";
            OnQuestFailed?.Invoke(quest);
        }

        /// <summary>
        /// Smierc NPC: zadania zlecajacego przepadaja albo zmieniaja sie w odkupienie
        /// (NEON dostraja fabule: pochowek i pomoc rodzinie zmarlego). Cele Kill na zmarlego zaliczaja sie.
        /// </summary>
        public void OnNpcDied(string npcId, string npcRole, string region, bool killedByPlayer)
        {
            if (string.IsNullOrEmpty(npcId)) return;
            var replacements = new List<QuestDefinition>();
            foreach (var quest in quests)
            {
                if (quest == null) continue;
                // Cele zabicia zmarlego NPC: zaliczone (takze kontraktowo - weryfikuje ContractSystem).
                if (quest.state == QuestState.Active)
                {
                    foreach (var obj in quest.objectives)
                    {
                        if (obj.type == ObjectiveType.Kill && string.Equals(obj.targetId, npcId, StringComparison.OrdinalIgnoreCase))
                            obj.progress = obj.required;
                    }
                    if (quest.AllObjectivesComplete()) { CompleteQuest(quest); continue; }
                }
                // Zadania zlecajacego: martwy zleceniodawca nie odbierze zadania.
                bool giverDied = string.Equals(quest.giverNpcId, npcId, StringComparison.OrdinalIgnoreCase);
                bool rescueTargetDied = quest.state == QuestState.Active && quest.objectives.Exists(o =>
                    o.type == ObjectiveType.Rescue && string.Equals(o.targetId, npcId, StringComparison.OrdinalIgnoreCase));
                if (!giverDied && !rescueTargetDied) continue;
                if (quest.state != QuestState.Active && quest.state != QuestState.Available) continue;

                if (killedByPlayer && quest.state == QuestState.Active)
                {
                    // NEON dostraja fabule: zamiast nagrody - odkupienie (pochowek + pomoc bliskim).
                    FailQuest(quest, "Zleceniodawca nie żyje. NEON zmienia twój los: odkup winę.");
                    replacements.Add(new QuestDefinition
                    {
                        id = "atonement_" + npcId + "_" + DateTimeOffset.UtcNow.ToUnixTimeSeconds(),
                        title = "Odkupienie: " + region,
                        description = "NEON widział śmierć. Pochowaj ciało i pomóż bliskim zmarłego w regionie " + region + ".",
                        category = QuestCategory.Redemption,
                        region = region,
                        xpReward = 120,
                        rewardResource = "Rune",
                        rewardAmount = 1,
                        state = QuestState.Active,
                        objectives =
                        {
                            new QuestObjective { type = ObjectiveType.Rescue, targetId = "NPC", required = 2 },
                            new QuestObjective { type = ObjectiveType.Visit, targetId = region, required = 1 }
                        }
                    });
                }
                else
                {
                    FailQuest(quest, "Zleceniodawca nie żyje. Zadanie przepadło.");
                }
            }
            foreach (var replacement in replacements)
            {
                quests.Add(replacement);
                OnQuestAccepted?.Invoke(replacement);
            }
            if (replacements.Count > 0 && NeonVoice.Instance != null)
                NeonVoice.Instance.Speak("NEON: Śmierć zmienia opowieść. Dałem ci drogę odkupienia — idź nią, jeśli chcesz.");
        }

        private void CompleteQuest(QuestDefinition quest)
        {
            quest.state = QuestState.Completed;
            CoreBridge.AddPlayerXp(quest.xpReward);
            if (!string.IsNullOrEmpty(quest.rewardResource) && quest.rewardAmount > 0)
                CoreBridge.AddResource(quest.rewardResource, quest.rewardAmount);

            // Fate flavour: rescue/redemption completions are clean deeds.
            string deed = quest.category == QuestCategory.Redemption || quest.category == QuestCategory.SeismicRescue
                ? "RescueFromEarthquake" : "CompleteQuest";
            CoreBridge.ReportDeedToFate(deed, 1f);
            NeonCoreClient.Instance?.ReportDeed(deed, CoreBridge.GetCurrentRegionName(), 1f, "Quest: " + quest.title);
            OnQuestCompleted?.Invoke(quest);
        }

        // ------------------------------------------------ seismic rescue
        private void OnEarthquake(EarthquakeResponse resp)
        {
            if (resp == null || resp.blockedByQpyField) return;
            if (CoreBridge.IsRegionSeismicallySafe(resp.region)) return;
            var quest = new QuestDefinition
            {
                id = "rescue_" + resp.region + "_" + DateTimeOffset.UtcNow.ToUnixTimeSeconds(),
                title = "Ratunek: " + resp.region,
                description = "Trzęsienie ziemi w regionie " + resp.region + "! Ratuj ludzi z ruin. Grabież ruin to winny czyn.",
                category = QuestCategory.SeismicRescue,
                region = resp.region,
                xpReward = 150,
                rewardResource = "Rune",
                rewardAmount = 2,
                state = QuestState.Active,
                objectives =
                {
                    new QuestObjective { type = ObjectiveType.Rescue, targetId = "NPC", required = 3 },
                    new QuestObjective { type = ObjectiveType.Visit, targetId = resp.region, required = 1 }
                }
            };
            quests.Add(quest);
            OnQuestAccepted?.Invoke(quest);
        }

        // ------------------------------------------------ HUD tracker
        public string GetTrackerText()
        {
            var active = ActiveQuests();
            if (active.Count == 0) return "ZADANIA\nBrak aktywnych zadań.";
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("ZADANIA:");
            int shown = 0;
            foreach (var quest in active)
            {
                if (shown++ >= maxTrackedQuests) break;
                sb.AppendLine("▸ " + quest.title);
                foreach (var obj in quest.objectives)
                    sb.AppendLine("   " + obj.Describe() + (obj.IsComplete ? " ✓" : ""));
            }
            return sb.ToString();
        }

        public List<Vector3> GetActiveObjectiveMarkers()
        {
            var markers = new List<Vector3>();
            foreach (var quest in ActiveQuests())
                foreach (var obj in quest.objectives)
                    if (!obj.IsComplete && obj.hasMarker) markers.Add(obj.markerPosition);
            return markers;
        }
    }
}
