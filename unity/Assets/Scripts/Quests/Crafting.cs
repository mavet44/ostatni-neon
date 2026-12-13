// Last Neon — Crafting: artifact recipes from scrap + runes, WEAPON recipes
// (melee/ranged/magic), ammo and poisons, upgrades and bonuses.
// Weapon/ammo results route to WeaponSystem/PoisonSystem. Feeds QuestSystem (Craft objectives).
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

            CraftRecipe MakeEx(string id, string name, string desc, string result, int resultAmount, int level, string bonus,
                params (string resource, int amount)[] ingredients) => new CraftRecipe
            {
                id = id,
                displayName = name,
                description = desc,
                resultItem = result,
                resultAmount = resultAmount,
                requiredLevel = level,
                bonusDescription = bonus,
                xpReward = 15 + level * 5,
                ingredients = new List<CraftIngredient>(System.Linq.Enumerable.Select(ingredients,
                    i => new CraftIngredient { resource = i.resource, amount = i.amount }))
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
                    4, 1, 3, "NeonCell", 5, "Podwaja czas działania latarni"),
                // --- Bron biala ---
                MakeEx("craft_axe", "Topór z ruin", "Ciężki topór ze złomu (Wojownik).", "axe_ruin", 1, 1, "Broń biała",
                    ("Wood", 3), ("Scrap", 2)),
                MakeEx("craft_machete", "Maczeta złomiarza", "Szybka maczeta do ruin i puszczy.", "machete_scrap", 1, 1, "Broń biała",
                    ("Wood", 2), ("Scrap", 2)),
                MakeEx("craft_spear", "Włócznia myśliwska", "Długa włócznia Łowcy.", "spear_hunter", 1, 2, "Broń biała, zasięg",
                    ("Wood", 4), ("Stone", 1)),
                MakeEx("craft_hammer", "Młot kowalski", "Miażdżący młot Technika, iskrzy ogniem.", "hammer_forge", 1, 3, "Broń biała, ogień",
                    ("Wood", 3), ("Scrap", 5), ("Stone", 2)),
                // --- Bron dystansowa ---
                MakeEx("craft_bow", "Łuk myśliwski", "Cichy łuk Łowcy (strzały).", "bow_hunter", 1, 1, "Broń dystansowa, cicha",
                    ("Wood", 5), ("Cloth", 1)),
                MakeEx("craft_crossbow", "Kusza złomowa", "Przebija pancerz golemów (bełty).", "crossbow_scrap", 1, 3, "Broń dystansowa",
                    ("Wood", 4), ("Scrap", 4)),
                MakeEx("craft_pistol", "Pistolet postapo", "Broń palna ze złomu (naboje). Głośna!", "pistol_postapo", 1, 4, "Broń palna",
                    ("Scrap", 6), ("NeonShard", 1)),
                MakeEx("craft_rifle", "Karabin złomowy", "Karabin z neonowym zapalnikiem (naboje, ogień).", "rifle_scrap", 1, 6, "Broń palna, ogień",
                    ("Scrap", 10), ("Wood", 4), ("NeonShard", 2)),
                // --- Bron magiczna / runy ---
                MakeEx("craft_staff_rune", "Kostur runiczny", "Pociski neonu Runomanty.", "staff_rune", 1, 2, "Magia neonu",
                    ("Wood", 4), ("Rune", 2)),
                MakeEx("craft_staff_fire", "Kostur ognia", "Podpala cele żywiołem ognia.", "staff_fire", 1, 4, "Magia ognia",
                    ("Wood", 4), ("Rune", 2), ("NeonShard", 1)),
                MakeEx("craft_staff_water", "Kostur wody", "Spowalnia i moczy wrogów.", "staff_water", 1, 3, "Magia wody",
                    ("Wood", 4), ("Rune", 1), ("Herbs", 2)),
                MakeEx("craft_neon_heart", "Serce Neonu (artefakt)", "Fala neonowej magii dla Runomantów.", "artifact_neon_heart", 1, 8, "Artefakt",
                    ("NeonShard", 5), ("Rune", 3), ("Scrap", 4)),
                // --- Amunicja ---
                MakeEx("craft_arrows", "Strzały (x5)", "Strzały do łuku.", "Arrow", 5, 1, "Amunicja",
                    ("Wood", 1), ("Stone", 1)),
                MakeEx("craft_bolts", "Bełty (x4)", "Bełty do kuszy.", "Bolt", 4, 1, "Amunicja",
                    ("Wood", 1), ("Scrap", 1)),
                MakeEx("craft_bullets", "Naboje postapo (x3)", "Naboje ze złomu i neonu.", "Bullet", 3, 3, "Amunicja",
                    ("Scrap", 2), ("NeonShard", 1)),
                // --- Trucizny (gildia zabojcow) ---
                MakeEx("craft_poison_herb", "Trucizna ziołowa", "Trucizna na broń i jedzenie (3 ładunki).", "PoisonHerb", 3, 2, "Trucizna",
                    ("Herbs", 2)),
                MakeEx("craft_poison_neon", "Jad neonowy", "Silniejsza trucizna z neonu (3 ładunki).", "PoisonNeon", 3, 4, "Trucizna",
                    ("Herbs", 1), ("NeonShard", 1))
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

            DeliverCraftResult(recipe);
            CoreBridge.AddPlayerXp(recipe.xpReward);
            if (!_crafted.ContainsKey(recipe.resultItem))
                _crafted[recipe.resultItem] = new CraftedItem { itemId = recipe.resultItem, upgradeLevel = 0, bonusValue = 0f };

            QuestSystem.Instance?.ReportProgress(ObjectiveType.Craft, recipe.resultItem, 1);
            OnCrafted?.Invoke(recipe);
            return true;
        }

        /// <summary>Wynik craftingu: bron -> WeaponSystem, amunicja -> WeaponSystem, trucizna -> PoisonSystem, reszta -> zasoby/artefakty.</summary>
        private void DeliverCraftResult(CraftRecipe recipe)
        {
            LastNeon.Player.WeaponSystem weapons = FindObjectOfType<LastNeon.Player.WeaponSystem>();
            if (weapons != null)
            {
                if (LastNeon.Player.WeaponSystem.FindDefinition(recipe.resultItem) != null)
                {
                    weapons.GrantWeapon(recipe.resultItem);
                    return;
                }
                if (recipe.resultItem == "Arrow") { weapons.AddAmmo(LastNeon.Core.AmmoType.Arrow, recipe.resultAmount); return; }
                if (recipe.resultItem == "Bolt") { weapons.AddAmmo(LastNeon.Core.AmmoType.Bolt, recipe.resultAmount); return; }
                if (recipe.resultItem == "Bullet") { weapons.AddAmmo(LastNeon.Core.AmmoType.Bullet, recipe.resultAmount); return; }
                if (recipe.resultItem == "RuneBlade") { weapons.GrantWeapon("rune_blade"); return; }
            }
            LastNeon.Player.PoisonSystem poison = FindObjectOfType<LastNeon.Player.PoisonSystem>();
            if (poison != null)
            {
                if (recipe.resultItem == "PoisonHerb") { poison.GrantPoison(LastNeon.Player.PoisonType.HerbPoison, recipe.resultAmount); return; }
                if (recipe.resultItem == "PoisonNeon") { poison.GrantPoison(LastNeon.Player.PoisonType.NeonVenom, recipe.resultAmount); return; }
            }
            CoreBridge.AddResource(recipe.resultItem, recipe.resultAmount);
        }

        /// <summary>Ulepszenie broni przez crafting (poziomy, zywiol od poziomu 3).</summary>
        public bool UpgradeWeapon(string weaponId, LastNeon.Core.ElementType infuse = LastNeon.Core.ElementType.None)
        {
            LastNeon.Player.WeaponSystem weapons = FindObjectOfType<LastNeon.Player.WeaponSystem>();
            return weapons != null && weapons.TryUpgradeWeapon(weaponId, infuse);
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
