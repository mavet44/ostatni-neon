// Last Neon - DayNightCycle.cs
// Slonce / ksiezyc wg prawdziwego zegara (czas lokalny gracza).
// Swiat zyje miedzy sesjami; nowy dzien = cykl ewolucji NEON-a (event OnNewDay).
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.World
{
    public class DayNightCycle : MonoBehaviour
    {
        [Header("Swiatla")]
        public Light sunLight;
        public Light moonLight;

        [Header("Ustawienia")]
        [Tooltip("True: czas gry = prawdziwy zegar. False: przyspieszony czas do testow.")]
        public bool useRealClock = true;
        [Tooltip("Mnoznik czasu w trybie testowym (1 = czas rzeczywisty).")]
        public float testTimeMultiplier = 60f;
        public float sunriseHour = 6f;
        public float sunsetHour = 19f;

        public float TimeOfDayHours { get; private set; } // 0..24
        public bool IsDay { get { return TimeOfDayHours >= sunriseHour && TimeOfDayHours < sunsetHour; } }
        public bool IsNight { get { return !IsDay; } }

        public event Action OnNewDay;
        public event Action<bool> OnDayNightChanged; // true = dzien

        private DateTime _lastDate;
        private bool _wasDay;
        private bool _initialized;

        private void Awake()
        {
            _lastDate = DateTime.Now.Date;
            _wasDay = IsDayNow();
            _initialized = true;
        }

        private void Update()
        {
            DateTime now = DateTime.Now;
            if (useRealClock)
            {
                TimeOfDayHours = now.Hour + now.Minute / 60f + now.Second / 3600f;
            }
            else
            {
                TimeOfDayHours += Time.deltaTime * testTimeMultiplier / 3600f;
                if (TimeOfDayHours >= 24f)
                {
                    TimeOfDayHours -= 24f;
                    RaiseNewDay();
                }
            }

            if (useRealClock && now.Date != _lastDate)
            {
                _lastDate = now.Date;
                RaiseNewDay();
            }

            bool isDay = IsDay;
            if (_initialized && isDay != _wasDay)
            {
                _wasDay = isDay;
                if (OnDayNightChanged != null) OnDayNightChanged.Invoke(isDay);
            }

            ApplySunMoon();
        }

        private bool IsDayNow()
        {
            DateTime now = DateTime.Now;
            float h = now.Hour + now.Minute / 60f;
            return h >= sunriseHour && h < sunsetHour;
        }

        private void RaiseNewDay()
        {
            // Nowy dzien = cykl ewolucji NEON-a (GameManager podpina RequestEvolutionCycle).
            if (OnNewDay != null) OnNewDay.Invoke();
        }

        private void ApplySunMoon()
        {
            // Slonce: wschod 6:00, zenit 12:30, zachod 19:00 (kat -90..270).
            float sunAngle = (TimeOfDayHours - sunriseHour) / (sunsetHour - sunriseHour) * 180f;
            if (sunLight != null)
            {
                sunLight.transform.rotation = Quaternion.Euler(sunAngle - 90f, -30f, 0f);
                float dayFactor = Mathf.Clamp01(Mathf.Sin(sunAngle * Mathf.Deg2Rad));
                sunLight.intensity = IsDay ? Mathf.Lerp(0.3f, 1.3f, dayFactor) : 0f;
                sunLight.color = Color.Lerp(new Color(1f, 0.6f, 0.3f), Color.white, dayFactor);
            }
            if (moonLight != null)
            {
                float moonAngle = sunAngle + 180f;
                moonLight.transform.rotation = Quaternion.Euler(moonAngle - 90f, -30f, 0f);
                moonLight.intensity = IsNight ? 0.35f : 0f;
                moonLight.color = new Color(0.6f, 0.75f, 1f);
            }
            RenderSettings.ambientIntensity = IsDay ? 1f : 0.35f;
        }

        /// <summary>Postep doby 0..1 (0 = poln oc). Przydatne dla HUD i wydarzen czasowych.</summary>
        public float DayProgress { get { return TimeOfDayHours / 24f; } }

        public string FormattedTime
        {
            get
            {
                int h = Mathf.FloorToInt(TimeOfDayHours);
                int m = Mathf.FloorToInt((TimeOfDayHours - h) * 60f);
                return h.ToString("00") + ":" + m.ToString("00");
            }
        }
    }
}
