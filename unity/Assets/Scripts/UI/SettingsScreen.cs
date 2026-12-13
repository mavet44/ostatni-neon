// Last Neon — SettingsScreen: settings with categories, sliders/toggles,
// graphics quality Low/Medium/High/Ultra, 30 FPS target, landscape
// full-screen, saved to PlayerPrefs. Branding: transparent monochrome UI
// (white/black/greys, semi-transparent panels) per Branding.cs.
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

namespace LastNeon.UI
{
    public enum GraphicsQualityPreset { Low, Medium, High, Ultra }

    public class SettingsScreen : MonoBehaviour
    {
        [Header("Category tabs")]
        public Button[] categoryButtons;          // Grafika / Dźwięk / Sterowanie / Gra
        public GameObject[] categoryPanels;
        public string[] categoryNames = { "Grafika", "Dźwięk", "Sterowanie", "Gra" };

        [Header("Graphics")]
        public Dropdown qualityDropdown;
        public Slider renderScaleSlider;
        public Toggle shadowsToggle;
        public Toggle fogToggle;
        public Toggle particlesToggle;
        public Toggle reflectionsToggle;
        public Slider fpsSlider;
        public Text fpsValueText;

        [Header("Audio")]
        public Slider masterVolumeSlider;
        public Slider musicVolumeSlider;
        public Slider sfxVolumeSlider;

        [Header("Controls")]
        public Slider sensitivitySlider;
        public Toggle invertYToggle;
        public Toggle vibrationToggle;

        [Header("Gameplay")]
        public Toggle cloudSaveToggle;
        public Toggle autoQualityToggle;
        public Toggle minimapRotateToggle;

        [Header("Flow")]
        public Button backButton;
        public Button saveButton;
        public string backScene = "Title";
        public Text statusText;

        public const int TargetFps = 30;

        private void Awake()
        {
            if (categoryButtons != null)
            {
                for (int i = 0; i < categoryButtons.Length; i++)
                {
                    int idx = i;
                    if (categoryButtons[i] != null)
                        categoryButtons[i].onClick.AddListener(() => ShowCategory(idx));
                }
            }
            if (qualityDropdown != null)
            {
                qualityDropdown.ClearOptions();
                qualityDropdown.AddOptions(new System.Collections.Generic.List<string> { "Low", "Medium", "High", "Ultra" });
                qualityDropdown.onValueChanged.AddListener(v => ApplyQuality((GraphicsQualityPreset)v));
            }
            if (fpsSlider != null)
            {
                fpsSlider.minValue = 15f;
                fpsSlider.maxValue = 60f;
                fpsSlider.onValueChanged.AddListener(v =>
                {
                    if (fpsValueText != null) fpsValueText.text = Mathf.RoundToInt(v) + " FPS";
                });
            }
            if (backButton != null) backButton.onClick.AddListener(() => { Save(); SceneManager.LoadScene(backScene); });
            if (saveButton != null) saveButton.onClick.AddListener(Save);

            Load();
            ShowCategory(0);
            Branding.ApplyMonochrome(transform);
        }

        public void ShowCategory(int index)
        {
            if (categoryPanels == null) return;
            for (int i = 0; i < categoryPanels.Length; i++)
                if (categoryPanels[i] != null) categoryPanels[i].SetActive(i == index);
        }

        /// <summary>Applies a quality preset: render scale, shadows, fog, particles, reflections.</summary>
        public void ApplyQuality(GraphicsQualityPreset preset)
        {
            float scale = preset switch
            {
                GraphicsQualityPreset.Low => 0.6f,
                GraphicsQualityPreset.Medium => 0.8f,
                GraphicsQualityPreset.High => 1f,
                _ => 1.15f
            };
            bool shadows = preset >= GraphicsQualityPreset.Medium;
            bool particles = preset >= GraphicsQualityPreset.Medium;
            bool reflections = preset >= GraphicsQualityPreset.High;

            if (renderScaleSlider != null) renderScaleSlider.value = scale;
            if (shadowsToggle != null) shadowsToggle.isOn = shadows;
            if (particlesToggle != null) particlesToggle.isOn = particles;
            if (reflectionsToggle != null) reflectionsToggle.isOn = reflections;
            if (fogToggle != null) fogToggle.isOn = true;

            QualitySettings.SetQualityLevel(Mathf.Clamp((int)preset, 0, QualitySettings.names.Length - 1), true);
            QualitySettings.shadows = shadows ? ShadowQuality.All : ShadowQuality.Disable;
            RenderSettings.fog = true;

            // URP render scale via reflection-safe approach: QualitySettings resolution scaling.
            QualitySettings.resolutionScalingFixedDPIFactor = scale;

            PlayerPrefs.SetInt("LN_Quality", (int)preset);
        }

        public void Save()
        {
            PlayerPrefs.SetInt("LN_Quality", qualityDropdown != null ? qualityDropdown.value : 1);
            PlayerPrefs.SetFloat("LN_RenderScale", renderScaleSlider != null ? renderScaleSlider.value : 0.8f);
            PlayerPrefs.SetInt("LN_Shadows", shadowsToggle != null && shadowsToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_Fog", fogToggle != null && fogToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_Particles", particlesToggle != null && particlesToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_Reflections", reflectionsToggle != null && reflectionsToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_TargetFps", fpsSlider != null ? Mathf.RoundToInt(fpsSlider.value) : TargetFps);
            PlayerPrefs.SetFloat("LN_MasterVolume", masterVolumeSlider != null ? masterVolumeSlider.value : 1f);
            PlayerPrefs.SetFloat("LN_MusicVolume", musicVolumeSlider != null ? musicVolumeSlider.value : 0.8f);
            PlayerPrefs.SetFloat("LN_SfxVolume", sfxVolumeSlider != null ? sfxVolumeSlider.value : 1f);
            PlayerPrefs.SetFloat("LN_Sensitivity", sensitivitySlider != null ? sensitivitySlider.value : 1f);
            PlayerPrefs.SetInt("LN_InvertY", invertYToggle != null && invertYToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_Vibration", vibrationToggle != null && vibrationToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_CloudSave", cloudSaveToggle != null && cloudSaveToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_AutoQuality", autoQualityToggle != null && autoQualityToggle.isOn ? 1 : 0);
            PlayerPrefs.SetInt("LN_MinimapRotate", minimapRotateToggle != null && minimapRotateToggle.isOn ? 1 : 0);
            PlayerPrefs.Save();
            ApplyRuntime();
            if (statusText != null) statusText.text = "Ustawienia zapisane.";
        }

        public void Load()
        {
            if (qualityDropdown != null) qualityDropdown.value = PlayerPrefs.GetInt("LN_Quality", 1);
            if (renderScaleSlider != null) renderScaleSlider.value = PlayerPrefs.GetFloat("LN_RenderScale", 0.8f);
            if (shadowsToggle != null) shadowsToggle.isOn = PlayerPrefs.GetInt("LN_Shadows", 1) == 1;
            if (fogToggle != null) fogToggle.isOn = PlayerPrefs.GetInt("LN_Fog", 1) == 1;
            if (particlesToggle != null) particlesToggle.isOn = PlayerPrefs.GetInt("LN_Particles", 1) == 1;
            if (reflectionsToggle != null) reflectionsToggle.isOn = PlayerPrefs.GetInt("LN_Reflections", 0) == 1;
            if (fpsSlider != null) fpsSlider.value = PlayerPrefs.GetInt("LN_TargetFps", TargetFps);
            if (fpsValueText != null) fpsValueText.text = PlayerPrefs.GetInt("LN_TargetFps", TargetFps) + " FPS";
            if (masterVolumeSlider != null) masterVolumeSlider.value = PlayerPrefs.GetFloat("LN_MasterVolume", 1f);
            if (musicVolumeSlider != null) musicVolumeSlider.value = PlayerPrefs.GetFloat("LN_MusicVolume", 0.8f);
            if (sfxVolumeSlider != null) sfxVolumeSlider.value = PlayerPrefs.GetFloat("LN_SfxVolume", 1f);
            if (sensitivitySlider != null) sensitivitySlider.value = PlayerPrefs.GetFloat("LN_Sensitivity", 1f);
            if (invertYToggle != null) invertYToggle.isOn = PlayerPrefs.GetInt("LN_InvertY", 0) == 1;
            if (vibrationToggle != null) vibrationToggle.isOn = PlayerPrefs.GetInt("LN_Vibration", 1) == 1;
            if (cloudSaveToggle != null) cloudSaveToggle.isOn = PlayerPrefs.GetInt("LN_CloudSave", 1) == 1;
            if (autoQualityToggle != null) autoQualityToggle.isOn = PlayerPrefs.GetInt("LN_AutoQuality", 1) == 1;
            if (minimapRotateToggle != null) minimapRotateToggle.isOn = PlayerPrefs.GetInt("LN_MinimapRotate", 1) == 1;
            ApplyRuntime();
        }

        /// <summary>Applies saved settings that affect the running game.</summary>
        public static void ApplyRuntime()
        {
            Application.targetFrameRate = PlayerPrefs.GetInt("LN_TargetFps", TargetFps);
            QualitySettings.vSyncCount = 0; // targetFrameRate governs pacing on mobile
            AudioListener.volume = PlayerPrefs.GetFloat("LN_MasterVolume", 1f);
            // Landscape-only, full screen (mobile).
            Screen.orientation = ScreenOrientation.LandscapeLeft;
            Screen.fullScreen = true;
            Screen.sleepTimeout = SleepTimeout.NeverSleep;
        }
    }
}
