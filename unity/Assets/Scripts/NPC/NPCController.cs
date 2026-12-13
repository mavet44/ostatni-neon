// Last Neon — NPCController: drives an NPC through work/talk/help/flee/
// alarm/confront/defend/hunt/refuse-trade states based on NPCPsychology.
// Medics heal clean players for +25 HP. Gestures go through Animator triggers.
using UnityEngine;
using UnityEngine.AI;
using LastNeon.NEON;

namespace LastNeon.NPC
{
    public enum NpcState
    {
        Work, Talk, Help, Flee, Alarm, Confront, Defend, Hunt, RefuseTrade
    }

    [RequireComponent(typeof(NPCPsychology))]
    public class NPCController : MonoBehaviour
    {
        [Header("Movement")]
        public float walkSpeed = 2.4f;
        public float runSpeed = 5.2f;
        public float talkRange = 2.6f;
        public float noticeRange = 18f;
        public float fleeDistance = 14f;

        [Header("Work")]
        public Transform[] workPoints;
        public float workPauseSeconds = 6f;

        [Header("Combat / help")]
        public float attackRange = 2f;
        public float attackDamage = 8f;
        public float attackCooldown = 1.4f;
        public float healAmount = 25f;          // medic heals a clean player +25 HP
        public float healCooldown = 30f;
        public float maxHealth = 100f;

        public NpcState State { get; private set; } = NpcState.Work;
        public float Health { get; private set; }
        public bool IsAlive => Health > 0f;

        private NPCPsychology _psyche;
        private NavMeshAgent _agent;
        private Animator _animator;
        private Transform _player;
        private int _workIndex;
        private float _stateTimer;
        private float _attackTimer;
        private float _healTimer;
        private Vector3 _homePosition;

        private void Awake()
        {
            _psyche = GetComponent<NPCPsychology>();
            _agent = GetComponent<NavMeshAgent>();
            _animator = GetComponentInChildren<Animator>();
            Health = maxHealth;
            _homePosition = transform.position;
            if (_agent != null) _agent.speed = walkSpeed;
        }

        private void Update()
        {
            if (!IsAlive) return;
            _player = CoreBridge.PlayerTransform;
            _stateTimer -= Time.deltaTime;
            _attackTimer -= Time.deltaTime;
            _healTimer -= Time.deltaTime;

            NpcState desired = DecideState();
            if (desired != State) SetState(desired);

            switch (State)
            {
                case NpcState.Work: TickWork(); break;
                case NpcState.Talk: TickTalk(); break;
                case NpcState.Help: TickHelp(); break;
                case NpcState.Flee: TickFlee(); break;
                case NpcState.Alarm: TickAlarm(); break;
                case NpcState.Confront: TickConfront(); break;
                case NpcState.Defend: TickDefend(); break;
                case NpcState.Hunt: TickHunt(); break;
                case NpcState.RefuseTrade: TickRefuseTrade(); break;
            }

            if (_animator != null && _agent != null)
                _animator.SetFloat("Speed", _agent.velocity.magnitude);
        }

        private float PlayerDistance() =>
            _player == null ? float.MaxValue : Vector3.Distance(transform.position, _player.position);

        private bool PlayerVisible()
        {
            if (_player == null || PlayerDistance() > noticeRange) return false;
            Vector3 dir = _player.position + Vector3.up - (transform.position + Vector3.up);
            if (Physics.Raycast(transform.position + Vector3.up, dir.normalized, out var hit, dir.magnitude))
                return hit.transform == _player || hit.transform.IsChildOf(_player);
            return true;
        }

        private NpcState DecideState()
        {
            if (_psyche == null || !PlayerVisible())
                return State == NpcState.Hunt ? NpcState.Hunt : NpcState.Work;

            float dist = PlayerDistance();
            float eval = _psyche.PlayerEvaluation;

            // Bounty hunters hunt players with an active bounty.
            if (_psyche.role == NpcRole.BountyHunter && ReputationSystem.Instance != null
                && ReputationSystem.Instance.HasBounty("Marcus"))
                return NpcState.Hunt;

            if (_psyche.WillFleeFromPlayer()) return NpcState.Flee;

            if (_psyche.WillConfrontPlayer())
            {
                if (dist <= talkRange * 2f) return NpcState.Confront;
                if (_psyche.role == NpcRole.Guard) return NpcState.Alarm;
                return NpcState.Defend;
            }

            if (dist <= talkRange)
            {
                if (_psyche.RefusesTrade() && _psyche.role == NpcRole.Trader) return NpcState.RefuseTrade;
                if (_psyche.WillHelpPlayer()) return NpcState.Help;
                return NpcState.Talk;
            }

            if (eval <= -35f && _psyche.traits.courage < 0.6f) return NpcState.Alarm;
            return NpcState.Work;
        }

        private void SetState(NpcState next)
        {
            State = next;
            _stateTimer = 4f;
            if (_agent != null)
                _agent.speed = (next == NpcState.Flee || next == NpcState.Hunt) ? runSpeed : walkSpeed;
            Gesture(next switch
            {
                NpcState.Talk => "Wave",
                NpcState.Help => "OfferHelp",
                NpcState.Flee => "Panic",
                NpcState.Alarm => "Shout",
                NpcState.Confront => "Point",
                NpcState.RefuseTrade => "Refuse",
                _ => null
            });
        }

        /// <summary>Plays a gesture animation trigger if an Animator exists.</summary>
        public void Gesture(string trigger)
        {
            if (_animator != null && !string.IsNullOrEmpty(trigger))
                _animator.SetTrigger(trigger);
        }

        private void TickWork()
        {
            if (workPoints == null || workPoints.Length == 0) return;
            var target = workPoints[_workIndex % workPoints.Length];
            if (target == null) { _workIndex++; return; }
            MoveTo(target.position);
            if (Vector3.Distance(transform.position, target.position) < 1f)
            {
                Gesture("Work");
                if (_stateTimer <= 0f) { _workIndex++; _stateTimer = workPauseSeconds; }
            }
        }

        private void TickTalk()
        {
            FacePlayer();
            if (_agent != null) _agent.isStopped = true;
        }

        private void TickHelp()
        {
            FacePlayer();
            if (_agent != null) _agent.isStopped = true;
            if (_psyche == null) return;

            // Medic heals a clean player +25 HP.
            if (_psyche.role == NpcRole.Medic && _healTimer <= 0f
                && _psyche.PerceivedFatePath() == "Clean"
                && CoreBridge.GetHealth() < CoreBridge.GetMaxHealth())
            {
                CoreBridge.HealPlayer(healAmount);
                _healTimer = healCooldown;
                Gesture("Heal");
                _psyche.gratitude = Mathf.Clamp01(_psyche.gratitude + 0.05f);
            }
            // Others share food with a clean, hungry player.
            else if (_healTimer <= 0f && CoreBridge.GetHunger() < 30f)
            {
                CoreBridge.AddResource("Food", 1);
                _healTimer = healCooldown;
                Gesture("OfferHelp");
            }
        }

        private void TickFlee()
        {
            if (_player == null) return;
            Vector3 away = (transform.position - _player.position).normalized;
            MoveTo(transform.position + away * fleeDistance);
        }

        private void TickAlarm()
        {
            FacePlayer();
            Gesture("Shout");
            // Spread the alarm: nearby guards/NPCs learn a rumour immediately.
            var others = FindObjectsOfType<NPCPsychology>();
            foreach (var o in others)
            {
                if (o == null || o == _psyche) continue;
                if (Vector3.Distance(transform.position, o.transform.position) <= 20f)
                    o.HearRumour("Alarm", -3f, 0.6f);
            }
            if (_stateTimer <= 0f) SetState(NpcState.Defend);
        }

        private void TickConfront()
        {
            FacePlayer();
            if (PlayerDistance() <= attackRange && _attackTimer <= 0f)
            {
                _attackTimer = attackCooldown;
                CoreBridge.DamagePlayer(attackDamage);
                Gesture("Strike");
            }
            else if (PlayerDistance() > attackRange)
            {
                MoveTo(_player.position);
            }
        }

        private void TickDefend()
        {
            // Hold position near home, weapon ready, do not chase.
            if (Vector3.Distance(transform.position, _homePosition) > 2f)
                MoveTo(_homePosition);
            FacePlayer();
            if (PlayerDistance() <= attackRange && _attackTimer <= 0f)
            {
                _attackTimer = attackCooldown;
                CoreBridge.DamagePlayer(attackDamage);
                Gesture("Strike");
            }
        }

        private void TickHunt()
        {
            if (_player == null) return;
            MoveTo(_player.position);
            if (PlayerDistance() <= attackRange && _attackTimer <= 0f)
            {
                _attackTimer = attackCooldown;
                CoreBridge.DamagePlayer(attackDamage * 1.4f);
                Gesture("Strike");
            }
            // Bounty claimed if the player is downed nearby (handled by Core);
            // here we just keep hunting while the bounty stands.
            if (ReputationSystem.Instance != null && !ReputationSystem.Instance.HasBounty("Marcus"))
                SetState(NpcState.Work);
        }

        private void TickRefuseTrade()
        {
            FacePlayer();
            if (_agent != null) _agent.isStopped = true;
            Gesture("Refuse");
        }

        private void FacePlayer()
        {
            if (_player == null) return;
            Vector3 look = _player.position - transform.position;
            look.y = 0f;
            if (look.sqrMagnitude > 0.01f)
                transform.rotation = Quaternion.Slerp(transform.rotation, Quaternion.LookRotation(look), Time.deltaTime * 5f);
        }

        private void MoveTo(Vector3 destination)
        {
            if (_agent == null || !_agent.isOnNavMesh) return;
            _agent.isStopped = false;
            if (NavMesh.SamplePosition(destination, out var hit, 4f, NavMesh.AllAreas))
                _agent.SetDestination(hit.position);
        }

        public void TakeDamage(float amount, bool fromPlayer = true)
        {
            if (!IsAlive) return;
            Health -= amount;
            if (_psyche != null && fromPlayer)
            {
                _psyche.WitnessDeed("AttackNPC", -6f);
                _psyche.fear = Mathf.Clamp01(_psyche.fear + 0.4f);
                _psyche.anger = Mathf.Clamp01(_psyche.anger + 0.4f);
            }
            if (Health <= 0f)
            {
                if (fromPlayer)
                {
                    CoreBridge.ReportDeedToFate("KillNPC", 1f);
                    NeonCoreClient.Instance?.ReportDeed("KillNPC", CoreBridge.GetCurrentRegionName(), 1f, "NPC killed: " + (_psyche != null ? _psyche.npcId : "?"));
                    ReputationSystem.Instance?.ReportDeedWitnessed("KillNPC", -10f, transform.position, CoreBridge.GetCurrentRegionName());
                }
                Gesture("Die");
                if (_agent != null) _agent.enabled = false;
                // Rozkład ciała: ciało NPC zostaje w świecie; pochówek = czyn czysty, ograbienie przy świadkach = winny.
                LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "NPC", fromPlayer ? "Marcus" : null);
                Destroy(gameObject, 3f);
                return;
            }
            SetState(_psyche != null && _psyche.WillConfrontPlayer() ? NpcState.Confront : NpcState.Flee);
        }

        /// <summary>Dialogue line for UI interaction prompts.</summary>
        public string CurrentDialogue() => _psyche != null ? _psyche.GetDialogueLine() : "...";
    }
}
