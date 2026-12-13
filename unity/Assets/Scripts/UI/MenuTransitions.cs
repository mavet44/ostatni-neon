// Last Neon — MenuTransitions: dopracowane menu i przejścia (autorski szlif).
// Płynne przejścia między ekranami (fade + delikatny ruch monolitu),
// przyciski reagują skalą, tło menu oddycha mgłą i neonową szczeliną.
using System.Collections;
using UnityEngine;
using UnityEngine.UI;
using UnityEngine.SceneManagement;

namespace LastNeon.UI
{
    public class MenuTransitions : MonoBehaviour
    {
        [Header("Przejścia")]
        public CanvasGroup fadeGroup;
        public float fadeSeconds = 0.45f;

        [Header("Tło menu")]
        public RectTransform monolithRoot;
        public Text slitText;
        public Image fogImage;

        private bool _transitioning;

        private void Start()
        {
            if (fadeGroup != null) StartCoroutine(Fade(1f, 0f));
            // Przyciski: delikatna reakcja skali na naciśnięcie.
            Button[] buttons = GetComponentsInChildren<Button>(true);
            for (int i = 0; i < buttons.Length; i++)
            {
                Button b = buttons[i];
                b.onClick.AddListener(() => StartCoroutine(PressPulse(b.transform)));
            }
        }

        private void Update()
        {
            // Monolit oddycha powoli; szczelina pulsuje jak neon/ogień/woda.
            if (monolithRoot != null)
            {
                float s = 1f + Mathf.Sin(Time.time * 0.5f) * 0.006f;
                monolithRoot.localScale = new Vector3(s, s, 1f);
            }
            if (slitText != null)
            {
                float pulse = 0.85f + Mathf.Sin(Time.time * 2.1f) * 0.10f + Mathf.Sin(Time.time * 7.3f) * 0.05f;
                slitText.color = Branding.Gray(Mathf.Clamp01(pulse));
            }
            if (fogImage != null)
            {
                Color c = fogImage.color;
                c.a = 0.10f + Mathf.Sin(Time.time * 0.23f) * 0.04f;
                fogImage.color = c;
            }
        }

        public void GoToScene(string sceneName)
        {
            if (_transitioning) return;
            StartCoroutine(TransitionTo(sceneName));
        }

        private IEnumerator TransitionTo(string sceneName)
        {
            _transitioning = true;
            if (fadeGroup != null) yield return Fade(0f, 1f);
            SceneManager.LoadScene(sceneName);
        }

        private IEnumerator Fade(float from, float to)
        {
            if (fadeGroup == null) yield break;
            float t = 0f;
            while (t < fadeSeconds)
            {
                t += Time.deltaTime;
                fadeGroup.alpha = Mathf.Lerp(from, to, Mathf.Clamp01(t / fadeSeconds));
                yield return null;
            }
            fadeGroup.alpha = to;
        }

        private IEnumerator PressPulse(Transform target)
        {
            if (target == null) yield break;
            Vector3 baseScale = target.localScale;
            target.localScale = baseScale * 0.96f;
            yield return new WaitForSeconds(0.08f);
            target.localScale = baseScale;
        }
    }
}
