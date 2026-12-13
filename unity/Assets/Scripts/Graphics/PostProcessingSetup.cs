// Last Neon - PostProcessingSetup.cs
// URP Volume w kodzie: Bloom (neon glow), Tonemapping ACES, Vignette, FilmGrain,
// ColorAdjustments, DepthOfField (opcjonalnie). Profile per pora doby / pogoda.
// Kierunek artystyczny: futurystyczny brutalizm, posepny klimat - mroczny profil
// (mgla, ciemne niebo, niskie swiatlo otoczenia, kontrast neonow), zywioły neon/ogien/woda.
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.Graphics
{
    public enum AtmosphereProfile
    {
        Day = 0,
        Night = 1,
        Rain = 2,
        Snow = 3,
        NeonStorm = 4,
        DarkBrutalist = 5 // mroczny profil bazowy gry: mgla, ciemne niebo, silny kontrast neonow
    }

    public class PostProcessingSetup : MonoBehaviour
    {
        [Header("Profil startowy")]
        public AtmosphereProfile startProfile = AtmosphereProfile.DarkBrutalist;
        public bool followWeatherAndTime = true;
        public bool enableDepthOfField = false;

        [Header("Mgla i otoczenie (mroczny klimat)")]
        public Color darkFogColor = new Color(0.05f, 0.06f, 0.09f);
        public float darkFogDensity = 0.012f;
        public Color darkAmbient = new Color(0.08f, 0.09f, 0.13f);

        public AtmosphereProfile CurrentProfile { get; private set; }

        private Volume _volume;
        private VolumeProfile _profile;
        private Bloom _bloom;
        private Tonemapping _tonemapping;
        private Vignette _vignette;
        private FilmGrain _filmGrain;
        private ColorAdjustments _colorAdjustments;
        private DepthOfField _depthOfField;
        private ChromaticAberration _chromaticAberration;

        private WeatherSystem _weather;
        private DayNightCycle _dayNight;

        private void Awake()
        {
            BuildVolume();
            ApplyProfile(startProfile);
        }

        private void Start()
        {
            if (!followWeatherAndTime) return;
            _weather = FindObjectOfType<WeatherSystem>();
            _dayNight = FindObjectOfType<DayNightCycle>();
            if (_weather != null) _weather.OnWeatherChanged += OnWeatherChanged;
            if (_dayNight != null) _dayNight.OnDayNightChanged += OnDayNightChanged;
            RefreshFromWorld();
        }

        private void OnDestroy()
        {
            if (_weather != null) _weather.OnWeatherChanged -= OnWeatherChanged;
            if (_dayNight != null) _dayNight.OnDayNightChanged -= OnDayNightChanged;
            if (_profile != null) Destroy(_profile);
        }

        private void OnWeatherChanged(WeatherType weather, RegionId region)
        {
            RefreshFromWorld();
        }

        private void OnDayNightChanged(bool isDay)
        {
            RefreshFromWorld();
        }

        private void RefreshFromWorld()
        {
            if (_weather != null)
            {
                switch (_weather.CurrentWeather)
                {
                    case WeatherType.NeonStorm: ApplyProfile(AtmosphereProfile.NeonStorm); return;
                    case WeatherType.Rain: ApplyProfile(AtmosphereProfile.Rain); return;
                    case WeatherType.Snow: ApplyProfile(AtmosphereProfile.Snow); return;
                }
            }
            bool isDay = _dayNight == null || _dayNight.IsDay;
            ApplyProfile(isDay ? AtmosphereProfile.Day : AtmosphereProfile.Night);
        }

        private void BuildVolume()
        {
            _volume = gameObject.GetComponent<Volume>();
            if (_volume == null) _volume = gameObject.AddComponent<Volume>();
            _volume.isGlobal = true;
            _volume.priority = 10f;
            _volume.weight = 1f;

            _profile = ScriptableObject.CreateInstance<VolumeProfile>();
            _profile.name = "LN_PostProfile";
            _volume.profile = _profile;

            _bloom = _profile.Add<Bloom>(true);
            _bloom.threshold.overrideState = true;
            _bloom.intensity.overrideState = true;
            _bloom.scatter.overrideState = true;

            _tonemapping = _profile.Add<Tonemapping>(true);
            _tonemapping.mode.overrideState = true;
            _tonemapping.mode.value = TonemappingMode.ACES;

            _vignette = _profile.Add<Vignette>(true);
            _vignette.intensity.overrideState = true;
            _vignette.smoothness.overrideState = true;
            _vignette.color.overrideState = true;

            _filmGrain = _profile.Add<FilmGrain>(true);
            _filmGrain.intensity.overrideState = true;
            _filmGrain.response.overrideState = true;

            _colorAdjustments = _profile.Add<ColorAdjustments>(true);
            _colorAdjustments.postExposure.overrideState = true;
            _colorAdjustments.contrast.overrideState = true;
            _colorAdjustments.saturation.overrideState = true;
            _colorAdjustments.colorFilter.overrideState = true;

            _chromaticAberration = _profile.Add<ChromaticAberration>(true);
            _chromaticAberration.intensity.overrideState = true;

            _depthOfField = _profile.Add<DepthOfField>(true);
            _depthOfField.mode.overrideState = true;
            _depthOfField.focusDistance.overrideState = true;
            _depthOfField.aperture.overrideState = true;
            _depthOfField.focalLength.overrideState = true;
            _depthOfField.active = enableDepthOfField;

            // Kamera musi miec wlaczony post-processing w URP.
            Camera cam = Camera.main;
            if (cam != null)
            {
                var camData = cam.GetComponent<UniversalAdditionalCameraData>();
                if (camData != null) camData.renderPostProcessing = true;
            }
        }

        public void SetDepthOfField(bool enabled, float focusDistance = 12f)
        {
            enableDepthOfField = enabled;
            if (_depthOfField == null) return;
            _depthOfField.active = enabled;
            _depthOfField.mode.value = DepthOfFieldMode.Bokeh;
            _depthOfField.focusDistance.value = focusDistance;
            _depthOfField.aperture.value = 5.6f;
            _depthOfField.focalLength.value = 50f;
        }

        public void ApplyProfile(AtmosphereProfile profile)
        {
            CurrentProfile = profile;
            if (_bloom == null) BuildVolume();

            switch (profile)
            {
                case AtmosphereProfile.Day:
                    SetBloom(0.9f, 0.85f, 0.6f);
                    SetGrade(0.15f, 8f, 5f, Color.white);
                    SetVignette(0.22f, 0.45f);
                    SetGrain(0.12f);
                    SetChromatic(0.05f);
                    SetFog(new Color(0.45f, 0.52f, 0.60f), 0.004f, new Color(0.35f, 0.38f, 0.42f));
                    break;
                case AtmosphereProfile.Night:
                    SetBloom(1.4f, 0.7f, 0.75f);
                    SetGrade(-0.55f, 18f, -8f, new Color(0.82f, 0.88f, 1.05f));
                    SetVignette(0.42f, 0.55f);
                    SetGrain(0.28f);
                    SetChromatic(0.08f);
                    SetFog(new Color(0.03f, 0.04f, 0.07f), 0.010f, darkAmbient);
                    break;
                case AtmosphereProfile.Rain:
                    SetBloom(1.1f, 0.75f, 0.7f);
                    SetGrade(-0.35f, 12f, -18f, new Color(0.85f, 0.92f, 1.02f));
                    SetVignette(0.36f, 0.5f);
                    SetGrain(0.22f);
                    SetChromatic(0.06f);
                    SetFog(new Color(0.10f, 0.12f, 0.15f), 0.014f, new Color(0.12f, 0.13f, 0.16f));
                    break;
                case AtmosphereProfile.Snow:
                    SetBloom(0.8f, 0.9f, 0.55f);
                    SetGrade(0.05f, 6f, -22f, new Color(0.92f, 0.97f, 1.08f));
                    SetVignette(0.28f, 0.5f);
                    SetGrain(0.16f);
                    SetChromatic(0.04f);
                    SetFog(new Color(0.55f, 0.60f, 0.68f), 0.012f, new Color(0.30f, 0.33f, 0.38f));
                    break;
                case AtmosphereProfile.NeonStorm:
                    SetBloom(2.0f, 0.6f, 0.85f);
                    SetGrade(-0.45f, 22f, 14f, new Color(0.9f, 0.85f, 1.1f));
                    SetVignette(0.48f, 0.6f);
                    SetGrain(0.34f);
                    SetChromatic(0.22f);
                    SetFog(new Color(0.06f, 0.05f, 0.12f), 0.011f, new Color(0.10f, 0.08f, 0.16f));
                    break;
                case AtmosphereProfile.DarkBrutalist:
                default:
                    // Mroczny profil bazowy: ciemne niebo, mgla, niskie swiatlo otoczenia,
                    // mocny Bloom tylko dla neonow/ognia (kontrast zywiołów z surowym betonem).
                    SetBloom(1.6f, 0.72f, 0.8f);
                    SetGrade(-0.65f, 24f, -12f, new Color(0.88f, 0.90f, 1.0f));
                    SetVignette(0.5f, 0.6f);
                    SetGrain(0.32f);
                    SetChromatic(0.10f);
                    SetFog(darkFogColor, darkFogDensity, darkAmbient);
                    break;
            }
        }

        private void SetBloom(float intensity, float threshold, float scatter)
        {
            _bloom.intensity.value = intensity;
            _bloom.threshold.value = threshold;
            _bloom.scatter.value = scatter;
        }

        private void SetGrade(float exposure, float contrast, float saturation, Color filter)
        {
            _colorAdjustments.postExposure.value = exposure;
            _colorAdjustments.contrast.value = contrast;
            _colorAdjustments.saturation.value = saturation;
            _colorAdjustments.colorFilter.value = filter;
        }

        private void SetVignette(float intensity, float smoothness)
        {
            _vignette.intensity.value = intensity;
            _vignette.smoothness.value = smoothness;
            _vignette.color.value = Color.black;
        }

        private void SetGrain(float intensity)
        {
            _filmGrain.intensity.value = intensity;
            _filmGrain.response.value = 0.8f;
        }

        private void SetChromatic(float intensity)
        {
            _chromaticAberration.intensity.value = intensity;
        }

        private void SetFog(Color fogColor, float density, Color ambient)
        {
            RenderSettings.fog = true;
            RenderSettings.fogMode = FogMode.ExponentialSquared;
            RenderSettings.fogColor = fogColor;
            RenderSettings.fogDensity = density;
            RenderSettings.ambientMode = AmbientMode.Flat;
            RenderSettings.ambientLight = ambient;
            RenderSettings.reflectionIntensity = 0.7f;
        }
    }
}
