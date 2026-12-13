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
                new MarketGood { itemId = "Medicine", displayName = "Lekarstwo", basePrice = 35, stock = 6 }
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
            if (trader == null) return false;
            return trader.RefusesTrade();
        }

        public string RefusalLine()
        {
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
            CoreBridge.AddResource(itemId, amount);
            OnBought?.Invoke(itemId, total);
            return true;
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
            foreach (var g in goods)
                if (g != null) g.stock += restockAmount;
        }
    }
}
