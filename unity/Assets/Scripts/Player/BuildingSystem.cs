// Last Neon - BuildingSystem.cs
// Budowanie: fundament / sciana / dach / ognisko / skrzynia / stol rzemieslniczy.
// Naprawa = 30% kosztu budowy. Wzmocnienia antysejsmiczne 0-3.
// Budowle rejestruja sie do SeismicSystem (obrazenia od trzesien).
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.World;

namespace LastNeon.Player
{
    [Serializable]
    public class BuildingCost
    {
        public ResourceType[] types;
        public int[] amounts;

        public BuildingCost(ResourceType[] types, int[] amounts)
        {
            this.types = types;
            this.amounts = amounts;
        }

        public BuildingCost Scaled(float ratio)
        {
            int[] scaled = new int[amounts.Length];
            for (int i = 0; i < amounts.Length; i++)
                scaled[i] = Mathf.Max(1, Mathf.RoundToInt(amounts[i] * ratio));
            return new BuildingCost(types, scaled);
        }
    }

    /// <summary>Pojedynczy element budowli gracza.</summary>
    public class BuildingPiece : MonoBehaviour, IDamageable, IInteractable
    {
        public BuildingPieceType pieceType;
        public float maxHealth = 200f;
        public int antiSeismicLevel; // 0-3
        public string ownerAccountId;
        public RegionId region;

        public float Health { get; private set; }
        public bool IsCollapsed { get; private set; }
        public float HealthRatio { get { return maxHealth <= 0f ? 0f : Health / maxHealth; } }
        /// <summary>Slaba budowla: brak wzmocnien i niskie HP - moze sie zawalic przy magnitudzie >= 8.</summary>
        public bool IsWeak { get { return antiSeismicLevel <= 0 && HealthRatio < 0.5f; } }

        public string InteractionPrompt
        {
            get { return IsCollapsed ? "Ruina" : "Napraw (E)"; }
        }

        public event Action<BuildingPiece> OnCollapsed;
        public event Action<BuildingPiece> OnRepaired;

        private void Awake()
        {
            if (Health <= 0f) Health = maxHealth;
        }

        public void Initialize(BuildingPieceType type, string owner, RegionId regionId, float hp)
        {
            pieceType = type;
            ownerAccountId = owner;
            region = regionId;
            maxHealth = hp;
            Health = hp;
            antiSeismicLevel = 0;
            IsCollapsed = false;
        }

        public void TakeDamage(float amount, GameObject source)
        {
            if (IsCollapsed || amount <= 0f) return;
            Health = Mathf.Max(0f, Health - amount);
            if (Health <= 0f) Collapse();
        }

        /// <summary>
        /// Obrazenia sejsmiczne: stopniowe, max 40% max HP na jedno trzesienie,
        /// nigdy ponizej progu naprawy (10% max HP), chyba ze zawalenie (magnituda >= 8 i slaba budowla).
        /// Zwraca rzeczywiste obrazenia.
        /// </summary>
        public float ApplySeismicDamage(float requestedDamage, float magnitude)
        {
            if (IsCollapsed) return 0f;
            float resistance = 1f - antiSeismicLevel * 0.2f; // kazdy poziom -20% obrazen
            float damage = requestedDamage * Mathf.Clamp(resistance, 0.2f, 1f);
            damage = Mathf.Min(damage, maxHealth * 0.40f);

            bool canCollapse = magnitude >= 8f && IsWeak;
            float floorHealth = canCollapse ? 0f : maxHealth * 0.10f;
            float before = Health;
            Health = Mathf.Max(floorHealth, Health - damage);
            if (Health <= 0f) Collapse();
            return before - Health;
        }

        public void Collapse()
        {
            if (IsCollapsed) return;
            IsCollapsed = true;
            Health = 0f;
            transform.localScale = new Vector3(transform.localScale.x, transform.localScale.y * 0.35f, transform.localScale.z);
            if (OnCollapsed != null) OnCollapsed.Invoke(this);
        }

        public void RepairFull()
        {
            Health = maxHealth;
            IsCollapsed = false;
            if (OnRepaired != null) OnRepaired.Invoke(this);
        }

        public void Interact(GameObject user)
        {
            BuildingSystem system = user != null ? user.GetComponent<BuildingSystem>() : null;
            if (system != null) system.TryRepair(this);
        }
    }

    public class BuildingSystem : MonoBehaviour
    {
        [Header("Prefaby elementow")]
        public GameObject foundationPrefab;
        public GameObject wallPrefab;
        public GameObject roofPrefab;
        public GameObject campfirePrefab;
        public GameObject chestPrefab;
        public GameObject craftingTablePrefab;

        [Header("Budowanie")]
        public float buildRange = 5f;
        public float gridSize = 2f;

        private readonly List<BuildingPiece> _myPieces = new List<BuildingPiece>();
        public IReadOnlyList<BuildingPiece> MyPieces { get { return _myPieces; } }

        public event Action<BuildingPiece> OnPieceBuilt;

        public static BuildingCost GetBuildCost(BuildingPieceType type)
        {
            switch (type)
            {
                case BuildingPieceType.Foundation:
                    return new BuildingCost(new[] { ResourceType.Wood, ResourceType.Stone }, new[] { 4, 2 });
                case BuildingPieceType.Wall:
                    return new BuildingCost(new[] { ResourceType.Wood }, new[] { 3 });
                case BuildingPieceType.Roof:
                    return new BuildingCost(new[] { ResourceType.Wood, ResourceType.Cloth }, new[] { 3, 1 });
                case BuildingPieceType.Campfire:
                    return new BuildingCost(new[] { ResourceType.Wood, ResourceType.Stone }, new[] { 2, 3 });
                case BuildingPieceType.Chest:
                    return new BuildingCost(new[] { ResourceType.Wood, ResourceType.MetalScrap }, new[] { 4, 1 });
                case BuildingPieceType.CraftingTable:
                    return new BuildingCost(new[] { ResourceType.Wood, ResourceType.MetalScrap, ResourceType.RuneStone }, new[] { 5, 2, 1 });
                default:
                    return new BuildingCost(new ResourceType[0], new int[0]);
            }
        }

        public static float GetPieceHealth(BuildingPieceType type)
        {
            switch (type)
            {
                case BuildingPieceType.Foundation: return 300f;
                case BuildingPieceType.Wall: return 200f;
                case BuildingPieceType.Roof: return 150f;
                case BuildingPieceType.Campfire: return 80f;
                case BuildingPieceType.Chest: return 120f;
                case BuildingPieceType.CraftingTable: return 150f;
                default: return 100f;
            }
        }

        /// <summary>Buduj element przed graczem (przyciagniety do siatki). Pobiera koszt z Inventory. Na morzu budowac nie wolno.</summary>
        public bool TryBuild(BuildingPieceType type)
        {
            Inventory inventory = GetComponent<Inventory>();
            if (inventory == null) return false;
            // Archipelag: domy tylko na ladzie wysp (morze nie utrzyma fundamentu).
            WorldMap map = GameManager.Instance != null ? GameManager.Instance.worldMap : FindObjectOfType<WorldMap>();
            if (map != null && map.IsSeaAtPosition(GetBuildPosition())) return false;
            if (map != null && map.GetLandRegionAtPosition(GetBuildPosition()) == null) return false;
            BuildingCost cost = GetBuildCost(type);
            if (!inventory.TryPayCost(cost.types, cost.amounts)) return false;

            GameObject prefab = GetPrefab(type);
            Vector3 pos = GetBuildPosition();
            GameObject obj;
            if (prefab != null)
            {
                obj = Instantiate(prefab, pos, transform.rotation);
            }
            else
            {
                obj = GameObject.CreatePrimitive(PrimitiveType.Cube);
                obj.transform.position = pos;
                obj.transform.localScale = new Vector3(gridSize, 1f, gridSize);
            }
            obj.name = "Building_" + type;

            BuildingPiece piece = obj.GetComponent<BuildingPiece>();
            if (piece == null) piece = obj.AddComponent<BuildingPiece>();
            string owner = GameManager.Instance != null && GameManager.Instance.CurrentAccount != null
                ? GameManager.Instance.CurrentAccount.accountId : "unknown";
            RegionId region = GameManager.Instance != null ? GameManager.Instance.CurrentPlayerRegion() : RegionId.BielskoBiala;
            piece.Initialize(type, owner, region, GetPieceHealth(type));

            _myPieces.Add(piece);
            RegisterWithSeismicSystem(piece);
            if (OnPieceBuilt != null) OnPieceBuilt.Invoke(piece);

            FateSystem fate = GetComponent<FateSystem>();
            if (fate != null) fate.CommitDeed(DeedType.BuildShelter, "Budowa: " + type);
            return true;
        }

        /// <summary>Naprawa: 30% kosztu budowy. Daje czysty czyn RepairBuilding.</summary>
        public bool TryRepair(BuildingPiece piece)
        {
            if (piece == null) return false;
            Inventory inventory = GetComponent<Inventory>();
            if (inventory == null) return false;
            BuildingCost repairCost = GetBuildCost(piece.pieceType).Scaled(WorldConstants.BuildingRepairCostRatio);
            if (!inventory.TryPayCost(repairCost.types, repairCost.amounts)) return false;
            piece.RepairFull();
            FateSystem fate = GetComponent<FateSystem>();
            if (fate != null) fate.CommitDeed(DeedType.RepairBuilding, "Naprawa: " + piece.pieceType);
            return true;
        }

        /// <summary>Wzmocnienie antysejsmiczne +1 (max 3). Koszt: kamien + zlom.</summary>
        public bool TryReinforce(BuildingPiece piece)
        {
            if (piece == null || piece.antiSeismicLevel >= WorldConstants.MaxAntiSeismicLevel) return false;
            Inventory inventory = GetComponent<Inventory>();
            if (inventory == null) return false;
            int next = piece.antiSeismicLevel + 1;
            if (!inventory.TryPayCost(
                new[] { ResourceType.Stone, ResourceType.MetalScrap },
                new[] { 3 * next, 2 * next })) return false;
            piece.antiSeismicLevel = next;
            return true;
        }

        private Vector3 GetBuildPosition()
        {
            Vector3 raw = transform.position + transform.forward * 2.5f;
            float x = Mathf.Round(raw.x / gridSize) * gridSize;
            float z = Mathf.Round(raw.z / gridSize) * gridSize;
            return new Vector3(x, transform.position.y, z);
        }

        private GameObject GetPrefab(BuildingPieceType type)
        {
            switch (type)
            {
                case BuildingPieceType.Foundation: return foundationPrefab;
                case BuildingPieceType.Wall: return wallPrefab;
                case BuildingPieceType.Roof: return roofPrefab;
                case BuildingPieceType.Campfire: return campfirePrefab;
                case BuildingPieceType.Chest: return chestPrefab;
                case BuildingPieceType.CraftingTable: return craftingTablePrefab;
                default: return null;
            }
        }

        private void RegisterWithSeismicSystem(BuildingPiece piece)
        {
            SeismicSystem seismic = GameManager.Instance != null ? GameManager.Instance.seismicSystem : null;
            if (seismic == null) seismic = FindObjectOfType<SeismicSystem>();
            if (seismic != null) seismic.RegisterBuilding(piece);
        }
    }
}
