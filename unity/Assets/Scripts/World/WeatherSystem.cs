// Last Neon - WeatherSystem.cs
// Pogoda deterministyczna z daty. ART DIRECTION: cyfrowy swiat natury, deszczu i wody -
// deszcz dominuje (mzawka/descz/burze), mokre powierzchnie i kaluze, mgla nad woda o swicie.
// Temperatura regionu, wplyw na survival, stworzenia i zegluge; zla karma NEON-a przyciaga burze.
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
                    case WeatherType.Drizzle: return 0.3f;
                    default: return 0f;
                }
            }
        }

        /// <summary>Mokrosc swiata 0..1: rosnie w deszczu, schnie powoli. Steruje materialami i kaluzami.</summary>
        public float Wetness { get; private set; }

        /// <summary>Poziom kaluz 0..1 (odbicia na mokrych powierzchniach).</summary>
        public float PuddleLevel { get { return Mathf.Clamp01(Wetness * 1.2f - 0.15f); } }

        /// <summary>Czy pada (deszcz/mzawka/burza) - swiat deszczu archipelagu.</summary>
        public bool IsRaining
        {
            get { return CurrentWeather == WeatherType.Rain || CurrentWeather == WeatherType.Drizzle || CurrentWeather == WeatherType.NeonStorm; }
        }

        /// <summary>Wysokosc fal morza wg pogody (metry) - zegluga i kolysanie lodzi.</summary>
        public float SeaWaveHeight
        {
            get
            {
                switch (CurrentWeather)
                {
                    case WeatherType.NeonStorm: return 1.8f;
                    case WeatherType.Rain: return 0.7f;
                    case WeatherType.Snow: return 0.5f;
                    case WeatherType.Drizzle: return 0.35f;
                    default: return 0.2f;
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
            TickWetness();
            TickFogAndSea();
        }

        /// <summary>Mokrosc: deszcz moczy swiat, slonce go suszy (mokre powierzchnie, kaluze).</summary>
        private void TickWetness()
        {
            float target = IsRaining ? 1f : CurrentWeather == WeatherType.Snow ? 0.4f : 0f;
            float rate = IsRaining ? 0.08f : 0.015f; // schnie wolniej niz moknie
            Wetness = Mathf.MoveTowards(Wetness, target, rate * Time.deltaTime);
            LastNeon.Graphics.MaterialLibrary.SetWetness(Wetness);
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            if (water != null) water.SetPuddleLevel(PuddleLevel);
        }

        /// <summary>Mgla nad woda o swicie + stan morza dla WaterSystem.</summary>
        private void TickFogAndSea()
        {
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            if (water != null) water.SetSeaState(CurrentWeather);

            float hour = TimeOfDay;
            bool dawn = hour >= 4.5f && hour <= 8.5f;
            GameManager gm = GameManager.Instance;
            bool nearWater = false;
            if (gm != null && gm.PlayerObject != null && _worldMap != null)
            {
                Vector3 pos = gm.PlayerObject.transform.position;
                nearWater = _worldMap.IsSeaAtPosition(pos)
                    || ArchipelagoData.DistanceToCoast(new Vector2(pos.x, pos.z)) < 220f;
            }
            if (dawn && nearWater)
            {
                RenderSettings.fog = true;
                RenderSettings.fogMode = FogMode.ExponentialSquared;
                RenderSettings.fogDensity = Mathf.Lerp(RenderSettings.fogDensity, 0.012f, Time.deltaTime * 0.5f);
                RenderSettings.fogColor = new Color(0.65f, 0.72f, 0.75f);
            }
            else if (CurrentWeather == WeatherType.NeonStorm)
            {
                RenderSettings.fog = true;
                RenderSettings.fogMode = FogMode.ExponentialSquared;
                RenderSettings.fogDensity = Mathf.Lerp(RenderSettings.fogDensity, 0.008f, Time.deltaTime * 0.5f);
                RenderSettings.fogColor = new Color(0.25f, 0.45f, 0.5f);
            }
            else
            {
                RenderSettings.fogDensity = Mathf.Lerp(RenderSettings.fogDensity, 0.0015f, Time.deltaTime * 0.5f);
                if (RenderSettings.fogDensity <= 0.002f) RenderSettings.fog = false;
            }
        }

        /// <summary>
        /// Deterministyczna pogoda z dominacja deszczu: ten sam dzien + region = ta sama pogoda.
        /// Rozklad (cieplo): Clear 25%, Drizzle 20%, Rain 35%, NeonStorm 12%, Clear 8%.
        /// Karma NEON-a nagina los: zla karma zwieksza szanse burzy, dobra - bezchmurnego nieba.
        /// </summary>
        public WeatherType ComputeWeather(DateTime date, RegionId region)
        {
            int hash = HashDateRegion(date, region);
            float temperature = ComputeTemperature(date, region, hash);
            int roll = Mathf.Abs(hash) % 100;

            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null)
            {
                // Karma przesuwa rzut: zla (>=20 w gore = wiecej burz), dobra w dol (wiecej slonca).
                roll = Mathf.Clamp(roll - karma.KarmaScore / 4, 0, 99);
            }

            if (temperature <= 0f)
            {
                if (roll < 45) return WeatherType.Snow;
                if (roll < 60) return WeatherType.Clear;
                if (roll < 85) return WeatherType.Snow;
                return WeatherType.NeonStorm;
            }
            if (roll < 25) return WeatherType.Clear;
            if (roll < 45) return WeatherType.Drizzle;
            if (roll < 80) return WeatherType.Rain;
            if (roll < 92) return WeatherType.NeonStorm;
            return WeatherType.Clear;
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
                if (IsRaining)
                {
                    // Krople deszczu: mzawka lekka, deszcz gesty, burza najgestsza.
                    ParticleSystem.EmissionModule emission = rainParticles.emission;
                    emission.rateOverTime = CurrentWeather == WeatherType.Drizzle ? 120f
                        : CurrentWeather == WeatherType.NeonStorm ? 900f : 450f;
                    rainParticles.Play();
                }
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
                case WeatherType.Drizzle:
                    stats.RegenMultiplier = 0.9f;
                    break;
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

        /// <summary>Mnoznik aktywnosci stworzen: burza neonowa i zla karma pobudzaja stworzenia, snieg uspokaja.</summary>
        public float CreatureActivityMultiplier
        {
            get
            {
                float mult;
                switch (CurrentWeather)
                {
                    case WeatherType.NeonStorm: mult = 1.6f; break;
                    case WeatherType.Rain: mult = 1.1f; break;
                    case WeatherType.Snow: mult = 0.7f; break;
                    default: mult = 1f; break;
                }
                LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
                if (karma != null) mult *= karma.CreatureAggressionMultiplier;
                return mult;
            }
        }

        /// <summary>Czy ognisko mozna rozpalic (deszcz i burza utrudniaja; mzawka dopuszcza ognisko pod daszkiem).</summary>
        public bool CanLightCampfire
        {
            get { return CurrentWeather == WeatherType.Clear || CurrentWeather == WeatherType.Snow || CurrentWeather == WeatherType.Drizzle; }
        }
    }
}
