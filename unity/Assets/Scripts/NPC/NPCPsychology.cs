// Last Neon — NPCPsychology: deterministic personality traits from NPC id,
// role presets, decaying emotions, deed memory (witnessed x2.2 / 90 days,
// rumour x0.78 / 30 days) and a player evaluation score -100..100 with
// confidence. NPCs react to reputation, never to the true fate — only NEON
// knows the truth.
using System;
using System.Collections.Generic;
using UnityEngine;

namespace LastNeon.NPC
{
    public enum NpcRole { Survivor, Trader, Guard, BountyHunter, Medic, Elder }

    [Serializable]
    public struct PersonalityTraits
    {
        [Range(0f, 1f)] public float courage;      // odwaga
        [Range(0f, 1f)] public float empathy;      // empatia
        [Range(0f, 1f)] public float greed;        // chciwość
        [Range(0f, 1f)] public float loyalty;      // lojalność
        [Range(0f, 1f)] public float fearfulness;  // strachliwość
        [Range(0f, 1f)] public float justice;      // sprawiedliwość
    }

    [Serializable]
    public class DeedMemory
    {
        public string deedType = "Neutral";
        public float severity;          // signed: positive = good deed
        public float weight;            // witnessed 2.2, rumour 0.78
        public float ageDays;
        public float maxAgeDays;        // witnessed 90, rumour 30
        public bool witnessed;

        public float CurrentInfluence()
        {
            if (ageDays >= maxAgeDays) return 0f;
            float fade = 1f - ageDays / maxAgeDays;
            return severity * weight * fade;
        }
    }

    public class NPCPsychology : MonoBehaviour
    {
        [Header("Identity")]
        public string npcId = "npc_001";
        public string displayName = "Ocalały";
        public NpcRole role = NpcRole.Survivor;
        public string homeRegion = "BielskoBiala";

        [Header("Relacje i zaloba (smierc bliskich ma konsekwencje)")]
        [Tooltip("Id bliskich NPC (rodzina/przyjaciele): ich smierc wywoluje zalobe i wrogosc.")]
        public string[] closeNpcIds = new string[0];
        [Range(0f, 1f)] public float grief; // zaloba po smierci bliskiej osoby (zanika powoli)

        [Header("List gonczy (kontrakty lowcow nagrod)")]
        public bool isWanted;               // winny NPC z nagroda za glowe
        public int wantedRewardScrap;       // nagroda (zlom) za pojmanie/zabicie
        public string wantedReason = "";    // np. "kradziez", "zabojstwo"

        [Header("Traits (deterministic from npcId + role preset)")]
        public PersonalityTraits traits;

        [Header("Emotions 0..1, decaying")]
        [Range(0f, 1f)] public float fear;
        [Range(0f, 1f)] public float trust = 0.3f;
        [Range(0f, 1f)] public float anger;
        [Range(0f, 1f)] public float gratitude;

        [Header("Memory decay (game days per real second)")]
        public float daysPerSecond = 0.01f;

        public List<DeedMemory> Memories { get; } = new List<DeedMemory>();

        /// <summary>What this NPC believes about the player, -100..100.</summary>
        public float PlayerEvaluation { get; private set; }
        /// <summary>How sure the NPC is, 0..1 (grows with direct evidence).</summary>
        public float EvaluationConfidence { get; private set; }

        private void Awake()
        {
            traits = GenerateTraits(npcId, role);
        }

        private void Update()
        {
            float dt = Time.deltaTime;
            // Emotions decay toward trait-driven baselines.
            fear = Mathf.MoveTowards(fear, traits.fearfulness * 0.3f, dt * 0.05f);
            anger = Mathf.MoveTowards(anger, grief * 0.5f, dt * 0.03f); // zaloba podtrzymuje gniew
            grief = Mathf.MoveTowards(grief, 0f, dt * 0.004f);          // zaloba zanika bardzo powoli
            gratitude = Mathf.MoveTowards(gratitude, 0f, dt * 0.02f);
            trust = Mathf.MoveTowards(trust, 0.3f + traits.empathy * 0.2f, dt * 0.01f);

            // Memories age and expire.
            float days = dt * daysPerSecond;
            for (int i = Memories.Count - 1; i >= 0; i--)
            {
                Memories[i].ageDays += days;
                if (Memories[i].ageDays >= Memories[i].maxAgeDays) Memories.RemoveAt(i);
            }
            RecalculateEvaluation();
        }

        // ------------------------------------------------ traits
        /// <summary>Deterministic traits: same npcId always yields the same person.</summary>
        public static PersonalityTraits GenerateTraits(string id, NpcRole role)
        {
            int seed = StableHash(id ?? "npc");
            var rng = new System.Random(seed);
            float R() => (float)rng.NextDouble();

            var t = new PersonalityTraits
            {
                courage = R(), empathy = R(), greed = R(),
                loyalty = R(), fearfulness = R(), justice = R()
            };

            // Role presets bias the random base.
            switch (role)
            {
                case NpcRole.Trader:
                    t.greed = Mathf.Clamp01(t.greed * 0.5f + 0.45f);
                    t.courage = Mathf.Clamp01(t.courage * 0.6f + 0.2f);
                    break;
                case NpcRole.Guard:
                    t.courage = Mathf.Clamp01(t.courage * 0.4f + 0.55f);
                    t.justice = Mathf.Clamp01(t.justice * 0.4f + 0.55f);
                    t.fearfulness *= 0.5f;
                    break;
                case NpcRole.BountyHunter:
                    t.courage = Mathf.Clamp01(t.courage * 0.3f + 0.65f);
                    t.greed = Mathf.Clamp01(t.greed * 0.5f + 0.4f);
                    t.empathy *= 0.4f;
                    break;
                case NpcRole.Medic:
                    t.empathy = Mathf.Clamp01(t.empathy * 0.3f + 0.65f);
                    t.justice = Mathf.Clamp01(t.justice * 0.5f + 0.35f);
                    break;
                case NpcRole.Elder:
                    t.justice = Mathf.Clamp01(t.justice * 0.4f + 0.5f);
                    t.loyalty = Mathf.Clamp01(t.loyalty * 0.4f + 0.5f);
                    t.greed *= 0.4f;
                    break;
                case NpcRole.Survivor:
                default:
                    t.fearfulness = Mathf.Clamp01(t.fearfulness * 0.6f + 0.3f);
                    break;
            }
            return t;
        }

        private static int StableHash(string s)
        {
            unchecked
            {
                int h = 17;
                foreach (char c in s) h = h * 31 + c;
                return h;
            }
        }

        // ------------------------------------------------ memory & evaluation
        /// <summary>Direct sight: strong, long-lived memory (x2.2, 90 days).</summary>
        public void WitnessDeed(string deedType, float signedSeverity)
        {
            Memories.Add(new DeedMemory
            {
                deedType = deedType,
                severity = signedSeverity,
                weight = 2.2f,
                maxAgeDays = 90f,
                witnessed = true
            });
            ReactEmotionally(signedSeverity, direct: true);
            RecalculateEvaluation();
        }

        /// <summary>Hearsay: weaker, short-lived memory (x0.78, 30 days).</summary>
        public void HearRumour(string deedType, float signedSeverity, float rumourStrength = 1f)
        {
            Memories.Add(new DeedMemory
            {
                deedType = deedType,
                severity = signedSeverity * Mathf.Clamp01(rumourStrength),
                weight = 0.78f,
                maxAgeDays = 30f,
                witnessed = false
            });
            ReactEmotionally(signedSeverity * 0.5f, direct: false);
            RecalculateEvaluation();
        }

        private void ReactEmotionally(float signedSeverity, bool direct)
        {
            float scale = direct ? 1f : 0.5f;
            if (signedSeverity < 0f)
            {
                fear = Mathf.Clamp01(fear + -signedSeverity * 0.06f * traits.fearfulness * scale + 0.05f * scale);
                anger = Mathf.Clamp01(anger + -signedSeverity * 0.05f * traits.justice * scale);
                trust = Mathf.Clamp01(trust - 0.08f * scale);
            }
            else if (signedSeverity > 0f)
            {
                gratitude = Mathf.Clamp01(gratitude + signedSeverity * 0.06f * scale);
                trust = Mathf.Clamp01(trust + 0.07f * traits.empathy * scale);
                fear = Mathf.Clamp01(fear - 0.04f * scale);
            }
        }

        public bool IsCloseTo(string otherNpcId)
        {
            if (string.IsNullOrEmpty(otherNpcId) || closeNpcIds == null) return false;
            for (int i = 0; i < closeNpcIds.Length; i++)
                if (closeNpcIds[i] == otherNpcId) return true;
            return false;
        }

        /// <summary>
        /// Smierc bliskiego NPC: zaloba, strach i gniew. Swiadek zbrodni pamieta zabojce;
        /// bez swiadkow zaloba jest cicha (gniew bez celu, wiekszy strach).
        /// </summary>
        public void OnCloseNpcDied(string deadNpcId, bool killerKnown)
        {
            grief = 1f;
            fear = Mathf.Clamp01(fear + 0.35f);
            anger = Mathf.Clamp01(anger + (killerKnown ? 0.6f : 0.25f));
            trust = Mathf.Clamp01(trust - (killerKnown ? 0.4f : 0.1f));
            if (killerKnown)
                WitnessDeed("KillNPC", -10f);
            else
                HearRumour("KillNPC", -6f, 0.8f);
            RecalculateEvaluation();
        }

        private void RecalculateEvaluation()
        {
            float sum = 0f;
            float evidence = 0f;
            foreach (var m in Memories)
            {
                sum += m.CurrentInfluence();
                evidence += m.witnessed ? 1f : 0.35f;
            }
            // Personality colours judgement: just NPCs weigh bad deeds heavier,
            // greedy ones forgive faster when the player pays (handled by Market).
            float justiceBias = 1f + (traits.justice - 0.5f) * 0.4f;
            float empathyBias = 1f + (traits.empathy - 0.5f) * 0.3f;
            float raw = sum * (sum < 0f ? justiceBias : empathyBias);

            // Kariery: lowcy nagrod szanowani przez sprawiedliwych, znani zabojcy budza strach.
            float careerBias = 0f;
            LastNeon.Quests.ContractSystem contracts = LastNeon.Quests.ContractSystem.Instance;
            if (contracts != null)
            {
                if (contracts.Career == LastNeon.Quests.CareerPath.BountyHunter && contracts.HunterRank >= 1)
                    careerBias += traits.justice > 0.5f ? 10f : 3f;
                if (contracts.AssassinKnown)
                    careerBias -= traits.empathy > 0.5f ? 16f : 8f;
            }
            // Karma NEON-a: NPC czuja cieżar karmy gracza, choc nie znaja prawdy o czynach.
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null) careerBias += karma.NpcTrustBonus * 0.5f;
            // Zaloba: NPC w zalobie oceniaja swiat (i gracza) surowiej.
            careerBias -= grief * 12f;

            PlayerEvaluation = Mathf.Clamp(raw * 4f + careerBias, -100f, 100f);
            EvaluationConfidence = Mathf.Clamp01(evidence / 6f);
        }

        /// <summary>Clean / Neutral / Guilty as this NPC sees it (reputation, not truth).</summary>
        public string PerceivedFatePath()
        {
            if (PlayerEvaluation >= 25f) return "Clean";
            if (PlayerEvaluation <= -25f) return "Guilty";
            return "Neutral";
        }

        public bool WillHelpPlayer() =>
            PlayerEvaluation >= 20f || (traits.empathy > 0.7f && PlayerEvaluation > -10f);

        public bool WillFleeFromPlayer() =>
            PlayerEvaluation <= -40f && traits.courage < 0.45f;

        public bool WillConfrontPlayer() =>
            PlayerEvaluation <= -35f && (traits.courage >= 0.6f || role == NpcRole.Guard || role == NpcRole.BountyHunter);

        public bool RefusesTrade() =>
            PlayerEvaluation <= -50f && traits.justice > 0.35f;

        /// <summary>Price multiplier this NPC applies: clean players pay less.</summary>
        public float PriceMultiplier()
        {
            float evalFactor = Mathf.Lerp(1.5f, 0.8f, (PlayerEvaluation + 100f) / 200f);
            float greedFactor = 1f + traits.greed * 0.25f;
            float gratitudeFactor = 1f - gratitude * 0.2f;
            return evalFactor * greedFactor * gratitudeFactor;
        }

        // ------------------------------------------------ dialogue
        /// <summary>Picks a Polish line matching the perceived fate path (zaloba ma pierwszenstwo).</summary>
        public string GetDialogueLine()
        {
            if (grief > 0.5f)
            {
                int gidx = Mathf.Abs(StableHash(npcId) + Mathf.FloorToInt(Time.time / 30f)) % GriefLines.Length;
                return GriefLines[gidx];
            }
            string path = PerceivedFatePath();
            string[] pool = path == "Clean" ? CleanLines : path == "Guilty" ? GuiltyLines : NeutralLines;
            // Deterministic-ish pick that still varies between visits.
            int idx = Mathf.Abs(StableHash(npcId) + Mathf.FloorToInt(Time.time / 30f)) % pool.Length;
            return pool[idx];
        }

        private static readonly string[] GriefLines =
        {
            "Straciłem bliską osobę. Nie mam dziś siły na rozmowy.",
            "Jego dom stoi pusty. Wciąż czekam, aż wróci... nie wróci.",
            "NEON widział, co się stało. Karma wróci do zabójcy, prędzej czy później.",
            "Pochowajmy zmarłych z godnością. To jedyne, co nam zostało.",
            "Boję się wychodzić po zmroku. Ktoś poluje na naszych.",
            "Jeśli wiesz, kto to zrobił — powiedz straży. Błagam."
        };

        // 32 Polish dialogue lines: 11 clean, 10 neutral, 11 guilty.
        private static readonly string[] CleanLines =
        {
            "Słyszałem, co zrobiłeś dla ludzi z sąsiedniej osady. Dziękuję.",
            "NEON patrzy na ciebie łaskawie. Widać to po twoich oczach.",
            "Usiądź przy ogniu. Dla takich jak ty zawsze znajdzie się miejsce.",
            "Pomogłeś naszym po trzęsieniu. Tego się nie zapomina.",
            "Weź to jedzenie. Zasłużyłeś na więcej niż suchy chleb.",
            "Dzieci pytają o ciebie. Mówią: to ten, co ratuje ludzi.",
            "Handlujmy uczciwie — dla ciebie ceny będą lepsze.",
            "Jeśli będziesz potrzebował schronienia, moje drzwi są otwarte.",
            "Wilki cię omijają, zauważyłeś? Czyste sumienie ma swój zapach.",
            "Medyk mówił, że leczysz za darmo. Niech NEON ci to wynagrodzi.",
            "Dobrze, że jesteś po naszej stronie. Świat potrzebuje takich ludzi."
        };

        private static readonly string[] NeutralLines =
        {
            "Nie znam cię jeszcze. Pokaż, kim jesteś, czynami.",
            "W Meta Universum każdy nosi swoją historię. Twojej jeszcze nie słyszałem.",
            "Handlować mogę, ale ostrożnie. Czasy są niepewne.",
            "NEON milczy o tobie. To ani dobry, ani zły znak.",
            "Uważaj na wilki po zmroku. I na ludzi — bywają gorsi.",
            "Słyszałem różne rzeczy. Prawda wyjdzie na jaw sama.",
            "Jeśli szukasz pracy, rozejrzyj się. Zawsze coś się znajdzie.",
            "Nie wchodź mi w drogę, a ja nie wejdę w twoją.",
            "Ziemia znów drżała w Krakowie. Tutaj, w Bielsku, śpimy spokojnie.",
            "Kruki krążą nad ruinami. Znak, że coś się zbliża."
        };

        private static readonly string[] GuiltyLines =
        {
            "Znam twoje czyny. NEON też je zna, nie łudź się.",
            "Odejdź. Ludzie tacy jak ty przynoszą tylko nieszczęście.",
            "Słyszałem o ruinach, które ograbiłeś. Wstydź się.",
            "Nie sprzedam ci nic. Moje towary nie są dla złodziei.",
            "Straż już wie o tobie. Lepiej nie pokazuj się w osadzie.",
            "Wilki idą za twoim zapachem. Winę czuć z daleka.",
            "Za twoją głowę wyznaczono nagrodę. Uważaj na łowców.",
            "Dzieci uciekają, gdy cię widzą. To mówi wszystko.",
            "NEON zapisuje każdy twój krok. Rozliczenie nadejdzie.",
            "Nie zbliżaj się do mojej rodziny. Rozumiesz?",
            "Odkupienie istnieje, ale droga do niego jest długa. Zacznij od pomocy innym."
        };
    }
}
