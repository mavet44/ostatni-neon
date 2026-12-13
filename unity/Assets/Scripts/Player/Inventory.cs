// Last Neon - Inventory.cs
// 8 zasobow + hotbar 8 slotow (klawisze 1-8 wybieraja aktywny zasob do uzycia).
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class Inventory : MonoBehaviour
    {
        private readonly int[] _resources = new int[WorldConstants.ResourceCount];
        private readonly int[] _hotbar = new int[WorldConstants.HotbarSlots]; // -1 pusty, inaczej (int)ResourceType

        public int SelectedHotbarIndex { get; private set; }

        public event Action OnInventoryChanged;
        public event Action<int> OnHotbarSelectionChanged;

        private void Awake()
        {
            for (int i = 0; i < _hotbar.Length; i++) _hotbar[i] = -1;
            SelectedHotbarIndex = 0;
        }

        private void Update()
        {
            for (int i = 0; i < WorldConstants.HotbarSlots; i++)
            {
                if (Input.GetKeyDown(KeyCode.Alpha1 + i)) SelectHotbar(i);
            }
        }

        // ---------- Zasoby ----------

        public int GetAmount(ResourceType resource)
        {
            return _resources[(int)resource];
        }

        public void AddResource(ResourceType resource, int amount)
        {
            if (amount <= 0) return;
            _resources[(int)resource] += amount;
            AutoAssignHotbar(resource);
            if (OnInventoryChanged != null) OnInventoryChanged.Invoke();
        }

        public bool TryConsume(ResourceType resource, int amount)
        {
            if (amount <= 0) return true;
            if (_resources[(int)resource] < amount) return false;
            _resources[(int)resource] -= amount;
            if (OnInventoryChanged != null) OnInventoryChanged.Invoke();
            return true;
        }

        public bool HasEnough(ResourceType resource, int amount)
        {
            return _resources[(int)resource] >= amount;
        }

        // ---- Aliasy tekstowe dla mostow innych torow (CoreBridge: AddResource/GetAmount/Remove po nazwie) ----

        public static bool TryParseResource(string resourceName, out ResourceType resource)
        {
            resource = ResourceType.Wood;
            if (string.IsNullOrWhiteSpace(resourceName)) return false;
            string n = resourceName.Trim();
            if (Enum.TryParse<ResourceType>(n, true, out resource)) return true;
            if (n.Equals("Scrap", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.MetalScrap; return true; }
            if (n.Equals("Metal", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.MetalScrap; return true; }
            if (n.Equals("NeonShard", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.NeonCrystal; return true; }
            if (n.Equals("Neon", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.NeonCrystal; return true; }
            if (n.Equals("Rune", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.RuneStone; return true; }
            if (n.Equals("Herb", StringComparison.OrdinalIgnoreCase)) { resource = ResourceType.Herbs; return true; }
            return false;
        }

        public void AddResource(string resourceName, int amount)
        {
            ResourceType resource;
            if (TryParseResource(resourceName, out resource)) AddResource(resource, amount);
        }

        public int GetAmount(string resourceName)
        {
            ResourceType resource;
            return TryParseResource(resourceName, out resource) ? GetAmount(resource) : 0;
        }

        /// <summary>Alias CoreBridge.SpendResource (szuka Remove).</summary>
        public bool Remove(ResourceType resource, int amount)
        {
            return TryConsume(resource, amount);
        }

        public bool Remove(string resourceName, int amount)
        {
            ResourceType resource;
            return TryParseResource(resourceName, out resource) && TryConsume(resource, amount);
        }

        /// <summary>Sprawdza i (jesli stac) pobiera koszt zlozony z kilku zasobow. Atomowo.</summary>
        public bool TryPayCost(ResourceType[] types, int[] amounts)
        {
            if (types == null || amounts == null || types.Length != amounts.Length) return false;
            for (int i = 0; i < types.Length; i++)
            {
                if (!HasEnough(types[i], amounts[i])) return false;
            }
            for (int i = 0; i < types.Length; i++) _resources[(int)types[i]] -= amounts[i];
            if (OnInventoryChanged != null) OnInventoryChanged.Invoke();
            return true;
        }

        // ---------- Hotbar ----------

        public void SelectHotbar(int index)
        {
            if (index < 0 || index >= WorldConstants.HotbarSlots) return;
            SelectedHotbarIndex = index;
            if (OnHotbarSelectionChanged != null) OnHotbarSelectionChanged.Invoke(index);
        }

        public bool TryGetSelectedResource(out ResourceType resource)
        {
            int raw = _hotbar[SelectedHotbarIndex];
            if (raw < 0) { resource = ResourceType.Wood; return false; }
            resource = (ResourceType)raw;
            return true;
        }

        public int GetHotbarSlot(int index)
        {
            if (index < 0 || index >= _hotbar.Length) return -1;
            return _hotbar[index];
        }

        public void AssignHotbar(int slot, ResourceType resource)
        {
            if (slot < 0 || slot >= _hotbar.Length) return;
            _hotbar[slot] = (int)resource;
            if (OnInventoryChanged != null) OnInventoryChanged.Invoke();
        }

        private void AutoAssignHotbar(ResourceType resource)
        {
            for (int i = 0; i < _hotbar.Length; i++)
            {
                if (_hotbar[i] == (int)resource) return;
            }
            for (int i = 0; i < _hotbar.Length; i++)
            {
                if (_hotbar[i] < 0) { _hotbar[i] = (int)resource; return; }
            }
        }

        /// <summary>Uzyj wybranego zasobu z hotbara (np. zjedz zywnosc, uzyj ziol).</summary>
        public bool UseSelected()
        {
            ResourceType resource;
            if (!TryGetSelectedResource(out resource)) return false;
            if (!TryConsume(resource, 1)) return false;

            SurvivalStats stats = GetComponent<SurvivalStats>();
            if (stats != null)
            {
                if (resource == ResourceType.Food) stats.Eat(35f);
                else if (resource == ResourceType.Herbs) stats.Heal(15f);
                else if (resource == ResourceType.NeonCrystal) stats.RestoreMana(25f);
            }
            return true;
        }

        // ---------- Zapis ----------

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            if (save.resources != null)
            {
                for (int i = 0; i < Mathf.Min(_resources.Length, save.resources.Length); i++)
                    _resources[i] = Mathf.Max(0, save.resources[i]);
            }
            if (save.hotbar != null)
            {
                for (int i = 0; i < Mathf.Min(_hotbar.Length, save.hotbar.Length); i++)
                    _hotbar[i] = save.hotbar[i];
            }
            if (OnInventoryChanged != null) OnInventoryChanged.Invoke();
        }

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            if (save.resources == null || save.resources.Length != _resources.Length)
                save.resources = new int[_resources.Length];
            Array.Copy(_resources, save.resources, _resources.Length);
            if (save.hotbar == null || save.hotbar.Length != _hotbar.Length)
                save.hotbar = new int[_hotbar.Length];
            Array.Copy(_hotbar, save.hotbar, _hotbar.Length);
        }
    }
}
