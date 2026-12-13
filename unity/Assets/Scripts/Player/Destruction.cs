// Last Neon - Destruction.cs
// DestructibleObject: zniszczenie daje zasoby, NIE daje XP. Respawn po czasie.
using System;
using System.Collections;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class DestructibleObject : MonoBehaviour, IDamageable, IInteractable
    {
        [Header("Wytrzymalosc")]
        public float maxHealth = 40f;
        [Tooltip("Czas respawnu w sekundach. 0 = brak respawnu (zniszczony na stale).")]
        public float respawnSeconds = 120f;

        [Header("Zasoby po zniszczeniu (bez XP)")]
        public ResourceType resourceType = ResourceType.Wood;
        public int resourceAmount = 3;
        public ResourceType bonusResourceType = ResourceType.RuneStone;
        public int bonusAmount = 0;
        [Range(0f, 1f)] public float bonusChance = 0.15f;

        [Header("Wizual")]
        public GameObject intactVisual;
        public GameObject destroyedVisual;

        public float Health { get; private set; }
        public bool IsDestroyed { get; private set; }

        public string InteractionPrompt { get { return IsDestroyed ? string.Empty : "Niszcz (atak)"; } }

        public event Action<DestructibleObject> OnDestroyed;
        public event Action<DestructibleObject> OnRespawned;

        private Collider[] _colliders;

        private void Awake()
        {
            Health = maxHealth;
            _colliders = GetComponentsInChildren<Collider>(true);
            ApplyVisual();
        }

        public void TakeDamage(float amount, GameObject source)
        {
            if (IsDestroyed || amount <= 0f) return;
            Health -= amount;
            if (Health <= 0f) DestroyObject(source);
        }

        public void Interact(GameObject user)
        {
            // Interakcja E rowniez niszczy (np. zebranie z ruin bez ataku).
            if (IsDestroyed) return;
            TakeDamage(maxHealth, user);
        }

        private void DestroyObject(GameObject source)
        {
            IsDestroyed = true;
            Health = 0f;
            GrantResources(source);
            ApplyVisual();
            SetCollidersEnabled(false);
            if (OnDestroyed != null) OnDestroyed.Invoke(this);
            if (respawnSeconds > 0f) StartCoroutine(RespawnRoutine());
        }

        private void GrantResources(GameObject source)
        {
            // Zniszczenie daje zasoby, ale celowo NIE daje XP (zasada Last Neon).
            if (source == null) return;
            Inventory inventory = source.GetComponent<Inventory>();
            if (inventory == null) return;
            // Karma NEON-a: dobra karma = lepszy loot, zla = pech (mniejsza szansa bonusu).
            float luck = 1f;
            LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
            if (karma != null) luck = karma.LootLuckMultiplier;
            int amount = resourceAmount;
            if (luck > 1f && UnityEngine.Random.value <= (luck - 1f)) amount += 1; // blogoslawienstwo: +1 zasobu
            inventory.AddResource(resourceType, amount);
            if (bonusAmount > 0 && UnityEngine.Random.value <= bonusChance * luck)
                inventory.AddResource(bonusResourceType, bonusAmount);
        }

        private IEnumerator RespawnRoutine()
        {
            yield return new WaitForSeconds(respawnSeconds);
            Health = maxHealth;
            IsDestroyed = false;
            SetCollidersEnabled(true);
            ApplyVisual();
            if (OnRespawned != null) OnRespawned.Invoke(this);
        }

        private void SetCollidersEnabled(bool enabled)
        {
            if (_colliders == null) return;
            for (int i = 0; i < _colliders.Length; i++)
            {
                if (_colliders[i] != null) _colliders[i].enabled = enabled;
            }
        }

        private void ApplyVisual()
        {
            if (intactVisual != null) intactVisual.SetActive(!IsDestroyed);
            if (destroyedVisual != null) destroyedVisual.SetActive(IsDestroyed);
        }

        /// <summary>Fabryka: ustaw typ obiektu (drzewo / skala / wrak / kamien runiczny / ruina).</summary>
        public void Configure(ResourceType resource, int amount, float health, float respawn)
        {
            resourceType = resource;
            resourceAmount = amount;
            maxHealth = health;
            Health = health;
            respawnSeconds = respawn;
        }
    }
}
