// Last Neon - PoisonSystem.cs
// Trucizny platnego zabojcy: crafting trucizn (ziola / neon), zatruwanie broni
// (ladunki na trafienia) i jedzenia NPC (ciche zabojstwo bez swiadkow = brak plotki,
// ale NEON jako karma zna prawde: PoisonKill to ciezki czyn winny).
using System;
using System.Collections;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public enum PoisonType
    {
        None = 0,
        HerbPoison = 1,  // trucizna ziolowa (ziola + woda z rzeki)
        NeonVenom = 2    // jad neonowy (krysztal neonu + ziola) - silniejszy, swieci
    }

    public class PoisonSystem : MonoBehaviour
    {
        [Header("Trucizna")]
        public int chargesPerCraft = 3;
        public float herbPoisonDps = 3f;
        public float neonVenomDps = 6f;
        public float poisonDurationSeconds = 12f;
        public float foodPoisonDelaySeconds = 20f; // jedzenie dziala z opoznieniem (zabojca zdazy odejsc)

        public PoisonType CurrentPoison { get; private set; } = PoisonType.None;
        public int Charges { get; private set; }

        public event Action<PoisonType, int> OnPoisonChanged;

        private Inventory _inventory;

        private void Awake()
        {
            _inventory = GetComponent<Inventory>();
        }

        /// <summary>Crafting trucizny: ziolowa (Herbs x2) albo jad neonowy (Herbs + NeonCrystal).</summary>
        public bool TryCraftPoison(PoisonType type)
        {
            if (_inventory == null || type == PoisonType.None) return false;
            bool paid = type == PoisonType.HerbPoison
                ? _inventory.TryPayCost(new[] { ResourceType.Herbs }, new[] { 2 })
                : _inventory.TryPayCost(new[] { ResourceType.Herbs, ResourceType.NeonCrystal }, new[] { 1, 1 });
            if (!paid) return false;
            CurrentPoison = type;
            Charges += chargesPerCraft;
            if (OnPoisonChanged != null) OnPoisonChanged.Invoke(CurrentPoison, Charges);
            return true;
        }

        /// <summary>Przyznaj trucizne bez kosztu (wynik craftingu - skladniki juz pobrane).</summary>
        public void GrantPoison(PoisonType type, int charges)
        {
            if (type == PoisonType.None || charges <= 0) return;
            CurrentPoison = type;
            Charges += charges;
            if (OnPoisonChanged != null) OnPoisonChanged.Invoke(CurrentPoison, Charges);
        }

        /// <summary>Trafienie zatruta bronia: zuzywa ladunek, naklada trucizne na cel.</summary>
        public void OnWeaponHit(GameObject target)
        {
            if (CurrentPoison == PoisonType.None || Charges <= 0 || target == null) return;
            Charges--;
            StatusEffectReceiver receiver = StatusEffectReceiver.Ensure(target);
            if (receiver != null) { receiver.sourceObject = gameObject; receiver.ApplyPoison(DpsFor(CurrentPoison), poisonDurationSeconds, true); }
            if (Charges <= 0) CurrentPoison = PoisonType.None;
            if (OnPoisonChanged != null) OnPoisonChanged.Invoke(CurrentPoison, Charges);
        }

        /// <summary>
        /// Zatruj jedzenie NPC (wymaga skradania i bliskosci): NPC zjada posilek po chwili
        /// i umiera od trucizny. Bez swiadkow nie ma plotki, ale karma NEON-a zapisuje PoisonKill.
        /// </summary>
        public bool TryPoisonNpcFood(LastNeon.NPC.NPCController npc)
        {
            if (npc == null || CurrentPoison == PoisonType.None || Charges <= 0) return false;
            PlayerController controller = GetComponent<PlayerController>();
            if (controller == null || !controller.IsSneaking) return false;
            if (Vector3.Distance(transform.position, npc.transform.position) > 4f) return false;
            Charges--;
            if (Charges <= 0) CurrentPoison = PoisonType.None;
            if (OnPoisonChanged != null) OnPoisonChanged.Invoke(CurrentPoison, Charges);
            StartCoroutine(FoodPoisonRoutine(npc));
            return true;
        }

        private IEnumerator FoodPoisonRoutine(LastNeon.NPC.NPCController npc)
        {
            yield return new WaitForSeconds(foodPoisonDelaySeconds);
            if (npc == null || !npc.IsAlive) yield break;
            npc.MarkPoisonedByPlayer(true);
            npc.MarkStealthHit(); // ciche zabojstwo: plotka tylko, jesli ktos widzial zatruwanie
            StatusEffectReceiver receiver = StatusEffectReceiver.Ensure(npc.gameObject);
            if (receiver != null) { receiver.sourceObject = gameObject; receiver.ApplyPoison(DpsFor(PoisonType.NeonVenom) * 0.8f, poisonDurationSeconds * 2f, true); }
        }

        private float DpsFor(PoisonType type)
        {
            return type == PoisonType.NeonVenom ? neonVenomDps : herbPoisonDps;
        }

        // ---------- Zapis ----------

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.poisonCharges = Charges;
            save.poisonType = (int)CurrentPoison;
        }

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            Charges = Mathf.Max(0, save.poisonCharges);
            CurrentPoison = Charges > 0 ? (PoisonType)save.poisonType : PoisonType.None;
        }
    }
}
