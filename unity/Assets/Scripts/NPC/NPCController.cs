// Last Neon — NPCController: drives an NPC through work/talk/help/flee/
// alarm/confront/defend/hunt/refuse-trade/captured states based on NPCPsychology.
// Medics heal clean players for +25 HP. Gestures go through Animator triggers.
// PELNA WOLNOSC ZABIJANIA: kazdy NPC moze zginac (brak nietykalnych). Smierc ma
// konsekwencje (NpcDeathConsequences); samoobrona gracza oceniana lagodniej;
// ciche zabojstwo bez swiadkow nie zostawia plotki, ale NEON (karma) zna prawde.
using UnityEngine;
using UnityEngine.AI;
using LastNeon.NEON;

namespace LastNeon.NPC
{
    public enum NpcState
    {
        Work, Talk, Help, Flee, Alarm, Confront, Defend, Hunt, RefuseTrade, Captured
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
        public bool IsCaptured { get; private set; }

        // Atrybucja smierci: samoobrona, skradanie, trucizna.
        private float _lastAttackedPlayerAt = -100f;
        private bool _lastHitWasStealth;
        private bool _poisonedByPlayer;

        /// <summary>Czy NPC ostatnio atakowal gracza (zabojstwo = samoobrona).</summary>
        public bool WasHostileToPlayer => Time.time - _lastAttackedPlayerAt < 25f
            || State == NpcState.Hunt || State == NpcState.Confront;

        public void MarkStealthHit() { _lastHitWasStealth = true; }
        public void MarkPoisonedByPlayer(bool byPlayer) { _poisonedByPlayer = byPlayer; }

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
            // Martwi/pojmami NPC nie wracaja po wczytaniu zapisu (puste domy zostaja puste).
            if (_psyche != null && NpcDeathConsequences.Instance != null && NpcDeathConsequences.Instance.IsNpcGone(_psyche.npcId))
            {
                Health = 0f;
                Destroy(gameObject);
            }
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
                case NpcState.Captured: TickCaptured(); break;
            }

            if (_animator != null && _agent != null)
                _animator.SetFloat("Speed", _agent.velocity.magnitude);
        }

        private float PlayerDistance() =>
            _player == null ? float.MaxValue : Vector3.Distance(transform.position, _player.position);

        private bool PlayerVisible()
        {
            if (_player == null) return false;
            // Skradanie zmniejsza zasieg wykrycia (kontrakty zabojcow, ciche zabojstwa).
            float range = noticeRange;
            LastNeon.Player.PlayerController pc = _player.GetComponent<LastNeon.Player.PlayerController>();
            if (pc != null) range *= pc.StealthFactor;
            if (PlayerDistance() > range) return false;
            Vector3 dir = _player.position + Vector3.up - (transform.position + Vector3.up);
            if (Physics.Raycast(transform.position + Vector3.up, dir.normalized, out var hit, dir.magnitude))
                return hit.transform == _player || hit.transform.IsChildOf(_player);
            return true;
        }

        private NpcState DecideState()
        {
            if (IsCaptured) return NpcState.Captured;
            if (_psyche == null || !PlayerVisible())
                return State == NpcState.Hunt ? NpcState.Hunt : NpcState.Work;

            float dist = PlayerDistance();
            float eval = _psyche.PlayerEvaluation;

            // Bounty hunters hunt players with an active bounty (gildia chroni swoich w kryjowkach).
            if (_psyche.role == NpcRole.BountyHunter && ReputationSystem.Instance != null
                && ReputationSystem.Instance.HasBounty("Marcus"))
            {
                LastNeon.Quests.ContractSystem contracts = LastNeon.Quests.ContractSystem.Instance;
                bool guildProtected = contracts != null && _player != null && contracts.IsPlayerGuildProtected(_player.position);
                if (!guildProtected) return NpcState.Hunt;
            }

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
                DamagePlayerTracked(attackDamage);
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
                DamagePlayerTracked(attackDamage);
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
                DamagePlayerTracked(attackDamage * 1.4f);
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

        private void TickCaptured()
        {
            // Pojmany podaza za lowca (dostarczenie do portu/straz).
            if (_player == null) return;
            if (PlayerDistance() > 3f) MoveTo(_player.position);
            else if (_agent != null) _agent.isStopped = true;
            FacePlayer();
        }

        /// <summary>Pojmanie zywcem (kontrakt lowcy): NPC przestaje walczyc i podaza za graczem.</summary>
        public bool Capture()
        {
            if (!IsAlive || IsCaptured) return false;
            if (Health > maxHealth * 0.35f) return false; // trzeba najpierw oslabic cel
            IsCaptured = true;
            SetState(NpcState.Captured);
            Gesture("Surrender");
            if (_psyche != null)
            {
                _psyche.fear = Mathf.Clamp01(_psyche.fear + 0.5f);
                _psyche.anger = Mathf.Clamp01(_psyche.anger + 0.3f);
            }
            return true;
        }

        private void DamagePlayerTracked(float damage)
        {
            _lastAttackedPlayerAt = Time.time; // atrybucja samoobrony gracza
            CoreBridge.DamagePlayer(damage);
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
            // Pelna wolnosc zabijania: zaden NPC nie jest nietykalny (takze handlarze, medycy, starsi).
            Health -= amount;
            if (_psyche != null && fromPlayer)
            {
                _psyche.WitnessDeed("AttackNPC", -6f);
                _psyche.fear = Mathf.Clamp01(_psyche.fear + 0.4f);
                _psyche.anger = Mathf.Clamp01(_psyche.anger + 0.4f);
            }
            if (Health <= 0f)
            {
                Die(fromPlayer);
                return;
            }
            _lastHitWasStealth = false; // przezyty atak z ukrycia przestaje byc cichy (NPC krzyczy)
            SetState(_psyche != null && _psyche.WillConfrontPlayer() ? NpcState.Confront : NpcState.Flee);
        }

        private void Die(bool fromPlayer)
        {
            bool selfDefense = fromPlayer && WasHostileToPlayer;
            bool poisoned = _poisonedByPlayer;
            // Ciche zabojstwo: brak swiadkow = brak plotki i nagrody od ludzi (karma NEON-a i tak wraca).
            bool killerKnown = false;
            if (fromPlayer && ReputationSystem.Instance != null)
                killerKnown = ReputationSystem.Instance.HasWitnessNear(transform.position, gameObject);
            if (_lastHitWasStealth && !killerKnown) killerKnown = false;

            if (fromPlayer)
            {
                LastNeon.Player.FateSystem fate = FindObjectOfType<LastNeon.Player.FateSystem>();
                if (fate != null)
                {
                    if (selfDefense) fate.CommitDeed(LastNeon.Core.DeedType.KillInSelfDefense, "Samoobrona: " + (_psyche != null ? _psyche.npcId : "?"));
                    else if (poisoned) fate.CommitDeed(LastNeon.Core.DeedType.PoisonKill, "Trucizna: " + (_psyche != null ? _psyche.npcId : "?"));
                    else fate.CommitDeed(LastNeon.Core.DeedType.KillInnocent, "Zabójstwo NPC: " + (_psyche != null ? _psyche.npcId : "?"));
                }
                else
                {
                    CoreBridge.ReportDeedToFate(selfDefense ? "SelfDefense" : "KillNPC", 1f);
                }
                NeonCoreClient.Instance?.ReportDeed(selfDefense ? "KillInSelfDefense" : poisoned ? "PoisonKill" : "KillNPC",
                    CoreBridge.GetCurrentRegionName(), 1f,
                    "NPC killed: " + (_psyche != null ? _psyche.npcId : "?") + (killerKnown ? " (świadkowie)" : " (bez świadków)"));
                // Zadanie Kill na NPC (questy/kontrakty licza osobno w Consequence/ContractSystem).
                LastNeon.Quests.QuestSystem.Instance?.ReportProgress(LastNeon.Quests.ObjectiveType.Kill, "NPC", 1);
            }

            Gesture("Die");
            if (_agent != null) _agent.enabled = false;
            // Rozklad ciala: cialo NPC zostaje w swiecie 30 min - 3 h; pochowek = czyn czysty, ograbienie przy swiadkach = winny.
            LastNeon.World.CorpseSystem.SpawnCorpse(transform.position, "NPC", fromPlayer ? "Marcus" : null);
            // Konsekwencje: puste domy, zamkniete sklepy, zaloba, plotka/nagroda, zadania, kontrakty.
            if (_psyche != null)
            {
                NpcDeathConsequences consequences = NpcDeathConsequences.Instance;
                if (consequences == null)
                {
                    GameObject go = new GameObject("NpcDeathConsequences");
                    consequences = go.AddComponent<NpcDeathConsequences>();
                }
                consequences.OnNpcKilled(_psyche, fromPlayer, killerKnown, selfDefense, poisoned);
            }
            Destroy(gameObject, 3f);
        }

        /// <summary>Dialogue line for UI interaction prompts.</summary>
        public string CurrentDialogue() => _psyche != null ? _psyche.GetDialogueLine() : "...";
    }
}
