// Last Neon — NeonWolfAI: pack predator with a leader, NavMeshAgent driven.
// Aggression scales with the player's fate path (guilty players attract the
// pack), night and bad weather. Wolves flee fire and strong neon light.
// Reward: 40 XP + Food, chance of a NeonShard.
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.AI;
using LastNeon.NEON;

namespace LastNeon.Creatures
{
    public enum WolfState { Idle, Wander, Stalk, Attack, Flee, Regroup }

    [RequireComponent(typeof(NavMeshAgent))]
    public class NeonWolfAI : MonoBehaviour
    {
        [Header("Pack")]
        public NeonWolfAI leader;                 // null => this wolf is the leader
        public float regroupRadius = 6f;
        public float packCohesionRadius = 25f;

        [Header("Stats")]
        public float maxHealth = 90f;
        public float damage = 9f;
        public float attackRange = 1.8f;
        public float attackCooldown = 1.1f;
        public int xpReward = 40;
        [Range(0f, 1f)] public float neonShardChance = 0.25f;

        [Header("Senses")]
        public float sightRange = 22f;
        public float smellRange = 30f;
        public float fireFleeRange = 8f;

        [Header("Speeds")]
        public float wanderSpeed = 2.2f;
        public float stalkSpeed = 3.4f;
        public float attackSpeed = 6.5f;
        public float fleeSpeed = 7.5f;

        public WolfState State { get; private set; } = WolfState.Idle;
        public float Health { get; private set; }
        public bool IsLeader => leader == null;
        public bool IsAlive => Health > 0f;

        private NavMeshAgent _agent;
        private Animator _animator;
        private float _stateTimer;
        private float _attackTimer;
        private Vector3 _homePosition;
        private Vector3 _fleeFrom;
        private Transform _player;
        private static readonly List<NeonWolfAI> AllWolves = new List<NeonWolfAI>();

        private void Awake()
        {
            _agent = GetComponent<NavMeshAgent>();
            _animator = GetComponentInChildren<Animator>();
            Health = maxHealth;
            _homePosition = transform.position;
        }

        private void OnEnable() => AllWolves.Add(this);
        private void OnDisable() => AllWolves.Remove(this);

        private void Start()
        {
            if (IsLeader) ElectFollowers();
            SetState(WolfState.Wander);
        }

        /// <summary>Leader adopts nearby leaderless wolves into the pack.</summary>
        private void ElectFollowers()
        {
            foreach (var w in AllWolves)
            {
                if (w == this || w.leader != null) continue;
                if (Vector3.Distance(w.transform.position, transform.position) <= packCohesionRadius)
                    w.leader = this;
            }
        }

        public int PackSize()
        {
            int n = 1;
            foreach (var w in AllWolves)
                if (w != this && w.IsAlive && (w.leader == this || (leader != null && w.leader == leader))) n++;
            return n;
        }

        private void Update()
        {
            if (!IsAlive) return;
            _player = CoreBridge.PlayerTransform;
            _stateTimer -= Time.deltaTime;
            _attackTimer -= Time.deltaTime;

            if (CheckFireOrNeonThreat()) { SetState(WolfState.Flee); }
            else if (State == WolfState.Flee && _stateTimer <= 0f) SetState(WolfState.Regroup);

            switch (State)
            {
                case WolfState.Idle: TickIdle(); break;
                case WolfState.Wander: TickWander(); break;
                case WolfState.Stalk: TickStalk(); break;
                case WolfState.Attack: TickAttack(); break;
                case WolfState.Flee: TickFlee(); break;
                case WolfState.Regroup: TickRegroup(); break;
            }

            if (_animator != null)
                _animator.SetFloat("Speed", _agent != null ? _agent.velocity.magnitude : 0f);
        }

        private void SetState(WolfState next)
        {
            State = next;
            _stateTimer = next == WolfState.Idle ? Random.Range(2f, 5f) : Random.Range(4f, 8f);
            if (_agent == null) return;
            _agent.speed = next switch
            {
                WolfState.Stalk => stalkSpeed,
                WolfState.Attack => attackSpeed,
                WolfState.Flee => fleeSpeed,
                _ => wanderSpeed
            };
        }

        /// <summary>
        /// Aggression 0..~2.5: base hunger + fate (guilty x1.6, clean x0.5)
        /// + night x1.4 + storm/rain bonus + pack size bonus.
        /// </summary>
        public float ComputeAggression()
        {
            float aggression = 0.55f;
            string fate = CoreBridge.GetFatePathName();
            if (fate == "Guilty") aggression *= 1.6f;
            else if (fate == "Clean") aggression *= 0.5f;
            if (CoreBridge.IsNight()) aggression *= 1.4f;
            aggression *= 1f + CoreBridge.GetWeatherSeverity() * 0.35f;
            // Emergencja: burza neonowa x stado -> nocne polowania (EmergentSystem).
            var emergent = LastNeon.NEON.EmergentSystem.Instance;
            if (emergent != null && System.Enum.TryParse<Core.RegionId>(CoreBridge.GetCurrentRegionName(), out var wolfRegion))
                aggression *= emergent.WolfAggressionMultiplier(wolfRegion);
            aggression *= 1f + Mathf.Min(PackSize() - 1, 5) * 0.08f;
            if (Health < maxHealth * 0.3f) aggression *= 0.4f;
            return aggression;
        }

        private bool PlayerDetected()
        {
            if (_player == null) return false;
            float dist = Vector3.Distance(transform.position, _player.position);
            if (dist > smellRange) return false;
            if (dist <= sightRange) return true;
            // Smell works through obstacles but only downwind-ish: use aggression gate.
            return dist <= smellRange * Mathf.Clamp01(ComputeAggression());
        }

        private bool CheckFireOrNeonThreat()
        {
            // Fire sources and strong neon lights repel wolves.
            var lights = FindObjectsOfType<Light>();
            foreach (var l in lights)
            {
                if (l == null || !l.enabled) continue;
                bool isFire = l.gameObject.CompareTag("Fire") || l.name.IndexOf("Fire", System.StringComparison.OrdinalIgnoreCase) >= 0;
                bool isNeon = l.name.IndexOf("Neon", System.StringComparison.OrdinalIgnoreCase) >= 0 && l.intensity > 2.5f;
                if (!isFire && !isNeon) continue;
                if (Vector3.Distance(transform.position, l.transform.position) <= fireFleeRange)
                {
                    _fleeFrom = l.transform.position;
                    return true;
                }
            }
            return false;
        }

        private void TickIdle()
        {
            if (PlayerDetected() && ComputeAggression() > 0.7f) { SetState(WolfState.Stalk); return; }
            if (_stateTimer <= 0f) SetState(WolfState.Wander);
        }

        private void TickWander()
        {
            if (PlayerDetected() && ComputeAggression() > 0.7f) { SetState(WolfState.Stalk); return; }
            if (_agent != null && !_agent.pathPending && _agent.remainingDistance < 1f)
            {
                Vector3 center = IsLeader ? _homePosition : (leader != null ? leader.transform.position : _homePosition);
                MoveTo(RandomPointAround(center, 14f));
                if (Random.value < 0.25f) SetState(WolfState.Idle);
            }
        }

        private void TickStalk()
        {
            if (_player == null || !PlayerDetected()) { SetState(WolfState.Wander); return; }
            float dist = Vector3.Distance(transform.position, _player.position);
            float commitRange = 9f * Mathf.Clamp(ComputeAggression(), 0.5f, 2f);
            if (dist <= commitRange) { SetState(WolfState.Attack); return; }
            // Circle at stalking distance, pack spreads by index.
            Vector3 toPlayer = (_player.position - transform.position).normalized;
            Vector3 side = Vector3.Cross(Vector3.up, toPlayer) * (GetInstanceID() % 2 == 0 ? 1f : -1f);
            Vector3 target = _player.position - toPlayer * 8f + side * 3f;
            MoveTo(target);
        }

        private void TickAttack()
        {
            if (_player == null) { SetState(WolfState.Wander); return; }
            float dist = Vector3.Distance(transform.position, _player.position);
            if (dist > smellRange * 1.4f) { SetState(WolfState.Wander); return; }
            if (Health < maxHealth * 0.25f && PackSize() <= 1) { _fleeFrom = _player.position; SetState(WolfState.Flee); return; }
            MoveTo(_player.position);
            if (dist <= attackRange && _attackTimer <= 0f)
            {
                _attackTimer = attackCooldown;
                CoreBridge.DamagePlayer(damage * (CoreBridge.IsNight() ? 1.2f : 1f));
                if (_animator != null) _animator.SetTrigger("Bite");
                // Alert the pack: followers join the attack.
                foreach (var w in AllWolves)
                    if (w != this && w.IsAlive && w.leader == this && w.State != WolfState.Flee)
                        w.SetState(WolfState.Attack);
            }
        }

        private void TickFlee()
        {
            Vector3 away = (transform.position - _fleeFrom).normalized;
            MoveTo(transform.position + away * 18f);
            if (_stateTimer <= 0f) SetState(WolfState.Regroup);
        }

        private void TickRegroup()
        {
            Vector3 rally = IsLeader ? _homePosition : (leader != null ? leader.transform.position : _homePosition);
            MoveTo(rally);
            if (Vector3.Distance(transform.position, rally) <= regroupRadius) SetState(WolfState.Idle);
            else if (_stateTimer <= 0f) SetState(WolfState.Wander);
        }

        private void MoveTo(Vector3 destination)
        {
            if (_agent == null || !_agent.isOnNavMesh) return;
            if (NavMesh.SamplePosition(destination, out var hit, 4f, NavMesh.AllAreas))
                _agent.SetDestination(hit.position);
        }

        private static Vector3 RandomPointAround(Vector3 center, float radius)
        {
            Vector2 r = Random.insideUnitCircle * radius;
            return center + new Vector3(r.x, 0f, r.y);
        }

        /// <summary>Called by RuneCrowAI alarm: crows warn wolves about the player.</summary>
        public void OnCrowAlarm(Vector3 playerPosition)
        {
            if (!IsAlive || State == WolfState.Flee) return;
            if (ComputeAggression() > 0.6f) SetState(WolfState.Stalk);
        }

        public void TakeDamage(float amount, Vector3 sourcePosition)
        {
            if (!IsAlive) return;
            Health -= amount;
            if (Health <= 0f) { Die(); return; }
            _fleeFrom = sourcePosition;
            if (Health < maxHealth * 0.35f) SetState(WolfState.Flee);
            else SetState(WolfState.Attack);
            foreach (var w in AllWolves)
                if (w != this && w.IsAlive && w.leader == this) w.SetState(WolfState.Attack);
        }

        /// <summary>Padlinożerca: wilk idzie do rozkładającego się ciała (CorpseSystem).</summary>
        public void SetScavengeTarget(Vector3 corpsePosition)
        {
            if (!IsAlive) return;
            if (_agent != null && _agent.enabled) _agent.SetDestination(corpsePosition);
        }

        private void Die()
        {
            CoreBridge.AddPlayerXp(xpReward);
            CoreBridge.AddResource("Food", Random.Range(1, 3));
            if (Random.value < neonShardChance) CoreBridge.AddResource("NeonShard", 1);
            CoreBridge.ReportDeedToFate("DefeatHostileCreature", 0.3f);
            NeonCoreClient.Instance?.ReportDeed("DefeatHostileCreature", CoreBridge.GetCurrentRegionName(), 0.3f, "NeonWolf killed");
            if (_animator != null) _animator.SetTrigger("Die");
            if (_agent != null) _agent.enabled = false;
            // Pack succession: oldest follower becomes leader.
            if (IsLeader)
            {
                NeonWolfAI successor = null;
                foreach (var w in AllWolves)
                    if (w != this && w.IsAlive && w.leader == this) { successor = w; break; }
                if (successor != null)
                {
                    successor.leader = null;
                    foreach (var w in AllWolves)
                        if (w != successor && w.leader == this) w.leader = successor;
                }
            }
            // Rozkład ciała: ciało zostaje w świecie i rozkłada się 30 min - 3 h czasu gry.
            LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "NeonWolf", "Marcus");
            Destroy(gameObject, 3f);
        }
    }
}
