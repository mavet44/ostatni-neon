// Last Neon — Crafting: 6 artifact recipes from scrap + runes, upgrades
// and bonuses. Crafting feeds QuestSystem (Craft objectives).
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.NEON;

namespace LastNeon.Quests
{
    [Serializable]
    public class CraftIngredient
    {
        public string resource = "Scrap";
        public int amount = 1;
    }

    [Serializable]
    public class CraftRecipe
    {
        public string id = "recipe_001";
        public string displayName = "Artefakt";
        public string description = "";
        public List<CraftIngredient> ingredients = new List<CraftIngredient>();
        public string resultItem = "NeonShard";
        public int resultAmount = 1;
        public int xpReward = 15;
        public int requiredLevel = 1;
        public string bonusDescription = "";
    }

    [Serializable]
    public class CraftedItem
    {
        public string itemId = "";
        public int upgradeLevel;
        public float bonusValue;
    }

    public class Crafting : MonoBehaviour
    {
        public static Crafting Instance { get; private set; }

        [Header("Recipes")]
        public List<CraftRecipe> recipes = new List<CraftRecipe>();

        [Header("Upgrades")]
        public int maxUpgradeLevel = 5;
        public int upgradeScrapBaseCost = 2;
        public int upgradeRuneCost = 1;
        public float bonusPerUpgrade = 0.12f;   // +12% effect per level

        public event Action<CraftRecipe> OnCrafted;
        public event Action<CraftedItem> OnUpgraded;

        private readonly Dictionary<string, CraftedItem> _crafted = new Dictionary<string, CraftedItem>();

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            DontDestroyOnLoad(gameObject);
            if (recipes.Count == 0) recipes = BuildDefaultRecipes();
        }

        public static List<CraftRecipe> BuildDefaultRecipes()
        {
            CraftRecipe Make(string id, string name, string desc, int scrap, int runes, int shards,
                string result, int level, string bonus) => new CraftRecipe
            {
                id = id,
                displayName = name,
                description = desc,
                resultItem = result,
                requiredLevel = level,
                bonusDescription = bonus,
                xpReward = 15 + level * 5,
                ingredients =
                {
                    new CraftIngredient { resource = "Scrap", amount = scrap },
                    new CraftIngredient { resource = "Rune", amount = runes },
                    new CraftIngredient { resource = "NeonShard", amount = shards }
                }
            };

            return new List<CraftRecipe>
            {
                Make("neon_lantern", "Neonowa latarnia",
                    "Świeci runicznym światłem. Wilki unikają silnego neonu.",
                    3, 1, 1, "NeonLantern", 1, "Odstrasza wilki w promieniu 8 m"),
                Make("rune_blade", "Runiczne ostrze",
                    "Ostrze ze złomu nasycone runą. Zadaje obrażenia golemom.",
                    5, 2, 0, "RuneBlade", 3, "+25% obrażeń przeciw golemom"),
                Make("seismic_brace", "Wzmocnienie antysejsmiczne",
                    "Stalowa rama chroniąca dom przed trzęsieniami ziemi.",
                    8, 1, 0, "SeismicBrace", 2, "Dom przetrwa silne trzęsienie"),
                Make("mana_charm", "Amulet many",
                    "Amulet przyciągający świetliki runiczne.",
                    2, 2, 1, "ManaCharm", 2, "+30% regeneracji many przy świetlikach"),
                Make("crow_whistle", "Gwizdek kruka",
                    "Naśladuje krzyk kruka. Może odwołać alarm wilków.",
                    2, 1, 0, "CrowWhistle", 4, "Szansa na odwołanie alarmu kruka"),
                Make("neon_core_cell", "Ogniwo neonowe",
                    "Zasilanie z odłamków neonu. Zasila latarnie i pułapki.",
                    4, 1, 3, "NeonCell", 5, "Podwaja czas działania latarni")
            };
        }

        public CraftRecipe FindRecipe(string recipeId)
        {
            foreach (var r in recipes)
                if (r != null && r.id == recipeId) return r;
            return null;
        }

        public bool CanCraft(CraftRecipe recipe)
        {
            if (recipe == null) return false;
            if (CoreBridge.GetLevel() < recipe.requiredLevel) return false;
            foreach (var ing in recipe.ingredients)
            {
                if (ing == null || ing.amount <= 0) continue;
                if (CoreBridge.GetResourceCount(ing.resource) < ing.amount) return false;
            }
            return true;
        }

        public List<CraftRecipe> CraftableRecipes()
        {
            var list = new List<CraftRecipe>();
            foreach (var r in recipes)
                if (CanCraft(r)) list.Add(r);
            return list;
        }

        public bool Craft(string recipeId)
        {
            var recipe = FindRecipe(recipeId);
            if (!CanCraft(recipe)) return false;

            foreach (var ing in recipe.ingredients)
            {
                if (ing == null || ing.amount <= 0) continue;
                if (!CoreBridge.SpendResource(ing.resource, ing.amount)) return false;
            }

            CoreBridge.AddResource(recipe.resultItem, recipe.resultAmount);
            CoreBridge.AddPlayerXp(recipe.xpReward);
            if (!_crafted.ContainsKey(recipe.resultItem))
                _crafted[recipe.resultItem] = new CraftedItem { itemId = recipe.resultItem, upgradeLevel = 0, bonusValue = 0f };

            QuestSystem.Instance?.ReportProgress(ObjectiveType.Craft, recipe.resultItem, 1);
            OnCrafted?.Invoke(recipe);
            return true;
        }

        // ------------------------------------------------ upgrades
        public int UpgradeScrapCost(CraftedItem item) =>
            item == null ? 0 : upgradeScrapBaseCost * (item.upgradeLevel + 1);

        public bool CanUpgrade(string itemId)
        {
            if (!_crafted.TryGetValue(itemId, out var item)) return false;
            if (item.upgradeLevel >= maxUpgradeLevel) return false;
            return CoreBridge.GetResourceCount("Scrap") >= UpgradeScrapCost(item)
                && CoreBridge.GetResourceCount("Rune") >= upgradeRuneCost;
        }

        public bool Upgrade(string itemId)
        {
            if (!CanUpgrade(itemId)) return false;
            var item = _crafted[itemId];
            if (!CoreBridge.SpendResource("Scrap", UpgradeScrapCost(item))) return false;
            if (!CoreBridge.SpendResource("Rune", upgradeRuneCost)) return false;
            item.upgradeLevel++;
            item.bonusValue = item.upgradeLevel * bonusPerUpgrade;
            CoreBridge.AddPlayerXp(10 * item.upgradeLevel);
            OnUpgraded?.Invoke(item);
            return true;
        }

        /// <summary>Current bonus multiplier for a crafted item (1 + upgrades).</summary>
        public float GetBonusMultiplier(string itemId)
        {
            return _crafted.TryGetValue(itemId, out var item) ? 1f + item.bonusValue : 1f;
        }

        public CraftedItem GetCrafted(string itemId)
        {
            return _crafted.TryGetValue(itemId, out var item) ? item : null;
        }
    }
}
