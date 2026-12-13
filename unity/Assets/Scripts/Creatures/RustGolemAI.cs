// Last Neon — RustGolemAI: territorial 800 HP construct with an area slam.
// Slower in winter (rusted joints). Reward: 120 XP + Scrap.
using UnityEngine;
using UnityEngine.AI;
using LastNeon.NEON;

namespace LastNeon.Creatures
{
    public enum GolemState { Dormant, Patrol, Chase, SlamWindup, Return }

    [RequireComponent(typeof(NavMeshAgent))]
    public class RustGolemAI : MonoBehaviour
    {
        [Header("Stats")]
        public float maxHealth = 800f;
        public float slamDamage = 35f;
        public float slamRadius = 4.5f;
        public float slamCooldown = 4f;
        public float slamWindupSeconds = 1.2f;
        public int xpReward = 120;
        public int scrapRewardMin = 3;
        public int scrapRewardMax = 7;

        [Header("Territory")]
        public float territoryRadius = 18f;
        public float aggroRange = 12f;
        public float leashRange = 30f;

        [Header("Speeds")]
        public float patrolSpeed = 1.6f;
        public float chaseSpeed = 3.2f;
        [Range(0.2f, 1f)] public float winterSpeedFactor = 0.55f;

        public GolemState State { get; private set; } = GolemState.Dormant;
        public float Health { get; private set; }
        public bool IsAlive => Health > 0f;

        private NavMeshAgent _agent;
        private Animator _animator;
        private Vector3 _territoryCenter;
        private float _slamTimer;
        private float _windupTimer;
        private float _patrolTimer;
        private Transform _player;

        private void Awake()
        {
            _agent = GetComponent<NavMeshAgent>();
            _animator = GetComponentInChildren<Animator>();
            Health = maxHealth;
            _territoryCenter = transform.position;
        }

        private float SeasonFactor => CoreBridge.IsWinter() ? winterSpeedFactor : 1f;

        private void Update()
        {
            if (!IsAlive) return;
            _player = CoreBridge.PlayerTransform;
            _slamTimer -= Time.deltaTime;

            switch (State)
            {
                case GolemState.Dormant: TickDormant(); break;
                case GolemState.Patrol: TickPatrol(); break;
                case GolemState.Chase: TickChase(); break;
                case GolemState.SlamWindup: TickSlamWindup(); break;
                case GolemState.Return: TickReturn(); break;
            }

            if (_animator != null && _agent != null)
                _animator.SetFloat("Speed", _agent.velocity.magnitude);
        }

        private void SetState(GolemState next)
        {
            State = next;
            if (_agent == null) return;
            _agent.speed = (next == GolemState.Chase ? chaseSpeed : patrolSpeed) * SeasonFactor;
            if (next == GolemState.Dormant) _agent.isStopped = true;
            else _agent.isStopped = false;
        }

        private float DistanceToPlayer() =>
            _player == null ? float.MaxValue : Vector3.Distance(transform.position, _player.position);

        private void TickDormant()
        {
            // Wakes when the player intrudes on its territory; guilty players wake it sooner.
            float wakeRange = aggroRange * (CoreBridge.GetFatePathName() == "Guilty" ? 1.3f : 1f);
            if (DistanceToPlayer() <= wakeRange)
            {
                SetState(GolemState.Chase);
                if (_animator != null) _animator.SetTrigger("Wake");
            }
        }

        private void TickPatrol()
        {
            if (DistanceToPlayer() <= aggroRange) { SetState(GolemState.Chase); return; }
            _patrolTimer -= Time.deltaTime;
            if (_patrolTimer <= 0f || (_agent != null && !_agent.pathPending && _agent.remainingDistance < 1f))
            {
                _patrolTimer = Random.Range(4f, 8f);
                Vector2 r = Random.insideUnitCircle * territoryRadius * 0.7f;
                MoveTo(_territoryCenter + new Vector3(r.x, 0f, r.y));
            }
        }

        private void TickChase()
        {
            if (_player == null) { SetState(GolemState.Return); return; }
            float dist = DistanceToPlayer();
            float fromHome = Vector3.Distance(transform.position, _territoryCenter);
            if (dist > leashRange || fromHome > leashRange) { SetState(GolemState.Return); return; }

            // Face the player and close in.
            Vector3 look = _player.position - transform.position;
            look.y = 0f;
            if (look.sqrMagnitude > 0.01f)
                transform.rotation = Quaternion.Slerp(transform.rotation, Quaternion.LookRotation(look), Time.deltaTime * 3f * SeasonFactor);

            if (dist <= slamRadius * 0.8f && _slamTimer <= 0f)
            {
                _windupTimer = slamWindupSeconds / SeasonFactor; // winter: slower windup, fairer dodge
                SetState(GolemState.SlamWindup);
                if (_animator != null) _animator.SetTrigger("SlamWindup");
                return;
            }
            MoveTo(_player.position);
        }

        private void TickSlamWindup()
        {
            if (_agent != null) _agent.isStopped = true;
            _windupTimer -= Time.deltaTime;
            if (_windupTimer > 0f) return;

            // Area slam: everything in radius takes damage, player included.
            if (DistanceToPlayer() <= slamRadius)
                CoreBridge.DamagePlayer(slamDamage);
            var wolves = FindObjectsOfType<NeonWolfAI>();
            foreach (var w in wolves)
            {
                if (w != null && w.IsAlive && Vector3.Distance(transform.position, w.transform.position) <= slamRadius)
                    w.TakeDamage(slamDamage * 0.5f, transform.position);
            }
            if (_animator != null) _animator.SetTrigger("Slam");
            _slamTimer = slamCooldown;
            SetState(GolemState.Chase);
        }

        private void TickReturn()
        {
            MoveTo(_territoryCenter);
            if (Vector3.Distance(transform.position, _territoryCenter) < 1.5f)
            {
                Health = Mathf.Min(maxHealth, Health + maxHealth * 0.25f); // repairs itself at home
                SetState(GolemState.Dormant);
            }
            else if (DistanceToPlayer() <= aggroRange * 0.7f)
            {
                SetState(GolemState.Chase);
            }
        }

        private void MoveTo(Vector3 destination)
        {
            if (_agent == null || !_agent.isOnNavMesh) return;
            if (NavMesh.SamplePosition(destination, out var hit, 4f, NavMesh.AllAreas))
                _agent.SetDestination(hit.position);
        }

        public void TakeDamage(float amount)
        {
            if (!IsAlive) return;
            Health -= amount;
            if (Health <= 0f) { Die(); return; }
            if (State == GolemState.Dormant || State == GolemState.Patrol) SetState(GolemState.Chase);
        }

        private void Die()
        {
            CoreBridge.AddPlayerXp(xpReward);
            CoreBridge.AddResource("Scrap", Random.Range(scrapRewardMin, scrapRewardMax + 1));
            if (Random.value < 0.4f) CoreBridge.AddResource("Rune", 1);
            CoreBridge.ReportDeedToFate("DefeatHostileCreature", 0.5f);
            NeonCoreClient.Instance?.ReportDeed("DefeatHostileCreature", CoreBridge.GetCurrentRegionName(), 0.5f, "RustGolem destroyed");
            if (_animator != null) _animator.SetTrigger("Collapse");
            if (_agent != null) _agent.enabled = false;
            // Rozkład ciała: szczątki golema zostają w świecie (łup: złom/kamień).
            LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "RustGolem", "Marcus");
            Destroy(gameObject, 4f);
        }
    }
}
