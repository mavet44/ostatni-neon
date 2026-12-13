// Last Neon — TitleScreen: LAST NEON title, file verification %, then login.
// Branding (Branding.cs) — art direction: futuristic brutalism, grim and
// monumental. Layout: the heavy monolith (thick dark ring cut by a neon
// "N" slit) looms centred above the LAST NEON wordmark in heavy,
// wide-tracked capitals; menu entries sit low and sparse on black.
// Monochrome, transparent UI (white/black/greys only); the slit glows
// white. World graphics stay coloured and elemental.
using System.Collections;
using System.IO;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

namespace LastNeon.UI
{
    public class TitleScreen : MonoBehaviour
    {
        [Header("UI")]
        public Text logoMarkText;   // neon slit "N" cut through the monolith
        public Image logoRingImage; // heavy monolith ring graphic (dark stone)
        public Text titleText;
        public Text subtitleText;
        public Text verifyText;
        public Slider verifyBar;
        public Button playButton;
        public Button settingsButton;
        public Text versionText;

        [Header("Flow")]
        public string loginScene = "Login";
        public string settingsScene = "Settings";
        public string gameVersion = "0.1.0 BETA";

        private bool _verified;

        private void Awake()
        {
            // Ukryte logowanie admina: dlugie przytrzymanie logo (gracz go nie widzi).
            GameObject logoTarget = logoRingImage != null ? logoRingImage.gameObject
                : (logoMarkText != null ? logoMarkText.gameObject : gameObject);
            if (logoTarget.GetComponent<HiddenAdminLogin>() == null)
            {
                HiddenAdminLogin hidden = logoTarget.AddComponent<HiddenAdminLogin>();
                hidden.holdSeconds = 2f;
            }
            // Glos NEON-a na ekranie tytulowym (publiczne komunikaty boga swiata).
            if (GetComponent<LastNeon.NEON.NeonVoice>() == null)
                gameObject.AddComponent<LastNeon.NEON.NeonVoice>();
            if (logoMarkText != null) { logoMarkText.text = Branding.LogoMarkText; logoMarkText.fontStyle = FontStyle.Bold; }
            if (logoRingImage != null) logoRingImage.color = Branding.MonolithEdge;
            if (titleText != null) { titleText.text = Branding.GameLogoText; titleText.fontStyle = FontStyle.Bold; }
            Branding.ApplyMonochrome(transform);
            if (subtitleText != null) subtitleText.text = "Meta Universum";
            if (versionText != null) versionText.text = "Wersja " + gameVersion + " • Amazing Legacy";
            if (playButton != null)
            {
                playButton.interactable = false;
                playButton.onClick.AddListener(() => SceneManager.LoadScene(loginScene));
            }
            if (settingsButton != null)
                settingsButton.onClick.AddListener(() => SceneManager.LoadScene(settingsScene));
        }

        private void Start()
        {
            StartCoroutine(VerifyFiles());
        }

        /// <summary>Verifies required data files exist; reports progress %.</summary>
        private IEnumerator VerifyFiles()
        {
            string[] required =
            {
                "neon_core_config.json",
                "world_regions.json",
                "quests.json",
                "crafting.json",
                "localization_pl.json"
            };
            string basePath = Application.streamingAssetsPath;
            int ok = 0;
            for (int i = 0; i < required.Length; i++)
            {
                string path = Path.Combine(basePath, required[i]);
                bool exists = File.Exists(path);
                if (exists) ok++;
                else Debug.LogWarning("[Title] Missing file: " + required[i] + " (using built-in defaults)");
                float pct = (i + 1) / (float)required.Length;
                if (verifyBar != null) verifyBar.value = pct;
                if (verifyText != null)
                    verifyText.text = $"Weryfikacja plików: {pct:P0} ({required[i]})";
                yield return new WaitForSeconds(0.15f);
            }

            // Scene sanity: the game scene must be in build settings.
            bool gameSceneOk = SceneUtility.GetBuildIndexByScenePath("Assets/Scenes/Game.unity") >= 0;
            if (verifyText != null)
                verifyText.text = gameSceneOk
                    ? $"Weryfikacja zakończona: {ok}/{required.Length} plików OK. Gotowy do gry."
                    : $"Weryfikacja: {ok}/{required.Length} plików OK (tryb deweloperski).";
            _verified = true;
            if (playButton != null) playButton.interactable = true;
        }

        public bool IsVerified => _verified;
    }
}
