// Last Neon — LoadingScreen: async scene loading with percent progress
// and rotating Meta Universum lore tips.
using System.Collections;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

namespace LastNeon.UI
{
    public class LoadingScreen : MonoBehaviour
    {
        [Header("UI")]
        public Slider progressBar;
        public Text progressText;
        public Text tipText;
        public Text regionText;

        [Header("Flow")]
        public string targetScene = "Game";
        public float tipIntervalSeconds = 3.5f;
        public float minDisplaySeconds = 1.2f;

        private static readonly string[] LoreTips =
        {
            "NEON jest bogiem Meta Universum. Zapisuje każdy twój czyn — dobre i złe.",
            "Bielsko-Biała i Wrocław są bezpieczne: pola QPY chronią je przed trzęsieniami ziemi.",
            "Kraków, Warszawa, Gdańsk, Katowice i Rzeszów są sejsmiczne. Buduj tam wzmocnienia.",
            "Neonowe wilki polują w stadach. Nocą i podczas burzy są odważniejsze.",
            "Czysty gracz dostanie pomoc, leczenie i lepsze ceny. Winny — strach i nagrodę za głowę.",
            "Plotka niesie się szybciej niż prawda. NEON zna prawdę, ludzie tylko reputację.",
            "Świetliki runiczne leczą manę, ale chowają się w deszczu.",
            "Kruki runiczne alarmują wilki. Jeśli krąży nad tobą kruk, uciekaj albo walcz.",
            "Rdzawe golemy zimą poruszają się wolniej. Wykorzystaj to.",
            "Q-BRAIN widzi czas jak mapę: symuluje przyszłość pięć pokoleń w przód.",
            "Ratowanie ludzi z ruin to czysty czyn. Grabież ruin — winny.",
            "Odkupienie istnieje: pomagaj, a reputacja powoli się odbuduje."
        };

        private int _tipIndex;
        private float _tipTimer;

        private void Awake()
        {
            Branding.ApplyMonochrome(transform); // transparent monochrome UI
            _tipIndex = Random.Range(0, LoreTips.Length);
            ShowTip();
            if (regionText != null)
                regionText.text = "Ładowanie regionu: " + PlayerPrefs.GetString("LN_Region", "BielskoBiala");
        }

        private void Start()
        {
            StartCoroutine(LoadAsync());
        }

        private void Update()
        {
            _tipTimer -= Time.deltaTime;
            if (_tipTimer <= 0f)
            {
                _tipTimer = tipIntervalSeconds;
                _tipIndex = (_tipIndex + 1) % LoreTips.Length;
                ShowTip();
            }
        }

        private void ShowTip()
        {
            if (tipText != null) tipText.text = "Wskazówka: " + LoreTips[_tipIndex];
        }

        private IEnumerator LoadAsync()
        {
            float startTime = Time.time;
            AsyncOperation op = SceneManager.LoadSceneAsync(targetScene);
            if (op == null)
            {
                if (progressText != null) progressText.text = "Błąd: nie znaleziono sceny " + targetScene;
                yield break;
            }
            op.allowSceneActivation = false;

            while (!op.isDone)
            {
                // Unity reports 0..0.9 while loading; map to 0..1.
                float pct = Mathf.Clamp01(op.progress / 0.9f);
                if (progressBar != null) progressBar.value = pct;
                if (progressText != null) progressText.text = $"Ładowanie... {pct:P0}";

                bool ready = op.progress >= 0.9f;
                bool minTimePassed = Time.time - startTime >= minDisplaySeconds;
                if (ready && minTimePassed)
                {
                    if (progressBar != null) progressBar.value = 1f;
                    if (progressText != null) progressText.text = "Gotowe!";
                    yield return new WaitForSeconds(0.3f);
                    op.allowSceneActivation = true;
                }
                yield return null;
            }
        }

        /// <summary>Convenience entry point used by other screens.</summary>
        public static void LoadGame(string scene = "Game")
        {
            PlayerPrefs.SetString("LN_LoadingTarget", scene);
            SceneManager.LoadScene("Loading");
        }
    }
}
