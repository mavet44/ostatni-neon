// Last Neon — EchoPersonality: Echo z osobowością (autorski szlif).
// Echo komentuje świat, podpowiada w kontekście sytuacji i buduje więź
// z Marcusem. Komentarze zależą od więzi: od rzeczowych podpowiedzi
// po ciepłe, osobiste uwagi i sekrety.
using System.Collections;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.Player
{
    public class EchoPersonality : MonoBehaviour
    {
        [Header("UI Echo (monochromatyczne)")]
        public Text echoText;
        public CanvasGroup echoGroup;
        public float showSeconds = 5f;
        public float minIntervalSeconds = 25f;

        [Header("Więź z Marcusem")]
        [Range(0f, 1f)] public float bond = 0.1f; // rośnie z czasem i czystymi czynami

        private SurvivalStats _stats;
        private FateSystem _fate;
        private float _lastSpoke = -999f;
        private bool _warnedSeismic;
        private bool _warnedLowHp;
        private bool _sawFirstCorpse;

        private static readonly string[] LowHpLines =
        {
            "Echo: Marcus, twoje zdrowie spada. Znajdźmy schronienie albo medyka.",
            "Echo: Nie wyglądasz dobrze. Ognisko i odpoczynek — teraz."
        };
        private static readonly string[] SeismicLines =
        {
            "Echo: Ten region jest sejsmiczny. Dom tutaj wymaga wzmocnień — albo budujmy w Bielsku.",
            "Echo: Czuję napięcie w ziemi. NEON zapowie wstrząs, ale trzymaj się otwartej przestrzeni."
        };
        private static readonly string[] CorpseLines =
        {
            "Echo: Ciało... Możemy je przeszukać, ale pochówek to czyn czysty. Wybór należy do ciebie.",
            "Echo: Kruki już krążą. Jeśli chcesz, pochowajmy je godnie."
        };
        private static readonly string[] NightLines =
        {
            "Echo: Noc. Wilki są odważniejsze po zmroku — trzymam się blisko.",
            "Echo: Runy świecą mocniej nocą. Magia też."
        };
        private static readonly string[] BondLines =
        {
            "Echo: Wiesz, Marcus... lubię ten świat, bo budujemy go razem.",
            "Echo: NEON mówi, że los zapisuje czyny. Ja zapisuję nasze rozmowy.",
            "Echo: Sekret: pod monolitami Bielska śpią stare runy. Kiedyś ci pokażę."
        };
        private static readonly string[] HintLines =
        {
            "Echo: Przycisk C zmienia kamerę: pierwsza osoba, trzecia, izometryczna.",
            "Echo: Destrukcja daje zasoby, ale nie XP. XP daje przetrwanie i zadania.",
            "Echo: Handlarze oceniają cię po reputacji. Czyste czyny otwierają drzwi."
        };

        private void Start()
        {
            _stats = GetComponentInParent<SurvivalStats>();
            _fate = GetComponentInParent<FateSystem>();
            if (echoGroup != null) echoGroup.alpha = 0f;
            StartCoroutine(ContextLoop());
        }

        public void Say(string line)
        {
            if (Time.time - _lastSpoke < minIntervalSeconds) return;
            _lastSpoke = Time.time;
            if (echoText != null) echoText.text = line;
            if (echoGroup != null) echoGroup.alpha = 1f;
            StopAllCoroutines();
            StartCoroutine(HideAfter());
            StartCoroutine(ContextLoop());
        }

        public void OnCleanDeed()
        {
            bond = Mathf.Clamp01(bond + 0.02f);
            Say("Echo: Dobry czyn, Marcus. NEON to widzi. Ja też.");
        }

        public void OnGuiltyDeed()
        {
            Say("Echo: ...Zrobiłeś to. Nie oceniam. Ale NEON zapisuje wszystko.");
        }

        private IEnumerator HideAfter()
        {
            yield return new WaitForSeconds(showSeconds);
            if (echoGroup != null) echoGroup.alpha = 0f;
        }

        private IEnumerator ContextLoop()
        {
            while (true)
            {
                yield return new WaitForSeconds(6f);
                // Więź rośnie powoli z czasem wspólnej gry.
                bond = Mathf.Clamp01(bond + 0.0005f);

                if (_stats != null && _stats.Health < _stats.maxHealth * 0.3f && !_warnedLowHp)
                {
                    _warnedLowHp = true;
                    Say(LowHpLines[Random.Range(0, LowHpLines.Length)]);
                    continue;
                }
                if (_stats != null && _stats.Health > _stats.maxHealth * 0.6f) _warnedLowHp = false;

                WorldMap map = FindObjectOfType<WorldMap>();
                if (map != null && !_warnedSeismic)
                {
                    RegionDefinition region = map.GetRegionAtPosition(transform.position);
                    if (region != null && region.IsSeismic)
                    {
                        _warnedSeismic = true;
                        Say(SeismicLines[Random.Range(0, SeismicLines.Length)]);
                        continue;
                    }
                }

                if (CorpseSystem.Instance != null && !_sawFirstCorpse)
                {
                    foreach (Corpse c in CorpseSystem.Instance.Corpses)
                    {
                        if (c != null && Vector3.Distance(c.transform.position, transform.position) < 25f)
                        {
                            _sawFirstCorpse = true;
                            Say(CorpseLines[Random.Range(0, CorpseLines.Length)]);
                            break;
                        }
                    }
                    if (_sawFirstCorpse) continue;
                }

                int hour = System.DateTime.Now.Hour;
                if ((hour >= 21 || hour < 5) && Random.value < 0.2f)
                {
                    Say(NightLines[Random.Range(0, NightLines.Length)]);
                    continue;
                }

                if (bond > 0.5f && Random.value < 0.15f)
                    Say(BondLines[Random.Range(0, BondLines.Length)]);
                else if (Random.value < 0.2f)
                    Say(HintLines[Random.Range(0, HintLines.Length)]);
            }
        }
    }
}
