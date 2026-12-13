// Last Neon - WeatherSystem.cs
// Pogoda deterministyczna z daty: Clear / Rain / Snow / NeonStorm.
// Temperatura regionu, wplyw na survival i stworzenia.
using System;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.World
{
    public class WeatherSystem : MonoBehaviour
    {
        [Header("Efekty (opcjonalne)")]
        public ParticleSystem rainParticles;
        public ParticleSystem snowParticles;
        public Light sunLight;

        public WeatherType CurrentWeather { get; private set; }
        public float CurrentTemperatureC { get; private set; }
        public RegionId CurrentRegion { get; private set; }

        /// <summary>Sila pogody 0..1 (CoreBridge.GetWeatherSeverity szuka Severity).</summary>
        public float Severity
        {
            get
            {
                switch (CurrentWeather)
                {
                    case WeatherType.NeonStorm: return 1f;
                    case WeatherType.Rain: return 0.6f;
                    case WeatherType.Snow: return 0.5f;
                    default: return 0f;
                }
            }
        }

        /// <summary>Godzina doby wg prawdziwego zegara (CoreBridge.GetTimeOfDay szuka TimeOfDay na WeatherSystem).</summary>
        public float TimeOfDay
        {
            get
            {
                if (_dayNightCycle == null) _dayNightCycle = FindObjectOfType<DayNightCycle>();
                if (_dayNightCycle != null) return _dayNightCycle.TimeOfDayHours;
                DateTime now = DateTime.Now;
                return now.Hour + now.Minute / 60f;
            }
        }

        public event Action<WeatherType, RegionId> OnWeatherChanged;

        private WorldMap _worldMap;
        private DayNightCycle _dayNightCycle;
        private DateTime _lastComputedDate;
        private bool _hasComputed;

        private void Awake()
        {
            _worldMap = FindObjectOfType<WorldMap>();
            CurrentWeather = WeatherType.Clear;
            CurrentTemperatureC = 12f;
            CurrentRegion = RegionId.BielskoBiala;
        }

        private void Update()
        {
            // Pogoda przeliczana raz na dzien (deterministycznie z daty + regionu gracza).
            DateTime today = DateTime.Now.Date;
            RegionId region = GameManager.Instance != null ? GameManager.Instance.CurrentPlayerRegion() : CurrentRegion;
            if (!_hasComputed || today != _lastComputedDate || region != CurrentRegion)
            {
                _lastComputedDate = today;
                _hasComputed = true;
                SetWeather(ComputeWeather(today, region), region);
            }
            ApplySurvivalEffects();
        }

        /// <summary>Deterministyczna pogoda: ten sam dzien + region = ta sama pogoda dla wszystkich graczy.</summary>
        public WeatherType ComputeWeather(DateTime date, RegionId region)
        {
            int hash = HashDateRegion(date, region);
            float temperature = ComputeTemperature(date, region, hash);
            int roll = Mathf.Abs(hash) % 100;

            if (temperature <= 0f)
            {
                if (roll < 40) return WeatherType.Snow;
                if (roll < 55) return WeatherType.Clear;
                if (roll < 85) return WeatherType.Snow;
                return WeatherType.NeonStorm;
            }
            if (roll < 50) return WeatherType.Clear;
            if (roll < 78) return WeatherType.Rain;
            if (roll < 90) return WeatherType.Clear;
            return WeatherType.NeonStorm;
        }

        public float ComputeTemperature(DateTime date, RegionId region)
        {
            return ComputeTemperature(date, region, HashDateRegion(date, region));
        }

        private float ComputeTemperature(DateTime date, RegionId region, int hash)
        {
            float baseTemp = 8f;
            if (_worldMap != null)
            {
                RegionDefinition def = _worldMap.GetRegion(region);
                if (def != null) baseTemp = def.baseTemperatureC;
            }
            // Sezonowosc: najcieplej w lipcu, najzimniej w styczniu.
            float seasonal = Mathf.Sin((date.DayOfYear - 100) / 365f * Mathf.PI * 2f) * 11f;
            float dailyVariation = (Mathf.Abs(hash) % 7) - 3f;
            return baseTemp + seasonal + dailyVariation;
        }

        private static int HashDateRegion(DateTime date, RegionId region)
        {
            int hash = date.Year * 372 + date.DayOfYear;
            hash = hash * 31 + (int)region * 7919;
            hash ^= hash >> 13;
            hash *= 1274126177;
            return hash;
        }

        public void SetWeather(WeatherType weather, RegionId region)
        {
            CurrentWeather = weather;
            CurrentRegion = region;
            CurrentTemperatureC = ComputeTemperature(DateTime.Now.Date, region);
            ApplyParticles();
            if (OnWeatherChanged != null) OnWeatherChanged.Invoke(weather, region);
        }

        private void ApplyParticles()
        {
            if (rainParticles != null)
            {
                if (CurrentWeather == WeatherType.Rain || CurrentWeather == WeatherType.NeonStorm) rainParticles.Play();
                else rainParticles.Stop();
            }
            if (snowParticles != null)
            {
                if (CurrentWeather == WeatherType.Snow) snowParticles.Play();
                else snowParticles.Stop();
            }
            if (sunLight != null)
            {
                sunLight.intensity = CurrentWeather == WeatherType.Clear ? 1.2f : 0.7f;
                if (CurrentWeather == WeatherType.NeonStorm) sunLight.color = new Color(0.4f, 0.9f, 1f);
                else sunLight.color = Color.white;
            }
        }

        /// <summary>Wplyw pogody na survival gracza i aktywnosc stworzen.</summary>
        private void ApplySurvivalEffects()
        {
            GameManager gm = GameManager.Instance;
            if (gm == null || gm.PlayerObject == null) return;
            SurvivalStats stats = gm.PlayerObject.GetComponent<SurvivalStats>();
            if (stats == null) return;

            switch (CurrentWeather)
            {
                case WeatherType.Rain:
                    stats.RegenMultiplier = 0.8f;
                    break;
                case WeatherType.Snow:
                    stats.RegenMultiplier = 0.6f;
                    if (CurrentTemperatureC < -5f) stats.ApplyDamage(0.2f * Time.deltaTime);
                    break;
                case WeatherType.NeonStorm:
                    stats.RegenMultiplier = 0.5f;
                    stats.RestoreMana(1.5f * Time.deltaTime); // burza neonowa laduje mane
                    break;
                default:
                    stats.RegenMultiplier = 1f;
                    break;
            }
        }

        /// <summary>Mnoznik aktywnosci stworzen: burza neonowa pobudza stworzenia, snieg uspokaja.</summary>
        public float CreatureActivityMultiplier
        {
            get
            {
                switch (CurrentWeather)
                {
                    case WeatherType.NeonStorm: return 1.6f;
                    case WeatherType.Rain: return 1.1f;
                    case WeatherType.Snow: return 0.7f;
                    default: return 1f;
                }
            }
        }

        /// <summary>Czy ognisko mozna rozpalic (deszcz i burza utrudniaja).</summary>
        public bool CanLightCampfire
        {
            get { return CurrentWeather == WeatherType.Clear || CurrentWeather == WeatherType.Snow; }
        }
    }
}
