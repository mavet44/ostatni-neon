// Last Neon — RuneFirefly: drifting point light with a mana aura.
// Hides (dims and shelters) in rain, drifts toward rune circles.
// Pelna wolnosc zabijania: swietlik tez moze zginac (cialo + rozklad + krysztal neonu).
using UnityEngine;
using LastNeon.NEON;

namespace LastNeon.Creatures
{
    public class RuneFirefly : MonoBehaviour
    {
        [Header("Light")]
        public Light pointLight;
        public Color glowColor = new Color(0.35f, 1f, 0.85f);
        public float baseIntensity = 1.6f;
        public float pulseSpeed = 2.2f;
        public float pulseAmplitude = 0.7f;
        public float lightRange = 6f;

        [Header("Mana aura")]
        public float auraRadius = 4f;
        public float manaPerSecond = 2.5f;

        [Header("Movement")]
        public float driftSpeed = 1.1f;
        public float wanderRadius = 5f;
        public float hoverHeight = 1.4f;
        public float circleAttraction = 0.6f;   // 0..1 pull toward rune circles

        [Header("Zycie (mozna zabic kazde stworzenie)")]
        public float maxHealth = 10f;
        public float Health { get; private set; }
        public bool IsAlive => Health > 0f;

        private Vector3 _anchor;
        private Vector3 _target;
        private float _phase;
        private float _retargetTimer;
        private Transform _nearestCircle;

        private void Awake()
        {
            if (pointLight == null) pointLight = GetComponentInChildren<Light>();
            if (pointLight == null)
            {
                var go = new GameObject("FireflyLight");
                go.transform.SetParent(transform, false);
                pointLight = go.AddComponent<Light>();
            }
            pointLight.type = LightType.Point;
            pointLight.color = glowColor;
            pointLight.range = lightRange;
            Health = maxHealth;
            _anchor = transform.position;
            _phase = Random.Range(0f, Mathf.PI * 2f);
            _target = _anchor;
        }

        private void Update()
        {
            if (!IsAlive) return;
            bool raining = CoreBridge.IsRaining();
            float severity = CoreBridge.GetWeatherSeverity();

            UpdateLight(raining);
            UpdateMovement(raining, severity);
            UpdateAura(raining);
        }

        private void UpdateLight(bool raining)
        {
            if (pointLight == null) return;
            float pulse = Mathf.Sin(Time.time * pulseSpeed + _phase) * pulseAmplitude;
            float target = raining ? baseIntensity * 0.08f : Mathf.Max(0.1f, baseIntensity + pulse);
            pointLight.intensity = Mathf.Lerp(pointLight.intensity, target, Time.deltaTime * 4f);
            // Night fireflies glow stronger.
            if (CoreBridge.IsNight() && !raining) pointLight.intensity *= 1.15f;
        }

        private void UpdateMovement(bool raining, float severity)
        {
            _retargetTimer -= Time.deltaTime;
            if (_retargetTimer <= 0f)
            {
                _retargetTimer = Random.Range(2f, 4f);
                _nearestCircle = FindNearestRuneCircle();
                if (raining)
                {
                    // Shelter: drop low under the anchor point, barely move.
                    _target = _anchor + Vector3.down * (hoverHeight * 0.6f);
                }
                else if (_nearestCircle != null && Random.value < circleAttraction)
                {
                    Vector3 c = _nearestCircle.position;
                    _target = c + new Vector3(Random.Range(-1.5f, 1.5f), hoverHeight, Random.Range(-1.5f, 1.5f));
                }
                else
                {
                    Vector2 r = Random.insideUnitCircle * wanderRadius;
                    _target = _anchor + new Vector3(r.x, hoverHeight + Mathf.Sin(Time.time + _phase) * 0.3f, r.y);
                }
            }

            float speed = raining ? driftSpeed * 0.25f : driftSpeed * (1f - severity * 0.4f);
            transform.position = Vector3.Lerp(transform.position, _target, Time.deltaTime * speed);
            // Gentle bobbing.
            transform.position += Vector3.up * (Mathf.Sin(Time.time * 3f + _phase) * 0.15f * Time.deltaTime);
        }

        private void UpdateAura(bool raining)
        {
            if (raining) return; // aura is suppressed in rain
            var player = CoreBridge.PlayerTransform;
            if (player == null) return;
            if (Vector3.Distance(transform.position, player.position) <= auraRadius)
                CoreBridge.AddPlayerMana(manaPerSecond * Time.deltaTime);
        }

        private Transform FindNearestRuneCircle()
        {
            GameObject[] circles = GameObject.FindGameObjectsWithTag("RuneCircle");
            Transform best = null;
            float bestDist = 40f;
            foreach (var c in circles)
            {
                if (c == null) continue;
                float d = Vector3.Distance(transform.position, c.transform.position);
                if (d < bestDist) { bestDist = d; best = c.transform; }
            }
            return best;
        }

        /// <summary>Obrazenia: swietlik moze zginac jak kazde stworzenie (cialo + rozklad).</summary>
        public void TakeDamage(float amount)
        {
            if (!IsAlive || amount <= 0f) return;
            Health -= amount;
            Scatter();
            if (Health <= 0f) Die();
        }

        private void Die()
        {
            Health = 0f;
            if (pointLight != null) pointLight.intensity = 0f;
            LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "RuneFirefly", "Marcus");
            LastNeon.Quests.QuestSystem.Instance?.ReportProgress(LastNeon.Quests.ObjectiveType.Kill, "RuneFirefly", 1);
            Destroy(gameObject, 0.5f);
        }

        /// <summary>Fireflies scatter briefly when startled (e.g. wolf attack nearby).</summary>
        public void Scatter()
        {
            Vector2 r = Random.insideUnitCircle * wanderRadius * 1.5f;
            _target = transform.position + new Vector3(r.x, 1f, r.y);
            _retargetTimer = 1f;
            if (pointLight != null) pointLight.intensity = baseIntensity * 2f;
        }
    }
}
