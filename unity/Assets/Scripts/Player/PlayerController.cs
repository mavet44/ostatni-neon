// Last Neon - PlayerController.cs
// CharacterController: ruch, sprint (zuzywa energie), skok, interakcja, atak, zaklecie.
// Klasyczny Input (Unity 2022/2023 LTS). Ruch wzgledem CameraRig.
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    [RequireComponent(typeof(CharacterController))]
    [RequireComponent(typeof(SurvivalStats))]
    public class PlayerController : MonoBehaviour
    {
        [Header("Ruch")]
        public float walkSpeed = 4.5f;
        public float sprintSpeed = 7.5f;
        public float sprintEnergyPerSecond = 12f;
        public float jumpHeight = 1.4f;
        public float gravity = -20f;
        public float turnSpeed = 12f;

        [Header("Walka / interakcja")]
        public float interactRange = 3f;
        public float attackRange = 2.2f;
        public float attackDamage = 12f;
        public float attackCooldown = 0.5f;
        public float spellManaCost = 15f;
        public float spellDamage = 20f;
        public float spellRange = 18f;
        public float spellCooldown = 1.0f;
        public LayerMask interactMask = ~0;
        public LayerMask combatMask = ~0;

        public event Action OnAttacked;
        public event Action OnCastSpell;
        public event Action<GameObject> OnInteracted;

        private CharacterController _controller;
        private SurvivalStats _stats;
        private CameraRig _cameraRig;
        private Progression _progression;
        private float _verticalVelocity;
        private float _attackTimer;
        private float _spellTimer;

        public bool IsSprinting { get; private set; }
        public bool IsGrounded { get { return _controller != null && _controller.isGrounded; } }

        private void Awake()
        {
            _controller = GetComponent<CharacterController>();
            _stats = GetComponent<SurvivalStats>();
            _cameraRig = GetComponentInChildren<CameraRig>(true);
            if (_cameraRig == null) _cameraRig = FindObjectOfType<CameraRig>();
            _progression = GetComponent<Progression>();
        }

        private void Update()
        {
            if (GameManager.Instance != null && GameManager.Instance.State != GameState.Playing) return;
            if (_stats != null && !_stats.IsAlive) return;

            _attackTimer -= Time.deltaTime;
            _spellTimer -= Time.deltaTime;

            HandleMovement();
            HandleActions();
        }

        private void HandleMovement()
        {
            float h = Input.GetAxisRaw("Horizontal");
            float v = Input.GetAxisRaw("Vertical");

            Vector3 forward = _cameraRig != null ? _cameraRig.GetMoveForward() : transform.forward;
            Vector3 right = _cameraRig != null ? _cameraRig.GetMoveRight() : transform.right;
            Vector3 move = (right * h + forward * v);
            if (move.sqrMagnitude > 1f) move.Normalize();

            bool wantsSprint = Input.GetKey(KeyCode.LeftShift) && move.sqrMagnitude > 0.01f;
            IsSprinting = wantsSprint && _stats != null && _stats.Energy > 1f;
            if (IsSprinting) _stats.TrySpendEnergy(sprintEnergyPerSecond * Time.deltaTime);

            float speed = IsSprinting ? sprintSpeed : walkSpeed;

            if (_controller.isGrounded)
            {
                _verticalVelocity = -1f;
                if (Input.GetButtonDown("Jump"))
                    _verticalVelocity = Mathf.Sqrt(jumpHeight * -2f * gravity);
            }
            _verticalVelocity += gravity * Time.deltaTime;

            Vector3 velocity = move * speed;
            velocity.y = _verticalVelocity;
            _controller.Move(velocity * Time.deltaTime);

            if (move.sqrMagnitude > 0.01f && (_cameraRig == null || _cameraRig.Mode != CameraMode.FirstPerson))
            {
                Quaternion look = Quaternion.LookRotation(move, Vector3.up);
                transform.rotation = Quaternion.Slerp(transform.rotation, look, turnSpeed * Time.deltaTime);
            }
        }

        private void HandleActions()
        {
            if (Input.GetKeyDown(KeyCode.E)) Interact();
            if (Input.GetMouseButtonDown(0)) Attack();
            if (Input.GetMouseButtonDown(1) || Input.GetKeyDown(KeyCode.Q)) CastSpell();
            if (Input.GetKeyDown(KeyCode.F))
            {
                Inventory inv = GetComponent<Inventory>();
                if (inv != null) inv.UseSelected();
            }
        }

        /// <summary>Interakcja (E): najblizszy IInteractable w zasiegu, inaczej obiekt zniszczalny.</summary>
        public void Interact()
        {
            Ray ray = new Ray(transform.position + Vector3.up, transform.forward);
            RaycastHit hit;
            if (Physics.Raycast(ray, out hit, interactRange, interactMask))
            {
                IInteractable interactable = hit.collider.GetComponentInParent<IInteractable>();
                if (interactable != null)
                {
                    interactable.Interact(gameObject);
                    if (OnInteracted != null) OnInteracted.Invoke(hit.collider.gameObject);
                    return;
                }
            }
            // Fallback: najblizszy obiekt w promieniu (np. skrzynia / ognisko bez raycasta).
            Collider[] near = Physics.OverlapSphere(transform.position, interactRange, interactMask);
            for (int i = 0; i < near.Length; i++)
            {
                IInteractable interactable = near[i].GetComponentInParent<IInteractable>();
                if (interactable != null)
                {
                    interactable.Interact(gameObject);
                    if (OnInteracted != null) OnInteracted.Invoke(near[i].gameObject);
                    return;
                }
            }
        }

        /// <summary>Atak wrecz (LPM): obrazenia celowi z IDamageable, niszczenie obiektow bez XP.</summary>
        public void Attack()
        {
            if (_attackTimer > 0f) return;
            _attackTimer = attackCooldown;
            if (OnAttacked != null) OnAttacked.Invoke();

            float dmg = attackDamage;
            if (_progression != null && _progression.HasClass(PlayerClass.Wojownik)) dmg *= 1.3f;

            Ray ray = new Ray(transform.position + Vector3.up, transform.forward);
            RaycastHit hit;
            if (Physics.Raycast(ray, out hit, attackRange, combatMask))
            {
                ApplyDamageTo(hit.collider.gameObject, dmg);
            }
        }

        /// <summary>
        /// Zadaj obrazenia celowi: najpierw IDamageable, potem refleksyjnie TakeDamage
        /// innych torow (NPC: (float,bool), wilk: (float,Vector3), golem: (float)).
        /// </summary>
        public bool ApplyDamageTo(GameObject targetObject, float damage)
        {
            if (targetObject == null) return false;
            IDamageable damageable = targetObject.GetComponentInParent<IDamageable>();
            if (damageable != null)
            {
                damageable.TakeDamage(damage, gameObject);
                return true;
            }
            MonoBehaviour[] behaviours = targetObject.GetComponentsInParent<MonoBehaviour>();
            for (int i = 0; i < behaviours.Length; i++)
            {
                if (behaviours[i] == null) continue;
                if (TryInvokeTakeDamage(behaviours[i], damage)) return true;
            }
            return false;
        }

        private bool TryInvokeTakeDamage(MonoBehaviour behaviour, float damage)
        {
            try
            {
                System.Reflection.MethodInfo[] methods = behaviour.GetType().GetMethods(
                    System.Reflection.BindingFlags.Public | System.Reflection.BindingFlags.Instance);
                for (int i = 0; i < methods.Length; i++)
                {
                    if (methods[i].Name != "TakeDamage") continue;
                    System.Reflection.ParameterInfo[] ps = methods[i].GetParameters();
                    if (ps.Length == 1 && ps[0].ParameterType == typeof(float))
                    {
                        methods[i].Invoke(behaviour, new object[] { damage });
                        return true;
                    }
                    if (ps.Length == 2 && ps[0].ParameterType == typeof(float) && ps[1].ParameterType == typeof(Vector3))
                    {
                        methods[i].Invoke(behaviour, new object[] { damage, transform.position });
                        return true;
                    }
                    if (ps.Length == 2 && ps[0].ParameterType == typeof(float) && ps[1].ParameterType == typeof(bool))
                    {
                        methods[i].Invoke(behaviour, new object[] { damage, true });
                        return true;
                    }
                }
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] TakeDamage refleksja: " + ex.Message);
            }
            return false;
        }

        /// <summary>Zaklecie (PPM / Q): koszt many, obrazenia dystansowe. Runomanta silniejszy.</summary>
        public void CastSpell()
        {
            if (_spellTimer > 0f) return;
            if (_stats == null || !_stats.TrySpendMana(spellManaCost)) return;
            _spellTimer = spellCooldown;
            if (OnCastSpell != null) OnCastSpell.Invoke();

            float dmg = spellDamage;
            if (_progression != null && _progression.HasClass(PlayerClass.Runomanta)) dmg *= 1.4f;
            if (_progression != null && _progression.HasClass(PlayerClass.Technik)) dmg *= 1.15f;

            Vector3 origin = transform.position + Vector3.up * 1.5f;
            Ray ray = new Ray(origin, transform.forward);
            RaycastHit hit;
            if (Physics.Raycast(ray, out hit, spellRange, combatMask))
            {
                ApplyDamageTo(hit.collider.gameObject, dmg);
            }
        }
    }

    /// <summary>Obiekt, z ktorym gracz wchodzi w interakcje klawiszem E.</summary>
    public interface IInteractable
    {
        void Interact(GameObject user);
        string InteractionPrompt { get; }
    }

    /// <summary>Obiekt / istota przyjmujaca obrazenia (atak, zaklecie, trzesienie).</summary>
    public interface IDamageable
    {
        void TakeDamage(float amount, GameObject source);
    }
}
