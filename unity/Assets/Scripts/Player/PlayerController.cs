// Last Neon - PlayerController.cs
// CharacterController: ruch, sprint (zuzywa energie), skok, interakcja, atak bronia
// (WeaponSystem), zaklecie, skradanie (kontrakty zabojcow), plywanie i nurkowanie
// (archipelag: zasoby pod woda), mokry gracz (zimno po wyjsciu z wody).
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

        [Header("Skradanie / woda")]
        public float sneakSpeedFactor = 0.45f;
        public float swimSpeed = 2.4f;
        public float oxygenSeconds = 15f;
        public float wetDrySeconds = 90f;

        /// <summary>Czy gracz sie skrada (Ctrl/C): wolniej, trudniej wykryc, ataki z ukrycia.</summary>
        public bool IsSneaking { get; private set; }
        /// <summary>Mnoznik zasiegu wykrycia przez NPC (skradanie = 0,45).</summary>
        public float StealthFactor { get { return IsSneaking ? 0.45f : 1f; } }
        /// <summary>Czy gracz plywa w morzu/jeziorze (bez lodzi).</summary>
        public bool IsSwimming { get; private set; }
        /// <summary>Czy gracz jest pod woda (nurkowanie).</summary>
        public bool IsUnderwater { get; private set; }
        /// <summary>Pozostaly czas mokrosci po wyjsciu z wody (zimno w niskiej temperaturze).</summary>
        public float WetTimer { get; private set; }

        private float _oxygenTimer;
        private WeaponSystem _weapons;
        private BoatTravel _boat;

        private void Awake()
        {
            _controller = GetComponent<CharacterController>();
            _stats = GetComponent<SurvivalStats>();
            _cameraRig = GetComponentInChildren<CameraRig>(true);
            if (_cameraRig == null) _cameraRig = FindObjectOfType<CameraRig>();
            _progression = GetComponent<Progression>();
            _weapons = GetComponent<WeaponSystem>();
            _boat = GetComponent<BoatTravel>();
            _oxygenTimer = oxygenSeconds;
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

            // Skradanie (Ctrl/C): ciche kontrakty zabojcow, ataki z ukrycia.
            IsSneaking = Input.GetKey(KeyCode.LeftControl) || Input.GetKey(KeyCode.C);

            UpdateWaterState();
            if (IsSwimming)
            {
                HandleSwimming(move);
                return;
            }

            bool wantsSprint = Input.GetKey(KeyCode.LeftShift) && move.sqrMagnitude > 0.01f && !IsSneaking;
            IsSprinting = wantsSprint && _stats != null && _stats.Energy > 1f;
            if (IsSprinting) _stats.TrySpendEnergy(sprintEnergyPerSecond * Time.deltaTime);

            float speed = IsSprinting ? sprintSpeed : walkSpeed;
            if (IsSneaking) speed *= sneakSpeedFactor;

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
            TickWetness();
        }

        /// <summary>Wykrycie wody: teren pod poziomem morza i gracz przy powierzchni (bez lodzi).</summary>
        private void UpdateWaterState()
        {
            bool onBoat = _boat != null && (_boat.IsOnBoat || _boat.IsSailing);
            float terrainHeight = LastNeon.World.TerrainBiomes.SampleHeight(BiomeType.Lowland,
                new Vector2(transform.position.x, transform.position.z), 20261213);
            bool inWater = !onBoat && terrainHeight < -0.3f && transform.position.y <= WorldConstants.SeaLevelMeters + 0.8f;
            IsSwimming = inWater;
            IsUnderwater = inWater && transform.position.y < WorldConstants.SeaLevelMeters - 0.6f;
            if (inWater) WetTimer = wetDrySeconds;
        }

        /// <summary>Plywanie i nurkowanie: wypornosc, tlen, zasoby pod woda (dno morza).</summary>
        private void HandleSwimming(Vector3 move)
        {
            float surfaceY = WorldConstants.SeaLevelMeters - 0.35f;
            LastNeon.Graphics.WaterSystem water = FindObjectOfType<LastNeon.Graphics.WaterSystem>();
            if (water != null) surfaceY += water.GetWaveHeightAt(transform.position) * 0.4f;

            bool diving = Input.GetKey(KeyCode.LeftControl) || Input.GetKey(KeyCode.C);
            float targetY = diving ? transform.position.y - 1.2f * Time.deltaTime : surfaceY;
            if (Input.GetButton("Jump")) targetY = surfaceY + 0.4f; // wynurzanie / wyjscie na brzeg

            Vector3 velocity = move * swimSpeed;
            velocity.y = (targetY - transform.position.y) * 3f;
            _controller.Move(velocity * Time.deltaTime);

            if (move.sqrMagnitude > 0.01f && (_cameraRig == null || _cameraRig.Mode != CameraMode.FirstPerson))
            {
                Quaternion look = Quaternion.LookRotation(move, Vector3.up);
                transform.rotation = Quaternion.Slerp(transform.rotation, look, turnSpeed * Time.deltaTime);
            }

            // Tlen: pod woda odlicza sie; brak tlenu rani.
            if (IsUnderwater)
            {
                _oxygenTimer -= Time.deltaTime;
                if (_oxygenTimer <= 0f && _stats != null) _stats.ApplyDamage(3f * Time.deltaTime);
            }
            else
            {
                _oxygenTimer = Mathf.Min(oxygenSeconds, _oxygenTimer + Time.deltaTime * 4f);
            }
            if (_stats != null) _stats.TrySpendEnergy(2f * Time.deltaTime); // plywanie kosztuje energie
        }

        /// <summary>Mokry gracz: zimno po wyjsciu z wody; ognisko suszy szybciej.</summary>
        private void TickWetness()
        {
            if (WetTimer <= 0f) return;
            float dryRate = 1f;
            BuildingPiece[] pieces = FindObjectsOfType<BuildingPiece>();
            for (int i = 0; i < pieces.Length; i++)
            {
                if (pieces[i] != null && pieces[i].pieceType == BuildingPieceType.Campfire && !pieces[i].IsCollapsed
                    && Vector3.Distance(transform.position, pieces[i].transform.position) < 4f)
                {
                    dryRate = 4f;
                    break;
                }
            }
            WetTimer = Mathf.Max(0f, WetTimer - Time.deltaTime * dryRate);
            LastNeon.World.WeatherSystem weather = FindObjectOfType<LastNeon.World.WeatherSystem>();
            if (weather != null && weather.CurrentTemperatureC < 5f && _stats != null)
                _stats.ApplyDamage(0.3f * Time.deltaTime); // wychlodzenie mokrego gracza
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
            // Kariery: G = pojmanie celu kontraktu, H = oddanie pojmanego w porcie, X = zatrucie jedzenia NPC.
            if (Input.GetKeyDown(KeyCode.G))
                LastNeon.Quests.ContractSystem.Instance?.TryCaptureNearest();
            if (Input.GetKeyDown(KeyCode.H))
                LastNeon.Quests.ContractSystem.Instance?.TryDeliverCaptured();
            if (Input.GetKeyDown(KeyCode.X)) TryPoisonNearestNpcFood();
        }

        private void TryPoisonNearestNpcFood()
        {
            PoisonSystem poison = GetComponent<PoisonSystem>();
            if (poison == null || !IsSneaking) return;
            LastNeon.NPC.NPCController[] npcs = FindObjectsOfType<LastNeon.NPC.NPCController>();
            for (int i = 0; i < npcs.Length; i++)
            {
                if (npcs[i] == null || !npcs[i].IsAlive) continue;
                if (Vector3.Distance(transform.position, npcs[i].transform.position) <= 4f)
                {
                    poison.TryPoisonNpcFood(npcs[i]);
                    return;
                }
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

        /// <summary>Atak (LPM): bron z WeaponSystem (biala/dystansowa/magiczna) albo piesc bez broni.</summary>
        public void Attack()
        {
            if (_weapons == null) _weapons = GetComponent<WeaponSystem>();
            if (_weapons != null && _weapons.Equipped != null)
            {
                if (OnAttacked != null) OnAttacked.Invoke();
                _weapons.PerformAttack(transform.position + Vector3.up * 1.4f, transform.forward);
                return;
            }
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

        /// <summary>Zaklecie (PPM / Q): kostur/artefakt z WeaponSystem albo zaklecie bazowe. Runomanta silniejszy.</summary>
        public void CastSpell()
        {
            if (_weapons == null) _weapons = GetComponent<WeaponSystem>();
            if (_weapons != null && _weapons.EquippedDefinition != null
                && _weapons.EquippedDefinition.category == WeaponCategory.Magic)
            {
                if (OnCastSpell != null) OnCastSpell.Invoke();
                _weapons.PerformAttack(transform.position + Vector3.up * 1.5f, transform.forward);
                return;
            }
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
