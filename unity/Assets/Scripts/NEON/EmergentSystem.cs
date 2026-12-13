// Last Neon - EmergentSystem.cs
// EMERGENCJA NEON-a: zachowania swiata wylaniaja sie z interakcji systemow
// (pogoda x gatunki x karma x sejsmika x gospodarka x plotka), a nie
// wylacznie ze skryptow. Decyzja Wiktora (2026-12-13): system emergentny.
//
// Model lokalny (lustro rdzenia NEON-a emergent.py):
// - Sygnaly: WeatherSystem (burza neonowa/deszcz), KarmaSystem (karma gracza),
//   SeismicSystem (ostatnie trzesienie), WorldMap (regiony: roslinnosc,
//   zagrozenie, magia, neon), ReputationSystem (plotki/nagrody), populacje
//   stworzen (wilki/swietliki/golemy/kruki w scenie).
// - Reguly interakcji lacza co najmniej dwa systemy i zwracaja intensywnosc
//   lancucha 0..1 z przeslankami. Lancuch wylania sie po przekroczeniu progu,
//   jest podtrzymywany sygnalami i gasnie, gdy sygnaly znikaja (histereza).
// - Efekty sa stopniowe: mnozniki cen per region (Market), agresja wilkow
//   (NeonWolfAI), strach/migracje NPC (zdarzenia), regeneracja many,
//   predkosc plotki (ReputationSystem), podpowiedzi zadan (NeonVoice/HUD).
// - Zdarzenia emergentne raportowane do rdzenia NEON-a (NeonCoreClient:
//   POST /emergent/evaluate) i do ksiegii decyzji przez rdzen; lokalnie
//   dzialaja tez offline.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.World;
using LastNeon.NPC;

namespace LastNeon.NEON
{
    [Serializable]
    public class EmergentChain
    {
        public string id;
        public string ruleId;
        public string namePl;
        public string scopeKey;          // region:<RegionId> / player / world / island:<IslandId>
        public RegionId region;
        public float intensity;          // 0..1
        public float ageSeconds;
        public string narrative;
        public string questHint;
        public string premisesSummary;
    }

    public class EmergentSystem : MonoBehaviour
    {
        public static EmergentSystem Instance { get; private set; }

        [Header("Emergencja")]
        public float evaluationIntervalSeconds = 5f;
        public float chainThreshold = 0.35f;
        public float chainSustain = 0.22f;
        public float chainDecayPerTick = 0.82f;
        public int maxNewChainsPerEvaluation = 8;
        public float maxChainAgeSeconds = 3600f;

        private readonly List<EmergentChain> _active = new List<EmergentChain>();
        public IReadOnlyList<EmergentChain> ActiveChains { get { return _active; } }

        private readonly Dictionary<RegionId, float> _priceMultipliers = new Dictionary<RegionId, float>();
        private float _timer;
        private int _nextSeq = 1;
        private float _lastQuakeMagnitude;
        private RegionId _lastQuakeRegion;
        private float _secondsSinceQuake = float.MaxValue;
        private bool _subscribed;

        public event Action<EmergentChain> OnChainEmerged;
        public event Action<EmergentChain> OnChainExpired;
        public event Action<EmergentChain> OnChainUpdated;

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
        }

        private void OnEnable() { Subscribe(); }
        private void OnDisable() { Unsubscribe(); }

        private void Subscribe()
        {
            if (_subscribed) return;
            var seismic = FindObjectOfType<SeismicSystem>();
            if (seismic != null) seismic.OnEarthquakeStarted += OnQuake;
            _subscribed = true;
        }

        private void Unsubscribe()
        {
            if (!_subscribed) return;
            var seismic = FindObjectOfType<SeismicSystem>();
            if (seismic != null) seismic.OnEarthquakeStarted -= OnQuake;
            _subscribed = false;
        }

        private void OnQuake(EarthquakeEvent evt)
        {
            if (evt == null) return;
            _lastQuakeMagnitude = evt.magnitude;
            _lastQuakeRegion = evt.region;
            _secondsSinceQuake = 0f;
            EvaluateNow(); // wstrzas natychmiast zmienia kombinacje sygnalow
        }

        private void Update()
        {
            _secondsSinceQuake += Time.deltaTime;
            _timer += Time.deltaTime;
            if (_timer < evaluationIntervalSeconds) return;
            _timer = 0f;
            EvaluateNow();
        }

        // ------------------------------------------------------------------
        // Sygnaly
        // ------------------------------------------------------------------

        private struct Signals
        {
            public float NeonStorm;      // 0..1
            public float Rain;           // 0..1
            public bool IsNight;
            public int Karma;
            public float RumorStrength;  // 0..1
            public int Bounties;
            public bool RecentQuake;
            public float QuakeMagnitude;
            public RegionId QuakeRegion;
            public int Wolves;
            public int Fireflies;
            public int Golems;
            public int Crows;
            public bool PortalsOpen;
        }

        private Signals CollectSignals()
        {
            var s = new Signals();
            var gm = GameManager.Instance;
            var weather = gm != null ? gm.weatherSystem : FindObjectOfType<WeatherSystem>();
            if (weather != null)
            {
                s.NeonStorm = weather.CurrentWeather == WeatherType.NeonStorm ? Mathf.Max(0.6f, weather.Severity) : 0.05f;
                s.Rain = weather.IsRaining ? Mathf.Max(0.4f, weather.Severity) : 0.05f;
            }
            s.IsNight = CoreBridge.IsNight();
            s.Karma = KarmaSystem.Instance != null ? KarmaSystem.Instance.KarmaScore : 0;
            s.PortalsOpen = KarmaSystem.Instance == null || KarmaSystem.Instance.PortalsOpen;
            s.RecentQuake = _secondsSinceQuake < 900f;
            s.QuakeMagnitude = _lastQuakeMagnitude;
            s.QuakeRegion = _lastQuakeRegion;
            s.Wolves = FindObjectsOfType<Creatures.NeonWolfAI>().Length;
            s.Fireflies = FindObjectsOfType<Creatures.RuneFirefly>().Length;
            s.Golems = FindObjectsOfType<Creatures.RustGolemAI>().Length;
            s.Crows = FindObjectsOfType<Creatures.RuneCrowAI>().Length;
            var rep = ReputationSystem.Instance;
            if (rep != null)
            {
                s.Bounties = rep.HasBounty("Marcus") ? 1 : 0;
                s.RumorStrength = Mathf.Clamp01(rep.ActiveRumours.Count / 6f);
            }
            return s;
        }

        // ------------------------------------------------------------------
        // Reguly interakcji (lustro emergent.py)
        // ------------------------------------------------------------------

        private class Candidate
        {
            public string ruleId;
            public string namePl;
            public string scopeKey;
            public RegionId region;
            public float intensity;
            public string narrative;
            public string questHint;
            public string premises;
        }

        private List<Candidate> EvaluateRules(Signals s)
        {
            var outList = new List<Candidate>();
            var map = FindObjectOfType<WorldMap>();
            if (map == null) return outList;

            foreach (var region in map.Regions.Values)
            {
                // 1) Burza neonowa x wilki -> nocne polowania.
                float wolfStrength = Mathf.Clamp01(s.Wolves / 6f);
                if ((s.NeonStorm >= 0.22f || region.dangerLevel >= 0.4f) && s.Wolves > 0)
                {
                    float intensity = s.NeonStorm * 0.6f + wolfStrength * 0.25f + region.dangerLevel * 0.15f + (s.IsNight ? 0.1f : 0f);
                    if (intensity >= chainSustain)
                        outList.Add(new Candidate
                        {
                            ruleId = "neon_storm_wolf_hunts", namePl = "Nocne polowania wilków",
                            scopeKey = "region:" + region.id, region = region.id, intensity = Mathf.Clamp01(intensity),
                            narrative = "Burza neonowa ładuje stada wilków w regionie " + region.displayName + "; nocą polują odważniej.",
                            questHint = "Przetrwaj nocne polowanie",
                            premises = "storm=" + s.NeonStorm.ToString("0.00") + " wolves=" + s.Wolves + " danger=" + region.dangerLevel.ToString("0.00")
                        });
                }

                // 2) Susza x plotka -> migracje NPC i wzrost cen.
                float scarcity = Mathf.Clamp01((0.3f - region.vegetationLevel) / 0.3f) * 0.7f + region.dangerLevel * 0.3f;
                if (scarcity >= 0.5f && (s.RumorStrength >= 0.15f || region.vegetationLevel <= 0.05f))
                {
                    float intensity = scarcity * 0.45f + s.RumorStrength * 0.35f + 0.15f;
                    if (intensity >= chainSustain)
                        outList.Add(new Candidate
                        {
                            ruleId = "drought_rumor_migration", namePl = "Migracje za plotką o bogactwie",
                            scopeKey = "region:" + region.id, region = region.id, intensity = Mathf.Clamp01(intensity),
                            narrative = "Susza w regionie " + region.displayName + " i plotka o dostatku pchają ludzi w drogę; ceny rosną.",
                            questHint = "Pomóż wędrowcom z regionu suszy",
                            premises = "scarcity=" + scarcity.ToString("0.00") + " rumor=" + s.RumorStrength.ToString("0.00")
                        });
                }

                // 3) Rozkwit many swietlikow.
                if (region.magicLevel >= 0.4f && s.Fireflies > 0)
                {
                    float intensity = Mathf.Clamp01(s.Fireflies / 10f) * 0.5f + region.magicLevel * 0.35f + region.vegetationLevel * 0.15f;
                    if (intensity >= chainSustain)
                        outList.Add(new Candidate
                        {
                            ruleId = "firefly_magic_bloom", namePl = "Rozkwit many świetlików",
                            scopeKey = "region:" + region.id, region = region.id, intensity = Mathf.Clamp01(intensity),
                            narrative = "Świetliki w regionie " + region.displayName + " rozkwitają wraz z magią; mana płynie szybciej.",
                            questHint = "Zbierz pył runiczny świetlików",
                            premises = "fireflies=" + s.Fireflies + " magic=" + region.magicLevel.ToString("0.00")
                        });
                }

                // 4) Konflikty o zasoby.
                if (region.vegetationLevel <= 0.05f || scarcity >= 0.65f)
                {
                    float intensity = scarcity * 0.55f + region.dangerLevel * 0.3f + 0.1f;
                    if (intensity >= chainSustain)
                        outList.Add(new Candidate
                        {
                            ruleId = "scarcity_conflict", namePl = "Konflikty o zasoby",
                            scopeKey = "region:" + region.id, region = region.id, intensity = Mathf.Clamp01(intensity),
                            narrative = "Niedobór w regionie " + region.displayName + " rodzi konflikty o zasoby.",
                            questHint = "Rozstrzygnij spór o studnię",
                            premises = "scarcity=" + scarcity.ToString("0.00") + " danger=" + region.dangerLevel.ToString("0.00")
                        });
                }

                // 5) Odrodzenie po deszczu.
                if (region.vegetationLevel <= 0.15f && s.Rain >= 0.3f)
                {
                    float intensity = s.Rain * 0.55f + Mathf.Clamp01((0.2f - region.vegetationLevel) / 0.2f) * 0.45f;
                    if (intensity >= chainSustain)
                        outList.Add(new Candidate
                        {
                            ruleId = "rain_regrowth", namePl = "Odrodzenie po deszczu",
                            scopeKey = "region:" + region.id, region = region.id, intensity = Mathf.Clamp01(intensity),
                            narrative = "Deszcz odradza region " + region.displayName + "; zieleń wraca, ceny żywności miękną.",
                            questHint = "Zbierz zioła po deszczu",
                            premises = "rain=" + s.Rain.ToString("0.00") + " vegetation=" + region.vegetationLevel.ToString("0.00")
                        });
                }
            }

            // 6) Trzesienie x zla karma -> fala lowcow nagrod.
            if (s.RecentQuake && s.Karma <= -10)
            {
                float intensity = Mathf.Clamp01(s.QuakeMagnitude / 8f) * 0.4f + Mathf.Clamp01(Mathf.Abs(s.Karma) / 60f) * 0.45f + 0.15f;
                outList.Add(new Candidate
                {
                    ruleId = "quake_bad_karma_bounty_wave", namePl = "Fala łowców po wstrząsie",
                    scopeKey = "player", region = s.QuakeRegion, intensity = Mathf.Clamp01(intensity),
                    narrative = "Wstrząs odsłonił ślady twoich czynów; karma przyciąga falę łowców nagród.",
                    questHint = "Ratuj ocalałych spod gruzów",
                    premises = "quake=" + s.QuakeMagnitude.ToString("0.0") + " karma=" + s.Karma
                });
            }

            // 7) Golemy straznicy ruin po wstrzasie.
            if (s.RecentQuake && s.Golems > 0)
            {
                float intensity = Mathf.Clamp01(s.Golems / 3f) * 0.5f + Mathf.Clamp01(s.QuakeMagnitude / 8f) * 0.35f + 0.15f;
                outList.Add(new Candidate
                {
                    ruleId = "golem_quake_guardians", namePl = "Golemy strażnicy ruin",
                    scopeKey = "region:" + s.QuakeRegion, region = s.QuakeRegion, intensity = Mathf.Clamp01(intensity),
                    narrative = "Golemy zajęły ruiny po wstrząsie; pilnują ocalałych i odstraszają szabrowników.",
                    questHint = "Ratuj ocalałych spod gruzów",
                    premises = "golems=" + s.Golems + " quake=" + s.QuakeMagnitude.ToString("0.0")
                });
            }

            // 8) Krucza poczta plotek.
            if (s.Crows > 0 && (s.RumorStrength > 0.1f || s.Bounties > 0))
            {
                float intensity = Mathf.Clamp01(s.Crows / 5f) * 0.45f + s.RumorStrength * 0.4f + Mathf.Clamp01(s.Bounties / 3f) * 0.15f;
                if (intensity >= chainSustain)
                    outList.Add(new Candidate
                    {
                        ruleId = "raven_rumor_spread", namePl = "Krucza poczta plotek",
                        scopeKey = "world", region = s.QuakeRegion, intensity = Mathf.Clamp01(intensity),
                        narrative = "Kruki niosą wieści między wyspami szybciej niż statki; reputacja dogania prawdę.",
                        questHint = "Podążaj za krukami do źródła wieści",
                        premises = "crows=" + s.Crows + " rumor=" + s.RumorStrength.ToString("0.00") + " bounties=" + s.Bounties
                    });
            }

            // 9) Boom handlowy czystych szlakow.
            if (s.Karma >= 15)
            {
                float intensity = Mathf.Clamp01(s.Karma / 60f) * 0.55f + (s.PortalsOpen ? 0.3f : 0.05f) + 0.15f;
                outList.Add(new Candidate
                {
                    ruleId = "good_karma_trade_boom", namePl = "Boom handlowy czystych szlaków",
                    scopeKey = "player", region = s.QuakeRegion, intensity = Mathf.Clamp01(intensity),
                    narrative = "Twoje czyste szlaki ożywiają handel; kupcy chętniej płyną, a morze jest łaskawsze.",
                    questHint = "Eskortuj karawanę kupców",
                    premises = "karma=" + s.Karma + " portalsOpen=" + s.PortalsOpen
                });
            }

            // 10) Dryf izolowanej wyspy (zamkniete portale).
            if (!s.PortalsOpen)
            {
                outList.Add(new Candidate
                {
                    ruleId = "portal_isolation_drift", namePl = "Dryf izolowanej wyspy",
                    scopeKey = "world", region = s.QuakeRegion, intensity = 0.45f,
                    narrative = "Zamknięte portale NEON-a izolują wyspy; ceny rosną, a gatunki dryfują we własną stronę.",
                    questHint = "Otwórz szlak morski na odciętą wyspę",
                    premises = "portalsOpen=false karma=" + s.Karma
                });
            }

            return outList;
        }

        // ------------------------------------------------------------------
        // Ewaluacja lancuchow
        // ------------------------------------------------------------------

        public void EvaluateNow()
        {
            var signals = CollectSignals();
            var candidates = EvaluateRules(signals);
            candidates.Sort((a, b) => b.intensity.CompareTo(a.intensity));

            var seen = new HashSet<string>();
            int newBudget = maxNewChainsPerEvaluation;
            foreach (var cand in candidates)
            {
                string key = cand.ruleId + "|" + cand.scopeKey;
                seen.Add(key);
                var existing = _active.Find(c => c.ruleId == cand.ruleId && c.scopeKey == cand.scopeKey);
                if (existing != null)
                {
                    existing.intensity = Mathf.Clamp01(existing.intensity * 0.4f + cand.intensity * 0.6f);
                    existing.narrative = cand.narrative;
                    existing.questHint = cand.questHint;
                    existing.premisesSummary = cand.premises;
                    existing.ageSeconds += evaluationIntervalSeconds;
                    if (OnChainUpdated != null) OnChainUpdated.Invoke(existing);
                }
                else if (cand.intensity >= chainThreshold && newBudget > 0)
                {
                    newBudget--;
                    var chain = new EmergentChain
                    {
                        id = "EMG-L" + (_nextSeq++).ToString("0000"),
                        ruleId = cand.ruleId,
                        namePl = cand.namePl,
                        scopeKey = cand.scopeKey,
                        region = cand.region,
                        intensity = cand.intensity,
                        narrative = cand.narrative,
                        questHint = cand.questHint,
                        premisesSummary = cand.premises
                    };
                    _active.Add(chain);
                    if (OnChainEmerged != null) OnChainEmerged.Invoke(chain);
                    Announce(chain);
                }
            }

            // Wygaszanie lancuchow bez podtrzymujacych sygnalow.
            for (int i = _active.Count - 1; i >= 0; i--)
            {
                var chain = _active[i];
                string key = chain.ruleId + "|" + chain.scopeKey;
                if (seen.Contains(key)) continue;
                chain.intensity *= chainDecayPerTick;
                chain.ageSeconds += evaluationIntervalSeconds;
                if (chain.intensity < chainSustain || chain.ageSeconds > maxChainAgeSeconds)
                {
                    _active.RemoveAt(i);
                    if (OnChainExpired != null) OnChainExpired.Invoke(chain);
                }
            }

            RecomputeEconomy();
        }

        private void Announce(EmergentChain chain)
        {
            // NEON komentuje emergencje glosem swiata; rdzen rejestruje decyzje.
            var voice = FindObjectOfType<NeonVoice>();
            if (voice != null) voice.Speak(chain.narrative);
            var client = FindObjectOfType<NeonCoreClient>();
            if (client != null) client.ReportEmergentEvaluation();
        }

        private void RecomputeEconomy()
        {
            _priceMultipliers.Clear();
            foreach (var chain in _active)
            {
                float delta = 0f;
                switch (chain.ruleId)
                {
                    case "drought_rumor_migration": delta = 0.12f; break;
                    case "scarcity_conflict": delta = 0.10f; break;
                    case "portal_isolation_drift": delta = 0.08f; break;
                    case "firefly_magic_bloom": delta = -0.08f; break;
                    case "rain_regrowth": delta = -0.06f; break;
                    case "good_karma_trade_boom": delta = -0.05f; break;
                }
                if (Mathf.Approximately(delta, 0f)) continue;
                float current;
                _priceMultipliers.TryGetValue(chain.region, out current);
                if (current <= 0f) current = 1f;
                _priceMultipliers[chain.region] = Mathf.Clamp(current + delta * chain.intensity, 0.6f, 2.2f);
            }
        }

        // ------------------------------------------------------------------
        // Efekty dla innych systemow (zapytania)
        // ------------------------------------------------------------------

        /// <summary>Mnoznik cen regionu z emergencji (Market).</summary>
        public float PriceMultiplier(RegionId region)
        {
            float value;
            return _priceMultipliers.TryGetValue(region, out value) ? value : 1f;
        }

        /// <summary>Mnoznik agresji wilkow z lancucha nocnych polowan (NeonWolfAI).</summary>
        public float WolfAggressionMultiplier(RegionId region)
        {
            float mult = 1f;
            foreach (var chain in _active)
                if (chain.ruleId == "neon_storm_wolf_hunts" && chain.region == region)
                    mult += 0.5f * chain.intensity;
            return mult;
        }

        /// <summary>Bonus regeneracji many z rozkwitu swietlikow.</summary>
        public float ManaRegenBonus(RegionId region)
        {
            float bonus = 0f;
            foreach (var chain in _active)
                if (chain.ruleId == "firefly_magic_bloom" && chain.region == region)
                    bonus += 0.25f * chain.intensity;
            return bonus;
        }

        /// <summary>Mnoznik predkosci plotki z kruczej poczty (ReputationSystem).</summary>
        public float RumorSpeedMultiplier()
        {
            float mult = 1f;
            foreach (var chain in _active)
                if (chain.ruleId == "raven_rumor_spread") mult += 0.6f * chain.intensity;
            return mult;
        }

        /// <summary>Strach NPC w regionie (polowania/konflikty): 0..1.</summary>
        public float NpcFear(RegionId region)
        {
            float fear = 0f;
            foreach (var chain in _active)
            {
                if (chain.region != region) continue;
                if (chain.ruleId == "neon_storm_wolf_hunts") fear += 0.4f * chain.intensity;
                if (chain.ruleId == "scarcity_conflict") fear += 0.3f * chain.intensity;
                if (chain.ruleId == "quake_bad_karma_bounty_wave") fear += 0.35f * chain.intensity;
            }
            return Mathf.Clamp01(fear);
        }

        public bool IsChainActive(string ruleId)
        {
            return _active.Exists(c => c.ruleId == ruleId);
        }

        public string AdminReport()
        {
            if (_active.Count == 0) return "Emergencja: brak aktywnych łańcuchów; sygnały świata nie przekroczyły progów interakcji.";
            var sb = new System.Text.StringBuilder();
            sb.AppendLine("Emergencja NEON-a — aktywne łańcuchy:");
            foreach (var chain in _active)
                sb.AppendLine("- " + chain.id + " " + chain.namePl + " [" + chain.scopeKey + "] "
                    + chain.intensity.ToString("0.00") + " | " + chain.narrative
                    + " (przesłanki: " + chain.premisesSummary + ")");
            return sb.ToString();
        }

        // ------------------------------------------------------------------
        // Zapis
        // ------------------------------------------------------------------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.emergentChainRuleIds = new string[_active.Count];
            save.emergentChainScopes = new string[_active.Count];
            save.emergentChainIntensities = new float[_active.Count];
            for (int i = 0; i < _active.Count; i++)
            {
                save.emergentChainRuleIds[i] = _active[i].ruleId;
                save.emergentChainScopes[i] = _active[i].scopeKey;
                save.emergentChainIntensities[i] = _active[i].intensity;
            }
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            _active.Clear();
            if (save == null || save.emergentChainRuleIds == null) return;
            for (int i = 0; i < save.emergentChainRuleIds.Length; i++)
            {
                RegionId region = RegionId.BielskoBiala;
                string scope = save.emergentChainScopes != null && i < save.emergentChainScopes.Length
                    ? save.emergentChainScopes[i] : "world";
                if (scope.StartsWith("region:"))
                    Enum.TryParse(scope.Substring("region:".Length), out region);
                _active.Add(new EmergentChain
                {
                    id = "EMG-L" + (_nextSeq++).ToString("0000"),
                    ruleId = save.emergentChainRuleIds[i],
                    namePl = save.emergentChainRuleIds[i],
                    scopeKey = scope,
                    region = region,
                    intensity = save.emergentChainIntensities != null && i < save.emergentChainIntensities.Length
                        ? save.emergentChainIntensities[i] : 0.4f
                });
            }
            RecomputeEconomy();
        }
    }
}
