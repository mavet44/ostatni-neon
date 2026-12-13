// Last Neon - QualityManager.cs
// Jakosc Low/Medium/High/Ultra (URP): render scale, cienie, MSAA, czasteczki, rozmiar tekstur.
// Cel: stabilne 30 FPS (Application.targetFrameRate = 30). Auto-adaptacja:
// FPS < 30 przez 3 s -> obniz poziom; FPS > 55 przez 3 s -> podnies poziom.
using System;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

namespace LastNeon.Graphics
{
    public enum GraphicsQuality
    {
        Low = 0,
        Medium = 1,
        High = 2,
        Ultra = 3
    }

    public class QualityManager : MonoBehaviour
    {
        public static QualityManager Instance { get; private set; }

        [Header("Jakosc")]
        public GraphicsQuality startQuality = GraphicsQuality.High;
        public bool autoAdapt = true;
        public int targetFps = 30;

        [Header("Auto-adaptacja")]
        public float lowFpsThreshold = 30f;
        public float highFpsThreshold = 55f;
        public float adaptWindowSeconds = 3f;
        public float adaptCooldownSeconds = 5f;

        public GraphicsQuality CurrentQuality { get; private set; }
        public float CurrentFps { get; private set; }
        public event Action<GraphicsQuality> OnQualityChanged;

        private float _fpsAccumulator;
        private int _fpsFrames;
        private float _lowTimer;
        private float _highTimer;
        private float _cooldownTimer;

        private void Awake()
        {
            if (Instance != null && Instance != this)
            {
                Destroy(gameObject);
                return;
            }
            Instance = this;
            Application.targetFrameRate = targetFps;
            QualitySettings.vSyncCount = 0;
            ApplyQuality(startQuality);
        }

        private void OnDestroy()
        {
            if (Instance == this) Instance = null;
        }

        private void Update()
        {
            // Sredni FPS z ostatniej sekundy (stabilny odczyt do auto-adaptacji).
            _fpsAccumulator += 1f / Mathf.Max(Time.unscaledDeltaTime, 0.0001f);
            _fpsFrames++;
            if (_fpsFrames >= 30)
            {
                CurrentFps = _fpsAccumulator / _fpsFrames;
                _fpsAccumulator = 0f;
                _fpsFrames = 0;
            }

            if (!autoAdapt) return;
            if (_cooldownTimer > 0f)
            {
                _cooldownTimer -= Time.unscaledDeltaTime;
                return;
            }

            if (CurrentFps > 0f && CurrentFps < lowFpsThreshold)
            {
                _lowTimer += Time.unscaledDeltaTime;
                _highTimer = 0f;
                if (_lowTimer >= adaptWindowSeconds)
                {
                    _lowTimer = 0f;
                    StepDown();
                }
            }
            else if (CurrentFps > highFpsThreshold)
            {
                _highTimer += Time.unscaledDeltaTime;
                _lowTimer = 0f;
                if (_highTimer >= adaptWindowSeconds)
                {
                    _highTimer = 0f;
                    StepUp();
                }
            }
            else
            {
                _lowTimer = 0f;
                _highTimer = 0f;
            }
        }

        public void StepDown()
        {
            if (CurrentQuality > GraphicsQuality.Low)
            {
                ApplyQuality((GraphicsQuality)((int)CurrentQuality - 1));
                _cooldownTimer = adaptCooldownSeconds;
            }
        }

        public void StepUp()
        {
            if (CurrentQuality < GraphicsQuality.Ultra)
            {
                ApplyQuality((GraphicsQuality)((int)CurrentQuality + 1));
                _cooldownTimer = adaptCooldownSeconds;
            }
        }

        public void ApplyQuality(GraphicsQuality quality)
        {
            CurrentQuality = quality;
            Application.targetFrameRate = targetFps;

            float renderScale;
            float shadowDistance;
            int shadowResolution;
            int msaa;
            float particleMultiplier;
            float vegetationMultiplier;
            float vegetationRadius;

            switch (quality)
            {
                case GraphicsQuality.Low:
                    renderScale = 0.7f; shadowDistance = 45f; shadowResolution = 512;
                    msaa = 1; particleMultiplier = 0.4f; vegetationMultiplier = 0.45f; vegetationRadius = 120f;
                    break;
                case GraphicsQuality.Medium:
                    renderScale = 0.85f; shadowDistance = 70f; shadowResolution = 1024;
                    msaa = 2; particleMultiplier = 0.7f; vegetationMultiplier = 0.75f; vegetationRadius = 170f;
                    break;
                case GraphicsQuality.High:
                    renderScale = 1.0f; shadowDistance = 110f; shadowResolution = 2048;
                    msaa = 4; particleMultiplier = 1f; vegetationMultiplier = 1f; vegetationRadius = 220f;
                    break;
                case GraphicsQuality.Ultra:
                default:
                    renderScale = 1.15f; shadowDistance = 160f; shadowResolution = 4096;
                    msaa = 8; particleMultiplier = 1.4f; vegetationMultiplier = 1.3f; vegetationRadius = 300f;
                    break;
            }

            var urp = GraphicsSettings.currentRenderPipeline as UniversalRenderPipelineAsset;
            if (urp != null)
            {
                urp.renderScale = renderScale;
                urp.shadowDistance = shadowDistance;
                urp.mainLightShadowmapResolution = shadowResolution;
                urp.msaaSampleCount = msaa;
                urp.supportsHDR = true;
            }

            QualitySettings.antiAliasing = msaa;
            QualitySettings.shadowDistance = shadowDistance;
            QualitySettings.shadowResolution = quality == GraphicsQuality.Low ? ShadowResolution.Low
                : quality == GraphicsQuality.Medium ? ShadowResolution.Medium
                : quality == GraphicsQuality.High ? ShadowResolution.High : ShadowResolution.VeryHigh;
            QualitySettings.anisotropicFiltering = quality == GraphicsQuality.Low
                ? AnisotropicFiltering.Disable : AnisotropicFiltering.ForceEnable;

            // Tekstury + materialy (przebudowa cache przy zmianie rozmiaru).
            MaterialLibrary.SetQuality(quality);
            ParticleEffects.CountMultiplier = particleMultiplier;

            VegetationSystem vegetation = FindObjectOfType<VegetationSystem>();
            if (vegetation != null)
            {
                vegetation.densityMultiplier = vegetationMultiplier;
                vegetation.drawRadius = vegetationRadius;
                vegetation.RebuildAround(vegetation.transform.position);
            }

            if (OnQualityChanged != null) OnQualityChanged(quality);
        }

        public static int TextureSizeFor(GraphicsQuality quality)
        {
            return TextureGenerator.SizeForQuality(quality);
        }
    }
}
