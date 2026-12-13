// Last Neon - WeaponSystem.cs
// SYSTEM BRONI: biala (topory, maczety, wlocznie, mloty), dystansowa (luki, kusze,
// bron palna postapo ze zlomu), magiczna/runy (kostury runiczne, artefakty).
// Crafting i ulepszanie (poziomy 0-5, zlom/drewno/runy/odlamki neonu), amunicja
// (strzaly, belty, naboje - crafting i zuzycie), zywioly: ogien podpala, woda
// spowalnia i moczy, neon rani magicznie i swieci. Integracja z klasami
// (Lowca luki, Wojownik biala, Runomanta runy, Technik palna), hotbarem i craftingiem.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    [Serializable]
    public class WeaponDefinition
    {
        public string id;
        public string displayName;
        public WeaponCategory category;
        public float baseDamage;
        public float range;
        public float cooldownSeconds;
        public AmmoType ammoType;
        public ElementType element;
        public PlayerClass preferredClass;   // klasa z bonusem (nie twarda blokada)
        public float manaCost;               // bron magiczna
        public int requiredLevel;
        public ResourceType[] craftTypes;
        public int[] craftAmounts;
        public string description;
    }

    [Serializable]
    public class OwnedWeapon
    {
        public string weaponId;
        public int upgradeLevel;             // 0..5 (+12% obrazen / poziom)
        public ElementType infusedElement;   // zywiol dodany przy ulepszeniu >= 3
        public float durability = 100f;      // 0 = bron zepsuta (naprawa za zlom)
    }

    /// <summary>Wspolna dystrybucja obrazen (IDamageable + refleksyjne TakeDamage innych torow).</summary>
    public static class CombatDamage
    {
        /// <summary>
        /// Zadaj obrazenia celowi. fromPlayer=true dla atakow gracza (atrybucja zabojstw);
        /// sourceObject = atakujacy (np. gracz) - destrukcja szuka na nim Inventory po zasoby.
        /// </summary>
        public static bool Apply(GameObject targetObject, float damage, Vector3 sourcePosition, bool fromPlayer = true, GameObject sourceObject = null)
        {
            if (targetObject == null || damage <= 0f) return false;
            IDamageable damageable = targetObject.GetComponentInParent<IDamageable>();
            if (damageable != null)
            {
                GameObject source = sourceObject;
                if (source == null && fromPlayer)
                {
                    PlayerController player = UnityEngine.Object.FindObjectOfType<PlayerController>();
                    source = player != null ? player.gameObject : null;
                }
                damageable.TakeDamage(damage, source);
                return true;
            }
            MonoBehaviour[] behaviours = targetObject.GetComponentsInParent<MonoBehaviour>();
            for (int i = 0; i < behaviours.Length; i++)
            {
                if (behaviours[i] == null) continue;
                if (TryInvokeTakeDamage(behaviours[i], damage, sourcePosition, fromPlayer)) return true;
            }
            return false;
        }

        private static bool TryInvokeTakeDamage(MonoBehaviour behaviour, float damage, Vector3 sourcePosition, bool fromPlayer)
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
                        methods[i].Invoke(behaviour, new object[] { damage, sourcePosition });
                        return true;
                    }
                    if (ps.Length == 2 && ps[0].ParameterType == typeof(float) && ps[1].ParameterType == typeof(bool))
                    {
                        methods[i].Invoke(behaviour, new object[] { damage, fromPlayer });
                        return true;
                    }
                }
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] CombatDamage: " + ex.Message);
            }
            return false;
        }
    }

    /// <summary>
    /// Efekty zywiolow i trucizny na celu: podpalenie (DoT ognia), mokro/spowolnienie (woda),
    /// poswiata neonu (obrazenia magiczne), trucizna (DoT z atrybucja gracza).
    /// Komponent doklejany dynamicznie do celu przy trafieniu.
    /// </summary>
    public class StatusEffectReceiver : MonoBehaviour
    {
        public float burnSeconds;
        public float burnDps;
        public float wetSeconds;
        public float slowMultiplier = 1f;
        public float neonGlowSeconds;
        public float poisonSeconds;
        public float poisonDps;
        public bool poisonedByPlayer;
        /// <summary>Atakujacy zrodlowy efektu (gracz) - atrybucja i zasoby z destrukcji.</summary>
        public GameObject sourceObject;

        private float _tickTimer;
        private UnityEngine.AI.NavMeshAgent _agent;
        private float _baseAgentSpeed = -1f;
        private Renderer _renderer;
        private MaterialPropertyBlock _block;

        public bool IsBurning { get { return burnSeconds > 0f; } }
        public bool IsWet { get { return wetSeconds > 0f; } }
        public bool IsPoisoned { get { return poisonSeconds > 0f; } }

        public static StatusEffectReceiver Ensure(GameObject target)
        {
            if (target == null) return null;
            GameObject root = target.transform.root != null ? target.transform.root.gameObject : target;
            StatusEffectReceiver receiver = root.GetComponent<StatusEffectReceiver>();
            if (receiver == null) receiver = root.AddComponent<StatusEffectReceiver>();
            return receiver;
        }

        public void ApplyElement(ElementType element, float power, bool fromPlayer)
        {
            switch (element)
            {
                case ElementType.Fire:
                    burnSeconds = Mathf.Max(burnSeconds, 3f);
                    burnDps = Mathf.Max(burnDps, power * 0.25f);
                    wetSeconds = 0f; // ogien osusza
                    break;
                case ElementType.Water:
                    wetSeconds = Mathf.Max(wetSeconds, 4f);
                    slowMultiplier = 0.6f;
                    burnSeconds = 0f; // woda gasi ogien
                    break;
                case ElementType.Neon:
                    neonGlowSeconds = Mathf.Max(neonGlowSeconds, 4f);
                    CombatDamage.Apply(gameObject, power * 0.35f, transform.position, fromPlayer, sourceObject); // obrazenia magiczne
                    break;
            }
        }

        public void ApplyPoison(float dps, float seconds, bool fromPlayer)
        {
            poisonDps = Mathf.Max(poisonDps, dps);
            poisonSeconds = Mathf.Max(poisonSeconds, seconds);
            poisonedByPlayer = fromPlayer;
            LastNeon.NPC.NPCController npc = GetComponent<LastNeon.NPC.NPCController>();
            if (npc != null) npc.MarkPoisonedByPlayer(fromPlayer);
        }

        private void Update()
        {
            float dt = Time.deltaTime;
            _tickTimer -= dt;
            if (burnSeconds > 0f) burnSeconds -= dt;
            if (wetSeconds > 0f) { wetSeconds -= dt; if (wetSeconds <= 0f) slowMultiplier = 1f; }
            if (neonGlowSeconds > 0f) neonGlowSeconds -= dt;
            if (poisonSeconds > 0f) poisonSeconds -= dt;

            ApplySlow();
            ApplyGlow();

            if (_tickTimer > 0f) return;
            _tickTimer = 0.5f;
            if (burnSeconds > 0f) CombatDamage.Apply(gameObject, burnDps * 0.5f, transform.position, true, sourceObject);
            if (poisonSeconds > 0f) CombatDamage.Apply(gameObject, poisonDps * 0.5f, transform.position, poisonedByPlayer, sourceObject);
        }

        private void ApplySlow()
        {
            if (_agent == null) _agent = GetComponent<UnityEngine.AI.NavMeshAgent>();
            if (_agent == null) return;
            if (_baseAgentSpeed < 0f) _baseAgentSpeed = _agent.speed;
            _agent.speed = _baseAgentSpeed * slowMultiplier;
        }

        private void ApplyGlow()
        {
            if (_renderer == null) _renderer = GetComponentInChildren<Renderer>();
            if (_renderer == null) return;
            if (_block == null) _block = new MaterialPropertyBlock();
            _renderer.GetPropertyBlock(_block);
            Color emission = neonGlowSeconds > 0f ? new Color(0.2f, 1.4f, 1.7f)
                : burnSeconds > 0f ? new Color(1.6f, 0.6f, 0.15f) : Color.black;
            _block.SetColor("_EmissionColor", emission);
            _renderer.SetPropertyBlock(_block);
        }
    }

    public class WeaponSystem : MonoBehaviour
    {
        [Header("Ulepszenia")]
        public float damageBonusPerUpgrade = 0.12f;  // +12% / poziom (jak Crafting)
        public float durabilityLossPerUse = 0.7f;
        public int repairScrapCost = 3;

        [Header("Klasy")]
        public float preferredClassDamageBonus = 1.25f;
        public float preferredClassCooldownFactor = 0.8f;

        private readonly List<OwnedWeapon> _owned = new List<OwnedWeapon>();
        private readonly Dictionary<AmmoType, int> _ammo = new Dictionary<AmmoType, int>
        {
            { AmmoType.Arrow, 0 }, { AmmoType.Bolt, 0 }, { AmmoType.Bullet, 0 }
        };

        public IReadOnlyList<OwnedWeapon> OwnedWeapons { get { return _owned; } }
        public OwnedWeapon Equipped { get; private set; }
        public event Action<OwnedWeapon> OnWeaponEquipped;
        public event Action<WeaponDefinition> OnWeaponCrafted;
        public event Action<OwnedWeapon> OnWeaponUpgraded;
        public event Action<AmmoType, int> OnAmmoChanged;

        private float _cooldownTimer;
        private Inventory _inventory;
        private Progression _progression;
        private SurvivalStats _stats;

        // ---------- Katalog broni ----------

        public static readonly List<WeaponDefinition> Catalog = new List<WeaponDefinition>
        {
            // --- Biala ---
            new WeaponDefinition { id = "axe_ruin", displayName = "Topór z ruin", category = WeaponCategory.Melee,
                baseDamage = 22f, range = 2.4f, cooldownSeconds = 0.8f, ammoType = AmmoType.None, element = ElementType.None,
                preferredClass = PlayerClass.Wojownik, requiredLevel = 1,
                craftTypes = new[] { ResourceType.Wood, ResourceType.MetalScrap }, craftAmounts = new[] { 3, 2 },
                description = "Ciężki topór ze złomu. Wojownik wyciska z niego najwięcej." },
            new WeaponDefinition { id = "machete_scrap", displayName = "Maczeta złomiarza", category = WeaponCategory.Melee,
                baseDamage = 16f, range = 2.2f, cooldownSeconds = 0.45f, ammoType = AmmoType.None, element = ElementType.None,
                preferredClass = PlayerClass.Zlomiarz, requiredLevel = 1,
                craftTypes = new[] { ResourceType.Wood, ResourceType.MetalScrap }, craftAmounts = new[] { 2, 2 },
                description = "Szybka maczeta do ruin i puszczy." },
            new WeaponDefinition { id = "spear_hunter", displayName = "Włócznia myśliwska", category = WeaponCategory.Melee,
                baseDamage = 18f, range = 3.2f, cooldownSeconds = 0.65f, ammoType = AmmoType.None, element = ElementType.None,
                preferredClass = PlayerClass.Lowca, requiredLevel = 2,
                craftTypes = new[] { ResourceType.Wood, ResourceType.Stone }, craftAmounts = new[] { 4, 1 },
                description = "Długa włócznia Łowcy: zasięg przeciw wilkom i golemom." },
            new WeaponDefinition { id = "hammer_forge", displayName = "Młot kowalski", category = WeaponCategory.Melee,
                baseDamage = 30f, range = 2.2f, cooldownSeconds = 1.1f, ammoType = AmmoType.None, element = ElementType.Fire,
                preferredClass = PlayerClass.Technik, requiredLevel = 3,
                craftTypes = new[] { ResourceType.Wood, ResourceType.MetalScrap, ResourceType.Stone }, craftAmounts = new[] { 3, 5, 2 },
                description = "Młot Technika: wolny, miażdżący, iskrzy ogniem kuźni." },
            new WeaponDefinition { id = "rune_blade", displayName = "Runiczne ostrze", category = WeaponCategory.Melee,
                baseDamage = 26f, range = 2.4f, cooldownSeconds = 0.6f, ammoType = AmmoType.None, element = ElementType.Neon,
                preferredClass = PlayerClass.Runomanta, requiredLevel = 3,
                craftTypes = new[] { ResourceType.MetalScrap, ResourceType.RuneStone }, craftAmounts = new[] { 5, 2 },
                description = "Ostrze ze złomu nasycone runą. Neon rani golemy magicznie." },
            // --- Dystansowa ---
            new WeaponDefinition { id = "bow_hunter", displayName = "Łuk myśliwski", category = WeaponCategory.Ranged,
                baseDamage = 20f, range = 45f, cooldownSeconds = 0.9f, ammoType = AmmoType.Arrow, element = ElementType.None,
                preferredClass = PlayerClass.Lowca, requiredLevel = 1,
                craftTypes = new[] { ResourceType.Wood, ResourceType.Cloth }, craftAmounts = new[] { 5, 1 },
                description = "Łuk Łowcy. Cichy — idealny do skradania i kontraktów." },
            new WeaponDefinition { id = "crossbow_scrap", displayName = "Kusza złomowa", category = WeaponCategory.Ranged,
                baseDamage = 34f, range = 40f, cooldownSeconds = 1.8f, ammoType = AmmoType.Bolt, element = ElementType.None,
                preferredClass = PlayerClass.Technik, requiredLevel = 3,
                craftTypes = new[] { ResourceType.Wood, ResourceType.MetalScrap }, craftAmounts = new[] { 4, 4 },
                description = "Kusza ze złomu: przebija pancerz golemów, wolno przeładowuje." },
            new WeaponDefinition { id = "pistol_postapo", displayName = "Pistolet postapo", category = WeaponCategory.Ranged,
                baseDamage = 28f, range = 35f, cooldownSeconds = 0.5f, ammoType = AmmoType.Bullet, element = ElementType.None,
                preferredClass = PlayerClass.Technik, requiredLevel = 4,
                craftTypes = new[] { ResourceType.MetalScrap, ResourceType.NeonCrystal }, craftAmounts = new[] { 6, 1 },
                description = "Broń palna ze złomu. Głośna: świadkowie usłyszą strzał." },
            new WeaponDefinition { id = "rifle_scrap", displayName = "Karabin złomowy", category = WeaponCategory.Ranged,
                baseDamage = 48f, range = 70f, cooldownSeconds = 1.4f, ammoType = AmmoType.Bullet, element = ElementType.Fire,
                preferredClass = PlayerClass.Technik, requiredLevel = 6,
                craftTypes = new[] { ResourceType.MetalScrap, ResourceType.Wood, ResourceType.NeonCrystal }, craftAmounts = new[] { 10, 4, 2 },
                description = "Karabin postapo z neonowym zapalnikiem: pociski podpalają." },
            // --- Magiczna / runy ---
            new WeaponDefinition { id = "staff_rune", displayName = "Kostur runiczny", category = WeaponCategory.Magic,
                baseDamage = 24f, range = 30f, cooldownSeconds = 0.8f, ammoType = AmmoType.None, element = ElementType.Neon,
                preferredClass = PlayerClass.Runomanta, manaCost = 12f, requiredLevel = 2,
                craftTypes = new[] { ResourceType.Wood, ResourceType.RuneStone }, craftAmounts = new[] { 4, 2 },
                description = "Kostur Runomanty: pociski neonu, poświata i obrażenia magiczne." },
            new WeaponDefinition { id = "staff_fire", displayName = "Kostur ognia", category = WeaponCategory.Magic,
                baseDamage = 26f, range = 28f, cooldownSeconds = 0.9f, ammoType = AmmoType.None, element = ElementType.Fire,
                preferredClass = PlayerClass.Runomanta, manaCost = 14f, requiredLevel = 4,
                craftTypes = new[] { ResourceType.Wood, ResourceType.RuneStone, ResourceType.NeonCrystal }, craftAmounts = new[] { 4, 2, 1 },
                description = "Kostur żywiołu ognia: podpala cele i osusza mokre powierzchnie." },
            new WeaponDefinition { id = "staff_water", displayName = "Kostur wody", category = WeaponCategory.Magic,
                baseDamage = 20f, range = 28f, cooldownSeconds = 0.7f, ammoType = AmmoType.None, element = ElementType.Water,
                preferredClass = PlayerClass.Runomanta, manaCost = 10f, requiredLevel = 3,
                craftTypes = new[] { ResourceType.Wood, ResourceType.RuneStone, ResourceType.Herbs }, craftAmounts = new[] { 4, 1, 2 },
                description = "Kostur żywiołu wody: spowalnia i moczy wrogów, gasi ogień." },
            new WeaponDefinition { id = "artifact_neon_heart", displayName = "Serce Neonu (artefakt)", category = WeaponCategory.Magic,
                baseDamage = 55f, range = 35f, cooldownSeconds = 2.2f, ammoType = AmmoType.None, element = ElementType.Neon,
                preferredClass = PlayerClass.Runomanta, manaCost = 30f, requiredLevel = 8,
                craftTypes = new[] { ResourceType.NeonCrystal, ResourceType.RuneStone, ResourceType.MetalScrap }, craftAmounts = new[] { 5, 3, 4 },
                description = "Artefakt NEON-a: fala neonowej magii. Tylko dla doświadczonych Runomantów." }
        };

        public static WeaponDefinition FindDefinition(string weaponId)
        {
            for (int i = 0; i < Catalog.Count; i++)
                if (Catalog[i].id == weaponId) return Catalog[i];
            return null;
        }

        private void Awake()
        {
            _inventory = GetComponent<Inventory>();
            _progression = GetComponent<Progression>();
            _stats = GetComponent<SurvivalStats>();
        }

        private void Update()
        {
            _cooldownTimer -= Time.deltaTime;
            // Hotbar broni: kolko myszy przelacza bronie (klawisze 1-9 obsluguje HUD dla zasobow).
            float scroll = Input.GetAxis("Mouse ScrollWheel");
            if (scroll > 0.01f) CycleWeapon(1);
            else if (scroll < -0.01f) CycleWeapon(-1);
        }

        // ---------- Posiadanie / craft / ulepszenia ----------

        public OwnedWeapon GetOwned(string weaponId)
        {
            for (int i = 0; i < _owned.Count; i++)
                if (_owned[i].weaponId == weaponId) return _owned[i];
            return null;
        }

        public bool HasWeapon(string weaponId) { return GetOwned(weaponId) != null; }

        public bool TryCraftWeapon(string weaponId)
        {
            WeaponDefinition def = FindDefinition(weaponId);
            if (def == null || _inventory == null) return false;
            if (HasWeapon(weaponId)) return false;
            if (_progression != null && _progression.Level < def.requiredLevel) return false;
            if (!_inventory.TryPayCost(def.craftTypes, def.craftAmounts)) return false;
            GrantWeapon(weaponId);
            if (_progression != null) _progression.AddXp(20 + def.requiredLevel * 5);
            LastNeon.Quests.QuestSystem.Instance?.ReportProgress(LastNeon.Quests.ObjectiveType.Craft, weaponId, 1);
            if (OnWeaponCrafted != null) OnWeaponCrafted.Invoke(def);
            return true;
        }

        /// <summary>Przyznaj bron bez kosztu (crafting artefaktow, loot, nagrody kontraktow).</summary>
        public OwnedWeapon GrantWeapon(string weaponId)
        {
            OwnedWeapon existing = GetOwned(weaponId);
            if (existing != null) return existing;
            var weapon = new OwnedWeapon { weaponId = weaponId, upgradeLevel = 0, infusedElement = ElementType.None, durability = 100f };
            _owned.Add(weapon);
            if (Equipped == null) Equip(weaponId);
            return weapon;
        }

        public bool Equip(string weaponId)
        {
            OwnedWeapon weapon = GetOwned(weaponId);
            if (weapon == null) return false;
            Equipped = weapon;
            _cooldownTimer = 0f;
            if (OnWeaponEquipped != null) OnWeaponEquipped.Invoke(weapon);
            return true;
        }

        public void CycleWeapon(int direction)
        {
            if (_owned.Count == 0) return;
            int index = Equipped != null ? _owned.IndexOf(Equipped) : 0;
            index = (index + direction + _owned.Count) % _owned.Count;
            Equip(_owned[index].weaponId);
        }

        /// <summary>Koszt ulepszenia na nastepny poziom (zlom/drewno/runy/neon wg poziomu).</summary>
        public bool TryUpgradeWeapon(string weaponId, ElementType infuseElement = ElementType.None)
        {
            OwnedWeapon weapon = GetOwned(weaponId);
            WeaponDefinition def = FindDefinition(weaponId);
            if (weapon == null || def == null || _inventory == null) return false;
            if (weapon.upgradeLevel >= WorldConstants.MaxWeaponUpgradeLevel) return false;
            int next = weapon.upgradeLevel + 1;
            ResourceType[] types;
            int[] amounts;
            if (next <= 2)
            {
                types = new[] { ResourceType.MetalScrap, ResourceType.Wood };
                amounts = new[] { 2 * next, 2 * next };
            }
            else if (next == 3)
            {
                types = new[] { ResourceType.MetalScrap, ResourceType.RuneStone };
                amounts = new[] { 6, 1 };
            }
            else
            {
                types = new[] { ResourceType.RuneStone, ResourceType.NeonCrystal };
                amounts = new[] { next - 2, next - 3 };
            }
            if (!_inventory.TryPayCost(types, amounts)) return false;
            weapon.upgradeLevel = next;
            weapon.durability = 100f;
            // Od poziomu 3 mozna nasycic bron zywiololem (ogien/woda/neon).
            if (next >= 3 && infuseElement != ElementType.None) weapon.infusedElement = infuseElement;
            if (_progression != null) _progression.AddXp(10 * next);
            if (OnWeaponUpgraded != null) OnWeaponUpgraded.Invoke(weapon);
            return true;
        }

        public bool TryRepairWeapon(string weaponId)
        {
            OwnedWeapon weapon = GetOwned(weaponId);
            if (weapon == null || _inventory == null || weapon.durability >= 100f) return false;
            if (!_inventory.TryPayCost(new[] { ResourceType.MetalScrap }, new[] { repairScrapCost })) return false;
            weapon.durability = 100f;
            return true;
        }

        // ---------- Amunicja ----------

        public int GetAmmo(AmmoType type)
        {
            int count;
            return _ammo.TryGetValue(type, out count) ? count : 0;
        }

        public void AddAmmo(AmmoType type, int amount)
        {
            if (type == AmmoType.None || amount <= 0) return;
            _ammo[type] = GetAmmo(type) + amount;
            if (OnAmmoChanged != null) OnAmmoChanged.Invoke(type, _ammo[type]);
        }

        public bool TryConsumeAmmo(AmmoType type)
        {
            if (type == AmmoType.None) return true;
            if (GetAmmo(type) <= 0) return false;
            _ammo[type]--;
            if (OnAmmoChanged != null) OnAmmoChanged.Invoke(type, _ammo[type]);
            return true;
        }

        /// <summary>Crafting amunicji: strzaly (drewno+kamien), belty (drewno+zlom), naboje (zlom+neon).</summary>
        public bool TryCraftAmmo(AmmoType type)
        {
            if (_inventory == null) return false;
            switch (type)
            {
                case AmmoType.Arrow:
                    if (!_inventory.TryPayCost(new[] { ResourceType.Wood, ResourceType.Stone }, new[] { 1, 1 })) return false;
                    AddAmmo(type, 5);
                    return true;
                case AmmoType.Bolt:
                    if (!_inventory.TryPayCost(new[] { ResourceType.Wood, ResourceType.MetalScrap }, new[] { 1, 1 })) return false;
                    AddAmmo(type, 4);
                    return true;
                case AmmoType.Bullet:
                    if (!_inventory.TryPayCost(new[] { ResourceType.MetalScrap, ResourceType.NeonCrystal }, new[] { 2, 1 })) return false;
                    AddAmmo(type, 3);
                    return true;
                default:
                    return false;
            }
        }

        // ---------- Walka ----------

        public WeaponDefinition EquippedDefinition
        {
            get { return Equipped != null ? FindDefinition(Equipped.weaponId) : null; }
        }

        public bool IsPreferredClass(WeaponDefinition def)
        {
            return def != null && _progression != null && _progression.HasClass(def.preferredClass);
        }

        /// <summary>Obrazenia wyposazonej broni po ulepszeniach i bonusie klasy.</summary>
        public float CurrentDamage()
        {
            WeaponDefinition def = EquippedDefinition;
            if (def == null || Equipped == null) return 0f;
            float dmg = def.baseDamage * (1f + Equipped.upgradeLevel * damageBonusPerUpgrade);
            if (IsPreferredClass(def)) dmg *= preferredClassDamageBonus;
            if (Equipped.durability <= 0f) dmg *= 0.4f; // zepsuta bron zadaje ulamek obrazen
            return dmg;
        }

        public ElementType CurrentElement()
        {
            WeaponDefinition def = EquippedDefinition;
            if (def == null || Equipped == null) return ElementType.None;
            return Equipped.infusedElement != ElementType.None ? Equipped.infusedElement : def.element;
        }

        /// <summary>
        /// Atak wyposazona bronia. Zwraca true, jesli atak wykonano (nawet bez trafienia).
        /// Skradanie + cel nieświadomy = atak z ukrycia (x2,5, cichy dla broni cichej).
        /// </summary>
        public bool PerformAttack(Vector3 origin, Vector3 forward)
        {
            WeaponDefinition def = EquippedDefinition;
            if (def == null || Equipped == null) return false;
            if (_cooldownTimer > 0f) return false;

            // Amunicja i mana.
            if (def.category == WeaponCategory.Ranged && !TryConsumeAmmo(def.ammoType))
            {
                Debug.Log("[LastNeon] Brak amunicji: " + PolishNames.ForAmmo(def.ammoType));
                return false;
            }
            if (def.category == WeaponCategory.Magic)
            {
                float mana = IsPreferredClass(def) ? def.manaCost : def.manaCost * 2f; // obca klasa placi wiecej many
                if (_stats == null || !_stats.TrySpendMana(mana)) return false;
            }

            float cooldown = def.cooldownSeconds * (IsPreferredClass(def) ? preferredClassCooldownFactor : 1f);
            _cooldownTimer = cooldown;
            Equipped.durability = Mathf.Max(0f, Equipped.durability - durabilityLossPerUse);

            Ray ray = new Ray(origin, forward);
            RaycastHit hit;
            if (Physics.Raycast(ray, out hit, def.range, ~0))
            {
                GameObject target = hit.collider.gameObject;
                float dmg = CurrentDamage();
                bool stealth = IsStealthAttack(target);
                if (stealth) dmg *= 2.5f;
                MarkStealthIfNeeded(target, stealth, def);
                bool applied = CombatDamage.Apply(target, dmg, transform.position, true, gameObject);
                if (applied)
                {
                    ElementType element = CurrentElement();
                    if (element != ElementType.None)
                    {
                        StatusEffectReceiver receiver = StatusEffectReceiver.Ensure(target);
                        if (receiver != null) { receiver.sourceObject = gameObject; receiver.ApplyElement(element, dmg, true); }
                    }
                    // Trucizna na broni (PoisonSystem): ladunki zuzywane przy trafieniu.
                    PoisonSystem poison = GetComponent<PoisonSystem>();
                    if (poison != null) poison.OnWeaponHit(target);
                    // Glosny strzal alarmuje swiadkow (plotka o ataku).
                    if (def.id == "pistol_postapo" || def.id == "rifle_scrap")
                        AlarmWitnesses(hit.point);
                }
            }
            return true;
        }

        private bool IsStealthAttack(GameObject target)
        {
            PlayerController controller = GetComponent<PlayerController>();
            if (controller == null || !controller.IsSneaking) return false;
            LastNeon.NPC.NPCController npc = target.GetComponentInParent<LastNeon.NPC.NPCController>();
            if (npc == null) return false;
            // Cel nieswiadomy: pracuje/rozmawia i nie patrzy na gracza.
            if (npc.State != LastNeon.NPC.NpcState.Work && npc.State != LastNeon.NPC.NpcState.Talk) return false;
            Vector3 toPlayer = transform.position - npc.transform.position;
            toPlayer.y = 0f;
            float facing = Vector3.Dot(npc.transform.forward, toPlayer.normalized);
            return facing < 0.3f;
        }

        private void MarkStealthIfNeeded(GameObject target, bool stealth, WeaponDefinition def)
        {
            if (!stealth) return;
            if (def.id == "pistol_postapo" || def.id == "rifle_scrap") return; // bron palna nigdy nie jest cicha
            LastNeon.NPC.NPCController npc = target.GetComponentInParent<LastNeon.NPC.NPCController>();
            if (npc != null) npc.MarkStealthHit();
        }

        private void AlarmWitnesses(Vector3 atPosition)
        {
            LastNeon.NPC.ReputationSystem rep = LastNeon.NPC.ReputationSystem.Instance;
            if (rep == null) return;
            string region = GameManager.Instance != null ? GameManager.Instance.CurrentPlayerRegion().ToString() : "BielskoBiala";
            rep.ReportDeedWitnessed("Gunshot", -1.5f, atPosition, region);
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            var ids = new List<string>();
            var levels = new List<int>();
            var elements = new List<int>();
            for (int i = 0; i < _owned.Count; i++)
            {
                ids.Add(_owned[i].weaponId);
                levels.Add(_owned[i].upgradeLevel);
                elements.Add((int)_owned[i].infusedElement);
            }
            save.ownedWeaponIds = ids.ToArray();
            save.weaponUpgradeLevels = levels.ToArray();
            save.weaponElements = elements.ToArray();
            save.equippedWeaponId = Equipped != null ? Equipped.weaponId : string.Empty;
            save.ammoCounts = new[] { GetAmmo(AmmoType.Arrow), GetAmmo(AmmoType.Bolt), GetAmmo(AmmoType.Bullet) };
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            _owned.Clear();
            if (save.ownedWeaponIds != null)
            {
                for (int i = 0; i < save.ownedWeaponIds.Length; i++)
                {
                    var weapon = new OwnedWeapon
                    {
                        weaponId = save.ownedWeaponIds[i],
                        upgradeLevel = save.weaponUpgradeLevels != null && i < save.weaponUpgradeLevels.Length ? save.weaponUpgradeLevels[i] : 0,
                        infusedElement = save.weaponElements != null && i < save.weaponElements.Length ? (ElementType)save.weaponElements[i] : ElementType.None,
                        durability = 100f
                    };
                    _owned.Add(weapon);
                }
            }
            if (save.ammoCounts != null && save.ammoCounts.Length >= 3)
            {
                _ammo[AmmoType.Arrow] = save.ammoCounts[0];
                _ammo[AmmoType.Bolt] = save.ammoCounts[1];
                _ammo[AmmoType.Bullet] = save.ammoCounts[2];
            }
            if (!string.IsNullOrEmpty(save.equippedWeaponId)) Equip(save.equippedWeaponId);
            else if (_owned.Count > 0) Equip(_owned[0].weaponId);
        }
    }
}
