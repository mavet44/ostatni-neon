// Last Neon - SurvivalStats.cs
// Statystyki survival: zdrowie / glod / energia / mana. Eventy smierci i zmian.
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class SurvivalStats : MonoBehaviour, IDamageable
    {
        [Header("Maksima")]
        public float maxHealth = 100f;
        public float maxHunger = 100f;
        public float maxEnergy = 100f;
        public float maxMana = 100f;

        [Header("Tempo zmian (na sekunde)")]
        public float hungerDrainPerSecond = 0.25f;   // glod spada zawsze
        public float starvingHealthDrain = 1.5f;     // przy glodzie 0 zdrowie spada
        public float energyRegenPerSecond = 4f;
        public float manaRegenPerSecond = 3f;
        public float healthRegenPerSecond = 0.5f;    // tylko gdy najedzony i energia > 20

        public float Health { get; private set; }
        public float Hunger { get; private set; }
        public float Energy { get; private set; }
        public float Mana { get; private set; }
        public bool IsAlive { get { return Health > 0f; } }

        // Aliasy dla mostow innych torow (CoreBridge z LastNeon.NEON szuka tych nazw).
        public float MaxHealth { get { return maxHealth; } }
        public float MaxHunger { get { return maxHunger; } }
        public float MaxEnergy { get { return maxEnergy; } }
        public float MaxMana { get { return maxMana; } }

        /// <summary>Mnoznik regenaracji z pogody / aury Echo (ustawiany z zewnatrz, 1 = normalnie).</summary>
        public float RegenMultiplier { get; set; }

        public event Action OnDied;
        public event Action<float, float> OnHealthChanged; // (aktualne, max)
        public event Action OnStatsChanged;

        private void Awake()
        {
            RegenMultiplier = 1f;
            Health = maxHealth;
            Hunger = maxHunger;
            Energy = maxEnergy;
            Mana = maxMana;
        }

        private void Update()
        {
            if (!IsAlive) return;
            float dt = Time.deltaTime;

            Hunger = Mathf.Max(0f, Hunger - hungerDrainPerSecond * dt);
            if (Hunger <= 0f)
            {
                ApplyDamage(starvingHealthDrain * dt, true);
                if (!IsAlive) return;
            }

            Energy = Mathf.Min(maxEnergy, Energy + energyRegenPerSecond * RegenMultiplier * dt);
            Mana = Mathf.Min(maxMana, Mana + manaRegenPerSecond * RegenMultiplier * dt);

            if (Hunger > 30f && Energy > 20f && Health < maxHealth)
                Heal(healthRegenPerSecond * RegenMultiplier * dt);

            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        // ---------- Obrazenia / leczenie ----------

        public void ApplyDamage(float amount)
        {
            ApplyDamage(amount, false);
        }

        /// <summary>Alias IDamageable + CoreBridge.DamagePlayer.</summary>
        public void TakeDamage(float amount, GameObject source)
        {
            ApplyDamage(amount, false);
        }

        /// <summary>Alias jednowargowy (CoreBridge szuka TakeDamage(float)).</summary>
        public void TakeDamage(float amount)
        {
            ApplyDamage(amount, false);
        }

        private void ApplyDamage(float amount, bool ignoreDeathEventRecursion)
        {
            if (!IsAlive || amount <= 0f) return;
            Health = Mathf.Max(0f, Health - amount);
            if (OnHealthChanged != null) OnHealthChanged.Invoke(Health, maxHealth);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
            if (Health <= 0f) Die();
        }

        public void Heal(float amount)
        {
            if (!IsAlive || amount <= 0f) return;
            Health = Mathf.Min(maxHealth, Health + amount);
            if (OnHealthChanged != null) OnHealthChanged.Invoke(Health, maxHealth);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        public void Eat(float foodAmount)
        {
            if (!IsAlive || foodAmount <= 0f) return;
            Hunger = Mathf.Min(maxHunger, Hunger + foodAmount);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        // ---------- Energia / mana (sprint, zaklecia) ----------

        public bool TrySpendEnergy(float amount)
        {
            if (Energy < amount) return false;
            Energy -= amount;
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
            return true;
        }

        public bool TrySpendMana(float amount)
        {
            if (Mana < amount) return false;
            Mana -= amount;
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
            return true;
        }

        public void RestoreEnergy(float amount)
        {
            Energy = Mathf.Min(maxEnergy, Energy + amount);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        public void RestoreMana(float amount)
        {
            Mana = Mathf.Min(maxMana, Mana + amount);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        // ---------- Smierc / odrodzenie ----------

        private void Die()
        {
            if (OnDied != null) OnDied.Invoke();
            if (GameManager.Instance != null) GameManager.Instance.SetState(GameState.Dead);
        }

        public void Respawn(Vector3 position)
        {
            Health = maxHealth;
            Hunger = maxHunger * 0.5f;
            Energy = maxEnergy;
            Mana = maxMana;
            CharacterController cc = GetComponent<CharacterController>();
            if (cc != null)
            {
                cc.enabled = false;
                transform.position = position;
                cc.enabled = true;
            }
            else
            {
                transform.position = position;
            }
            if (GameManager.Instance != null) GameManager.Instance.SetState(GameState.Playing);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        // ---------- Zapis ----------

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            Health = Mathf.Clamp(save.health, 1f, maxHealth);
            Hunger = Mathf.Clamp(save.hunger, 0f, maxHunger);
            Energy = Mathf.Clamp(save.energy, 0f, maxEnergy);
            Mana = Mathf.Clamp(save.mana, 0f, maxMana);
            if (OnStatsChanged != null) OnStatsChanged.Invoke();
        }

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.health = Health;
            save.hunger = Hunger;
            save.energy = Energy;
            save.mana = Mana;
        }
    }
}
