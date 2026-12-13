// Last Neon — SplashScreen: ONLY the Amazing Legacy logo + "BETA".
// Branding (see Branding.cs / BRANDING.md) — art direction: futuristic
// brutalism, grim and monumental. The logo is a heavy geometric monolith:
// a thick dark ring cut by a glowing neon slit in the shape of "N".
// Layout: the monolith sits dead-centre on black, massive and still;
// "AMAZING LEGACY" in heavy wide-tracked capitals beneath it, "BETA" small
// and dim below. No creator credits text. Monochrome UI; the slit glows
// white (the 3D world itself stays coloured).
using System.Collections;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

namespace LastNeon.UI
{
    public class SplashScreen : MonoBehaviour
    {
        [Header("UI")]
        public CanvasGroup canvasGroup;
        public Text studioText;
        public Text logoMarkText;   // neon slit "N" cut through the monolith
        public Text betaText;
        public Image logoImage;     // heavy monolith ring graphic (dark stone)
        public RectTransform monolithRoot; // centred monolith block (settles in)

        [Header("Faza 2: logo gry LAST NEON")]
        public CanvasGroup gameLogoGroup;   // logo gry (futurystyczno-brutalistyczne, posępne)
        public Text gameLogoText;           // LAST NEON
        public Text gameMarkText;           // neonowa szczelina N (neon/ogień/woda w znaku)
        public RectTransform gameMonolithRoot;
        public float gameLogoHoldSeconds = 2.4f;

        [Header("Flow")]
        public string nextScene = "MainMenu";
        public float fadeInSeconds = 1f;
        public float holdSeconds = 2.2f;
        public float fadeOutSeconds = 0.8f;
        public bool allowSkip = true;

        private bool _skipped;

        private void Awake()
        {
            // Splash shows ONLY the studio logo and BETA — no creator text.
            if (studioText != null) { studioText.text = Branding.StudioLogoText; studioText.color = Branding.TextPrimary; studioText.fontStyle = FontStyle.Bold; }
            if (logoMarkText != null) { logoMarkText.text = Branding.LogoMarkText; logoMarkText.color = Branding.NeonSlit; logoMarkText.fontStyle = FontStyle.Bold; }
            if (betaText != null) { betaText.text = Branding.BetaText; betaText.color = Branding.TextMuted; }
            if (logoImage != null) logoImage.color = Branding.MonolithEdge; // dark stone ring, lit edge
            if (canvasGroup == null) canvasGroup = GetComponent<CanvasGroup>();
        }

        private void Start()
        {
            StartCoroutine(RunSplash());
        }

        private void Update()
        {
            if (allowSkip && (Input.anyKeyDown || Input.GetMouseButtonDown(0) || Input.touchCount > 0))
                _skipped = true;
        }

        private IEnumerator RunSplash()
        {
            // Sekwencja startu: logo studia Amazing Legacy (BETA) -> logo gry
            // LAST NEON -> ekran tytułowy/logowanie. Oba loga w nowym
            // futurystyczno-brutalistycznym, posępnym stylu (neon, ogień, woda),
            // bez nawiązań do innych gier i bez tekstu o twórcach.
            if (gameLogoGroup != null) gameLogoGroup.alpha = 0f;
            if (gameLogoText != null) { gameLogoText.text = Branding.GameLogoText; gameLogoText.fontStyle = FontStyle.Bold; }
            if (gameMarkText != null) { gameMarkText.text = Branding.LogoMarkText; gameMarkText.fontStyle = FontStyle.Bold; }

            // Faza 1: Amazing Legacy + BETA.
            if (canvasGroup != null)
            {
                canvasGroup.alpha = 0f;
                yield return FadeGroup(canvasGroup, 0f, 1f, fadeInSeconds);
            }
            float t = 0f;
            while (t < holdSeconds && !_skipped)
            {
                t += Time.deltaTime;
                // The monolith settles: a slow, heavy scale-in, then stillness.
                // The neon slit breathes faintly; the stone does not move.
                if (monolithRoot != null)
                {
                    float settle = Mathf.Clamp01(t / 1.4f);
                    float scale = Mathf.Lerp(1.06f, 1f, settle * settle);
                    monolithRoot.localScale = new Vector3(scale, scale, 1f);
                }
                if (logoMarkText != null)
                {
                    float pulse = 0.88f + Mathf.Sin(Time.time * 1.6f) * 0.12f;
                    logoMarkText.color = Branding.Gray(pulse);
                }
                yield return null;
            }
            if (canvasGroup != null)
                yield return FadeGroup(canvasGroup, canvasGroup.alpha, 0f, fadeOutSeconds);

            // Faza 2: logo gry LAST NEON — monolit ze szczeliną neon/ogień/woda.
            if (gameLogoGroup != null && !_skipped)
            {
                yield return FadeGroup(gameLogoGroup, 0f, 1f, fadeInSeconds);
                float t2 = 0f;
                while (t2 < gameLogoHoldSeconds && !_skipped)
                {
                    t2 += Time.deltaTime;
                    if (gameMonolithRoot != null)
                    {
                        float settle = Mathf.Clamp01(t2 / 1.6f);
                        float scale = Mathf.Lerp(1.08f, 1f, settle * settle);
                        gameMonolithRoot.localScale = new Vector3(scale, scale, 1f);
                    }
                    if (gameMarkText != null)
                    {
                        // Żywioły znaku: neon pulsuje, ogień migocze, woda faluje.
                        float pulse = 0.82f + Mathf.Sin(Time.time * 2.1f) * 0.10f + Mathf.Sin(Time.time * 7.3f) * 0.05f;
                        gameMarkText.color = Branding.Gray(Mathf.Clamp01(pulse));
                    }
                    yield return null;
                }
                yield return FadeGroup(gameLogoGroup, gameLogoGroup.alpha, 0f, fadeOutSeconds);
            }
            SceneManager.LoadScene(nextScene);
        }

        private IEnumerator FadeGroup(CanvasGroup group, float from, float to, float seconds)
        {
            if (group == null) yield break;
            float t = 0f;
            while (t < seconds && !_skipped)
            {
                t += Time.deltaTime;
                group.alpha = Mathf.Lerp(from, to, Mathf.Clamp01(t / seconds));
                yield return null;
            }
            group.alpha = to;
        }

        private IEnumerator Fade(float from, float to, float seconds)
        {
            float t = 0f;
            while (t < seconds && !_skipped)
            {
                t += Time.deltaTime;
                canvasGroup.alpha = Mathf.Lerp(from, to, Mathf.Clamp01(t / seconds));
                yield return null;
            }
            canvasGroup.alpha = to;
        }
    }
}
