// Last Neon — NeonVoice: NEON jako postać z głosem (autorski szlif).
// Bóg świata przemawia do graczy: zapowiedzi wstrząsów, reakcje na czyny,
// raporty pokoleń, świt i zmierzch. Gracze słyszą głos publiczny; admin
// Marcus dostaje dodatkowo raporty szczegółowe (tylko w sesji admina).
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.Core;

namespace LastNeon.NEON
{
    public class NeonVoice : MonoBehaviour
    {
        public static NeonVoice Instance { get; private set; }

        [Header("UI głosu NEON-a (monochromatyczne)")]
        public Text voiceText;
        public CanvasGroup voiceGroup;
        public float charDelay = 0.03f;
        public float holdSeconds = 4.5f;

        [Header("Dźwięk głosu")]
        public AudioSource audioSource;
        public float voicePitch = 0.55f; // niski, monumentalny ton

        private readonly Queue<string> _queue = new Queue<string>();
        private bool _speaking;

        private static readonly string[] DawnLines =
        {
            "NEON: Świt. Świat znów oddycha, a ja liczę każdy wasz krok.",
            "NEON: Słońce wstaje nad Meta Universum. Wilki już węszą nowe szlaki."
        };
        private static readonly string[] DuskLines =
        {
            "NEON: Zmierzch. Czystym życzę schronienia, winnym — ostrożności.",
            "NEON: Noc nadchodzi. Runy świecą mocniej, gdy świat ciemnieje."
        };
        private static readonly string[] IdleLines =
        {
            "NEON: Widzę wasze czyny. Los każdego z was zapisuję własną ręką.",
            "NEON: Ziemia pamięta. Ja też.",
            "NEON: Kto buduje dom w bezpiecznym regionie, śpi spokojnie. Tak ustaliłem.",
            "NEON: Puszcza szumi o rzeczach starszych niż wasze miasta."
        };

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            if (voiceGroup != null) voiceGroup.alpha = 0f;
            if (audioSource == null) audioSource = gameObject.AddComponent<AudioSource>();
        }

        private void Start()
        {
            StartCoroutine(IdleVoiceLoop());
        }

        /// <summary>NEON przemawia (głos publiczny, słyszą wszyscy gracze).</summary>
        public void Speak(string line)
        {
            if (string.IsNullOrEmpty(line)) return;
            _queue.Enqueue(line);
            if (!_speaking) StartCoroutine(SpeakQueue());
        }

        /// <summary>Raport szczegółowy — wyłącznie dla admina Marcusa.</summary>
        public void SpeakToAdmin(string line)
        {
            if (!AdminAccess.IsAdminSession) return;
            Speak("NEON → Marcus: " + line);
        }

        public void AnnounceEarthquake(string region, float magnitude)
        {
            Speak("NEON: Ziemia drży pod " + region + ". Magnituda " + magnitude.ToString("0.0") + ". Szukajcie otwartej przestrzeni.");
        }

        public void ReactToDeed(string deedName, bool clean)
        {
            if (clean) Speak("NEON: Widzę twój czyn. Czystość rośnie w tobie.");
            else Speak("NEON: Zapisałem twój czyn. Los nie zapomina, nawet gdy ludzie nie widzieli.");
        }

        /// <summary>NEON zapowiada powrot karmy (karma wraca w czasie, proporcjonalnie do czynu).</summary>
        public void AnnounceKarmaReturn(bool good, string deedType)
        {
            if (good)
                Speak("NEON: Karma wraca do ciebie dobrem. Twoje czyny (" + deedType + ") nie poszły w zapomnienie.");
            else
                Speak("NEON: Karma wraca. Zapłata za czyn (" + deedType + ") nadchodzi — nie przed nią uciekniesz.");
        }

        /// <summary>NEON komentuje biezaca karme gracza (zapowiedzi powrotu).</summary>
        public void CommentKarma(int karmaScore)
        {
            if (karmaScore <= -55) Speak("NEON: Twoja karma jest ciężka jak kamień. Łowcy już węszą twój trop.");
            else if (karmaScore <= -25) Speak("NEON: Portale milczą dla ciebie. Odkupienie zaczyna się od pomocy innym.");
            else if (karmaScore >= 55) Speak("NEON: Błogosławię twoje drogi. Morze będzie ci łagodne.");
            else if (karmaScore >= 25) Speak("NEON: Dobra karma rośnie w tobie. Ludzie to czują.");
            else Speak("NEON: Twoja karma jest w równowadze. Każdy czyn przechyli szalę.");
        }

        public void AnnounceGeneration(int generation, string eventName)
        {
            Speak("NEON: Pokolenie " + generation + ". Wydarzenie świata: " + eventName + ".");
            SpeakToAdmin("raport pokolenia gotowy w panelu METASeed.");
        }

        public void AnnounceDawn() { Speak(DawnLines[Random.Range(0, DawnLines.Length)]); }
        public void AnnounceDusk() { Speak(DuskLines[Random.Range(0, DuskLines.Length)]); }

        private IEnumerator IdleVoiceLoop()
        {
            while (true)
            {
                yield return new WaitForSeconds(Random.Range(90f, 180f));
                if (!_speaking) Speak(IdleLines[Random.Range(0, IdleLines.Length)]);
            }
        }

        private IEnumerator SpeakQueue()
        {
            _speaking = true;
            while (_queue.Count > 0)
            {
                string line = _queue.Dequeue();
                yield return TypeLine(line);
                yield return new WaitForSeconds(holdSeconds);
            }
            if (voiceGroup != null) voiceGroup.alpha = 0f;
            _speaking = false;
        }

        private IEnumerator TypeLine(string line)
        {
            if (voiceText == null) yield break;
            if (voiceGroup != null) voiceGroup.alpha = 1f;
            voiceText.text = "";
            PlayVoiceTone(line.Length);
            for (int i = 0; i < line.Length; i++)
            {
                voiceText.text += line[i];
                yield return new WaitForSeconds(charDelay);
            }
        }

        private void PlayVoiceTone(int length)
        {
            // Syntetyczny, niski ton głosu boga świata (bez plików audio).
            if (audioSource == null) return;
            int sampleRate = 22050;
            float duration = Mathf.Clamp(length * charDelay, 0.4f, 3f);
            int samples = (int)(sampleRate * duration);
            float[] data = new float[samples];
            for (int i = 0; i < samples; i++)
            {
                float t = (float)i / sampleRate;
                float env = Mathf.Sin(Mathf.PI * i / samples);
                data[i] = env * 0.18f * (Mathf.Sin(2f * Mathf.PI * 55f * voicePitch * t)
                    + 0.4f * Mathf.Sin(2f * Mathf.PI * 110f * voicePitch * t));
            }
            AudioClip clip = AudioClip.Create("NeonVoice", samples, 1, sampleRate, false);
            clip.SetData(data, 0);
            audioSource.clip = clip;
            audioSource.Play();
        }
    }
}
