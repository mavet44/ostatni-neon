// Last Neon — TutorialDirector: tutorial uczący przez grę (autorski szlif).
// Zamiast ścian tekstu: krótkie podpowiedzi pojawiają się, gdy gracz
// wykonuje akcje po raz pierwszy (ruch, kamera, zbieranie, destrukcja,
// budowanie, pochówek, noc). Tutorial można pominąć; admin go nie widzi.
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.Core;

namespace LastNeon.UI
{
    public class TutorialDirector : MonoBehaviour
    {
        [Header("UI podpowiedzi (monochromatyczne)")]
        public Text hintText;
        public CanvasGroup hintGroup;
        public float showSeconds = 6f;

        private readonly HashSet<string> _done = new HashSet<string>();
        private float _hideAt = -1f;
        private Vector3 _startPos;
        private bool _hasStartPos;

        private static readonly Dictionary<string, string> Hints = new Dictionary<string, string>
        {
            { "move", "Poruszaj się: WASD lub joystick. Świat jest duży — 5 godzin dookoła." },
            { "camera", "Przycisk C: kamera pierwsza osoba → trzecia → izometryczna." },
            { "gather", "Zbieraj zasoby z drzew, skał i ruin. Destrukcja daje zasoby, ale nie XP." },
            { "build", "Zbuduj schronienie: fundament, ściany, ognisko. W regionach sejsmicznych dodaj wzmocnienia." },
            { "corpse", "Ciało rozkłada się 30 min–3 h. Przeszukaj je albo pochowaj — pochówek to czyn czysty." },
            { "night", "Noc: wilki są odważniejsze, runy świecą mocniej. Ognisko odstrasza stworzenia." },
            { "seismic", "Region sejsmiczny: NEON zapowiada wstrząsy. Domy naprawiasz taniej, niż budujesz od nowa." },
            { "npc", "NPC oceniają cię po czynach i plotce. Czystość otwiera drzwi, wina przyciąga łowców nagród." },
            { "neon", "NEON jest bogiem tego świata. Słuchaj jego głosu — zapowiada wydarzenia i ocenia czyny." }
        };

        private void Start()
        {
            if (AdminAccess.IsAdminSession) { enabled = false; return; }
            LoadDone();
            if (hintGroup != null) hintGroup.alpha = 0f;
            ShowHint("move");
        }

        private void Update()
        {
            if (_hideAt > 0f && Time.time >= _hideAt)
            {
                _hideAt = -1f;
                if (hintGroup != null) hintGroup.alpha = 0f;
            }
            if (Input.GetKeyDown(KeyCode.C)) ShowHint("camera");
            GameObject player = GameObject.FindGameObjectWithTag("Player");
            if (player != null)
            {
                if (!_hasStartPos) { _startPos = player.transform.position; _hasStartPos = true; }
                else if (Vector3.Distance(player.transform.position, _startPos) > 30f) ShowHint("gather");
                int hour = System.DateTime.Now.Hour;
                if (hour >= 21 || hour < 5) ShowHint("night");
            }
        }

        public void ShowHint(string id)
        {
            if (_done.Contains(id)) return;
            string text;
            if (!Hints.TryGetValue(id, out text)) return;
            _done.Add(id);
            SaveDone();
            if (hintText != null) hintText.text = text;
            if (hintGroup != null) hintGroup.alpha = 1f;
            _hideAt = Time.time + showSeconds;
        }

        // Zdarzenia z systemów gry (wywoływane przy pierwszej akcji gracza).
        public void OnFirstBuild() { ShowHint("build"); }
        public void OnFirstCorpseSeen() { ShowHint("corpse"); }
        public void OnEnterSeismicRegion() { ShowHint("seismic"); }
        public void OnFirstNpcTalk() { ShowHint("npc"); }
        public void OnFirstNeonVoice() { ShowHint("neon"); }

        public void SkipTutorial()
        {
            foreach (string id in Hints.Keys) _done.Add(id);
            SaveDone();
            if (hintGroup != null) hintGroup.alpha = 0f;
        }

        private void SaveDone()
        {
            PlayerPrefs.SetString("LN_TutorialDone", string.Join(",", _done));
            PlayerPrefs.Save();
        }

        private void LoadDone()
        {
            string raw = PlayerPrefs.GetString("LN_TutorialDone", "");
            if (string.IsNullOrEmpty(raw)) return;
            string[] parts = raw.Split(',');
            for (int i = 0; i < parts.Length; i++)
                if (!string.IsNullOrEmpty(parts[i])) _done.Add(parts[i]);
        }
    }
}
