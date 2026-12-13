// Last Neon — RuneCrowAI: flying scout. Alarms wolves when it spots the
// player, steals Food from careless players, perches on Perch points.
// Pelna wolnosc zabijania: kruk tez moze zginac (cialo + rozklad; martwy kruk nie alarmuje wilkow).
using UnityEngine;
using LastNeon.NEON;

namespace LastNeon.Creatures
{
    public enum CrowState { Perch, Fly, Alarm, Steal, Flee }

    public class RuneCrowAI : MonoBehaviour
    {
        [Header("Flight")]
        public float flySpeed = 9f;
        public float flyHeight = 7f;
        public float turnSpeed = 4f;

        [Header("Behaviour")]
        public float spotRange = 26f;
        public float alarmRadius = 45f;       // wolves within this hear the alarm
        public float stealRange = 2.2f;
        public float stealCooldownSeconds = 45f;
        [Range(0f, 1f)] public float stealChance = 0.5f;
        public float perchSecondsMin = 5f;
        public float perchSecondsMax = 12f;
        public string[] perchTags = { "Perch" };

        public CrowState State { get; private set; } = CrowState.Perch;
        public bool CarryingFood { get; private set; }

        [Header("Zycie (mozna zabic kazde stworzenie)")]
        public float maxHealth = 25f;
        public float Health { get; private set; }
        public bool IsAlive => Health > 0f;

        private Vector3 _target;
        private Transform _currentPerch;
        private float _stateTimer;
        private float _stealTimer;
        private Transform _player;
        private Animator _animator;

        private void Awake()
        {
            _animator = GetComponentInChildren<Animator>();
            _target = transform.position;
            _stateTimer = Random.Range(perchSecondsMin, perchSecondsMax);
            Health = maxHealth;
        }

        private void Update()
        {
            if (!IsAlive) return;
            _player = CoreBridge.PlayerTransform;
            _stateTimer -= Time.deltaTime;
            _stealTimer -= Time.deltaTime;

            switch (State)
            {
                case CrowState.Perch: TickPerch(); break;
                case CrowState.Fly: TickFly(); break;
                case CrowState.Alarm: TickAlarm(); break;
                case CrowState.Steal: TickSteal(); break;
                case CrowState.Flee: TickFlee(); break;
            }

            if (_animator != null) _animator.SetBool("Flying", State != CrowState.Perch);
        }

        private void SetState(CrowState next)
        {
            State = next;
            _stateTimer = next == CrowState.Perch
                ? Random.Range(perchSecondsMin, perchSecondsMax)
                : Random.Range(3f, 6f);
        }

        private bool PlayerSpotted()
        {
            if (_player == null) return false;
            float dist = Vector3.Distance(transform.position, _player.position);
            if (dist > spotRange) return false;
            // Line of sight: crows do not see through walls.
            Vector3 dir = _player.position + Vector3.up - transform.position;
            if (Physics.Raycast(transform.position, dir.normalized, out var hit, dist))
                return hit.transform == _player || hit.transform.IsChildOf(_player);
            return true;
        }

        private void TickPerch()
        {
            if (PlayerSpotted())
            {
                // Guilty players get alarmed; clean players are mostly ignored
                // unless the crow wants their food.
                if (CoreBridge.GetFatePathName() == "Guilty") { SetState(CrowState.Alarm); return; }
                if (_stealTimer <= 0f && CoreBridge.GetResourceCount("Food") > 0 && Random.value < stealChance)
                { SetState(CrowState.Steal); return; }
            }
            if (_stateTimer <= 0f)
            {
                _currentPerch = FindRandomPerch();
                _target = _currentPerch != null
                    ? _currentPerch.position
                    : transform.position + Random.insideUnitSphere * 10f + Vector3.up * flyHeight;
                SetState(CrowState.Fly);
            }
        }

        /// <summary>Padlinożerca: kruk leci do rozkładającego się ciała (CorpseSystem).</summary>
        public void SetScavengeTarget(Vector3 corpsePosition)
        {
            _target = corpsePosition + Vector3.up * 1.5f;
            _currentPerch = null;
            SetState(CrowState.Fly);
        }

        private void TickFly()
        {
            FlyTowards(_target);
            if (Vector3.Distance(transform.position, _target) < 0.6f)
            {
                if (_currentPerch != null) transform.position = _currentPerch.position;
                SetState(CrowState.Perch);
            }
            if (PlayerSpotted() && CoreBridge.GetFatePathName() == "Guilty") SetState(CrowState.Alarm);
        }

        private void TickAlarm()
        {
            // Circle above the player, cawing: wolves in radius converge.
            if (_player == null) { SetState(CrowState.Flee); return; }
            Vector3 above = _player.position + Vector3.up * flyHeight;
            FlyTowards(above + new Vector3(Mathf.Sin(Time.time * 2f) * 3f, 0f, Mathf.Cos(Time.time * 2f) * 3f));

            var wolves = FindObjectsOfType<NeonWolfAI>();
            foreach (var w in wolves)
            {
                if (w == null || !w.IsAlive) continue;
                if (Vector3.Distance(transform.position, w.transform.position) <= alarmRadius)
                    w.OnCrowAlarm(_player.position);
            }
            if (_animator != null) _animator.SetTrigger("Caw");
            if (_stateTimer <= 0f || !PlayerSpotted()) SetState(CrowState.Flee);
        }

        private void TickSteal()
        {
            if (_player == null) { SetState(CrowState.Flee); return; }
            FlyTowards(_player.position + Vector3.up * 1.2f);
            if (Vector3.Distance(transform.position, _player.position) <= stealRange)
            {
                if (CoreBridge.SpendResource("Food", 1))
                {
                    CarryingFood = true;
                    _stealTimer = stealCooldownSeconds;
                }
                SetState(CrowState.Flee);
            }
            else if (_stateTimer <= 0f)
            {
                SetState(CrowState.Flee);
            }
        }

        private void TickFlee()
        {
            Vector3 away = _player != null
                ? (transform.position - _player.position).normalized
                : Random.onUnitSphere;
            FlyTowards(transform.position + away * 12f + Vector3.up * 3f);
            if (_stateTimer <= 0f)
            {
                CarryingFood = false; // eaten at the nest
                _currentPerch = FindRandomPerch();
                _target = _currentPerch != null ? _currentPerch.position : transform.position + Vector3.up * 2f;
                SetState(CrowState.Fly);
            }
        }

        private void FlyTowards(Vector3 destination)
        {
            Vector3 dir = destination - transform.position;
            if (dir.sqrMagnitude < 0.01f) return;
            Quaternion look = Quaternion.LookRotation(dir.normalized);
            transform.rotation = Quaternion.Slerp(transform.rotation, look, Time.deltaTime * turnSpeed);
            transform.position += transform.forward * flySpeed * Time.deltaTime;
            // Keep a minimum cruise altitude unless landing on a perch.
            if (State != CrowState.Steal && State != CrowState.Perch)
            {
                float minY = _player != null ? _player.position.y + 2f : transform.position.y;
                if (transform.position.y < minY)
                    transform.position += Vector3.up * (minY - transform.position.y) * Time.deltaTime;
            }
        }

        private Transform FindRandomPerch()
        {
            foreach (var tag in perchTags)
            {
                var perches = GameObject.FindGameObjectsWithTag(tag);
                if (perches.Length > 0)
                    return perches[Random.Range(0, perches.Length)].transform;
            }
            return null;
        }

        /// <summary>Obrazenia: kruk moze zginac jak kazde stworzenie (spada, cialo + rozklad).</summary>
        public void TakeDamage(float amount)
        {
            if (!IsAlive || amount <= 0f) return;
            Health -= amount;
            if (Health <= 0f)
            {
                Health = 0f;
                CarryingFood = false;
                LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "RunicRaven", "Marcus");
                LastNeon.Quests.QuestSystem.Instance?.ReportProgress(LastNeon.Quests.ObjectiveType.Kill, "RunicRaven", 1);
                Destroy(gameObject, 1f);
                return;
            }
            SetState(CrowState.Flee);
        }

        /// <summary>Startle the crow (combat nearby, thrown stone...).</summary>
        public void Startle()
        {
            if (State == CrowState.Perch) SetState(CrowState.Flee);
        }
    }
}
