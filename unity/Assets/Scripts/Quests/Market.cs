// Last Neon — Market: NPC trading. Price = base x region x NPC evaluation.
// Selling yields 60% of the buy price. Guilty players are refused trade by
// just NPCs; clean players get discounts through NPCPsychology.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.NEON;
using LastNeon.NPC;

namespace LastNeon.Quests
{
    [Serializable]
    public class MarketGood
    {
        public string itemId = "Food";
        public string displayName = "Jedzenie";
        public int basePrice = 10;           // in Scrap-equivalent currency units
        public int stock = 10;
    }

    public class Market : MonoBehaviour
    {
        [Header("Trader")]
        public NPCPsychology trader;
        public string region = "BielskoBiala";

        [Header("Economy")]
        [Range(0.1f, 1f)] public float sellBackFactor = 0.6f;   // sell at 60%
        public int restockAmount = 5;

        [Header("Goods")]
        public List<MarketGood> goods = new List<MarketGood>();

        public event Action<string, int> OnBought;   // itemId, price
        public event Action<string, int> OnSold;
        public event Action OnTradeRefused;
        public event Action<string> OnShopClosed;

        /// <summary>Czy sklep dziala. Martwy/pojmany handlarz = zamkniety sklep (brak rynku w miejscu).</summary>
        public bool IsOpen { get; private set; } = true;
        public string ClosedReason { get; private set; } = string.Empty;

        public void CloseShop(string reason)
        {
            if (!IsOpen) return;
            IsOpen = false;
            ClosedReason = reason ?? "Sklep zamknięty.";
            OnShopClosed?.Invoke(ClosedReason);
        }

        public void ReopenShop()
        {
            IsOpen = true;
            ClosedReason = string.Empty;
        }

        // Regional price modifiers: scarcity and seismic risk raise prices.
        private static readonly Dictionary<string, float> RegionModifiers = new Dictionary<string, float>
        {
            { "BielskoBiala", 1.0f }, { "Wroclaw", 1.0f }, { "Opole", 1.05f },
            { "Krakow", 1.25f }, { "Warszawa", 1.3f }, { "Gdansk", 1.2f },
            { "Katowice", 1.15f }, { "Rzeszow", 1.2f }, { "Poznan", 1.1f },
            { "Lodz", 1.1f }, { "Szczecin", 1.15f }, { "Bydgoszcz", 1.05f },
            { "Lublin", 1.1f }, { "Bialystok", 1.1f }, { "Olsztyn", 1.15f },
            { "Kielce", 1.1f }, { "Gorzow", 1.1f }, { "ZielonaGora", 1.1f },
            { "Torun", 1.05f }
        };

        private void Awake()
        {
            if (trader == null) trader = GetComponent<NPCPsychology>();
            if (goods.Count == 0) goods = BuildDefaultGoods();
        }

        public static List<MarketGood> BuildDefaultGoods()
        {
            return new List<MarketGood>
            {
                new MarketGood { itemId = "Food", displayName = "Jedzenie", basePrice = 8, stock = 20 },
                new MarketGood { itemId = "Scrap", displayName = "Złom", basePrice = 5, stock = 30 },
                new MarketGood { itemId = "Rune", displayName = "Runa", basePrice = 40, stock = 5 },
                new MarketGood { itemId = "NeonShard", displayName = "Odłamek neonu", basePrice = 60, stock = 3 },
                new MarketGood { itemId = "Wood", displayName = "Drewno", basePrice = 4, stock = 25 },
                new MarketGood { itemId = "Stone", displayName = "Kamień", basePrice = 4, stock = 25 },
                new MarketGood { itemId = "Medicine", displayName = "Lekarstwo", basePrice = 35, stock = 6 },
                new MarketGood { itemId = "Arrow", displayName = "Strzały", basePrice = 2, stock = 30 },
                new MarketGood { itemId = "Bolt", displayName = "Bełty", basePrice = 3, stock = 20 },
                new MarketGood { itemId = "Bullet", displayName = "Naboje postapo", basePrice = 6, stock = 12 }
            };
        }

        public MarketGood FindGood(string itemId)
        {
            foreach (var g in goods)
                if (g != null && g.itemId == itemId) return g;
            return null;
        }

        public float RegionModifier()
        {
            string r = string.IsNullOrEmpty(region) ? CoreBridge.GetCurrentRegionName() : region;
            return RegionModifiers.TryGetValue(r, out var m) ? m : 1f;
        }

        /// <summary>Buy price: base x region x NPC evaluation (clean = cheaper).</summary>
        public int BuyPrice(MarketGood good)
        {
            if (good == null) return 0;
            float evalFactor = trader != null ? trader.PriceMultiplier() : 1f;
            float price = good.basePrice * RegionModifier() * evalFactor;
            // Emergencja: lancuchy interakcji systemow (susza/konflikty/rozkwit) zmieniaja ceny regionu.
            var emergent = LastNeon.NEON.EmergentSystem.Instance;
            if (emergent != null && System.Enum.TryParse<LastNeon.Core.RegionId>(region, out var regionId))
                price *= emergent.PriceMultiplier(regionId);
            // Scarcity: low stock raises the price.
            if (good.stock <= 2) price *= 1.3f;
            return Mathf.Max(1, Mathf.RoundToInt(price));
        }

        /// <summary>Sell price: 60% of the buy price.</summary>
        public int SellPrice(MarketGood good)
        {
            return Mathf.Max(1, Mathf.RoundToInt(BuyPrice(good) * sellBackFactor));
        }

        public bool RefusesTrade()
        {
            if (!IsOpen) return true;
            if (trader == null) return true; // brak handlarza = brak rynku
            LastNeon.NPC.NPCController controller = trader.GetComponent<LastNeon.NPC.NPCController>();
            if (controller != null && !controller.IsAlive) return true;
            return trader.RefusesTrade();
        }

        public string RefusalLine()
        {
            if (!IsOpen) return ClosedReason;
            return trader != null ? trader.GetDialogueLine() : "Nie handluję z tobą.";
        }

        /// <summary>Currency is Scrap. Returns false when refused or unaffordable.</summary>
        public bool Buy(string itemId, int amount = 1)
        {
            var good = FindGood(itemId);
            if (good == null || amount <= 0) return false;
            if (RefusesTrade()) { OnTradeRefused?.Invoke(); return false; }
            if (good.stock < amount) return false;

            int total = BuyPrice(good) * amount;
            if (CoreBridge.GetResourceCount("Scrap") < total) return false;
            if (!CoreBridge.SpendResource("Scrap", total)) return false;

            good.stock -= amount;
            DeliverGood(itemId, amount);
            OnBought?.Invoke(itemId, total);
            return true;
        }

        /// <summary>Amunicja trafia do WeaponSystem, zasoby do Inventory (przez CoreBridge).</summary>
        private void DeliverGood(string itemId, int amount)
        {
            LastNeon.Player.WeaponSystem weapons = FindObjectOfType<LastNeon.Player.WeaponSystem>();
            if (weapons != null)
            {
                if (itemId == "Arrow") { weapons.AddAmmo(LastNeon.Core.AmmoType.Arrow, amount); return; }
                if (itemId == "Bolt") { weapons.AddAmmo(LastNeon.Core.AmmoType.Bolt, amount); return; }
                if (itemId == "Bullet") { weapons.AddAmmo(LastNeon.Core.AmmoType.Bullet, amount); return; }
            }
            CoreBridge.AddResource(itemId, amount);
        }

        public bool Sell(string itemId, int amount = 1)
        {
            var good = FindGood(itemId);
            if (good == null || amount <= 0) return false;
            if (RefusesTrade()) { OnTradeRefused?.Invoke(); return false; }
            if (CoreBridge.GetResourceCount(itemId) < amount) return false;
            if (!CoreBridge.SpendResource(itemId, amount)) return false;

            int total = SellPrice(good) * amount;
            good.stock += amount;
            CoreBridge.AddResource("Scrap", total);
            OnSold?.Invoke(itemId, total);
            return true;
        }

        /// <summary>Free healing/shelter flavour for clean players at medic markets.</summary>
        public bool TryFreeMedicHelp()
        {
            if (trader == null || trader.role != NpcRole.Medic) return false;
            if (trader.PerceivedFatePath() != "Clean") return false;
            CoreBridge.HealPlayer(25f);
            return true;
        }

        public void Restock()
        {
            if (!IsOpen) return; // zamkniety sklep nie uzupelnia towaru
            foreach (var g in goods)
                if (g != null) g.stock += restockAmount;
        }
    }
}
