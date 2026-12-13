// Last Neon - GameTypes.cs
// Wspolne typy, enumy i struktury danych dla calej gry.
// Unity 2022/2023 LTS, URP.
using System;
using System.Collections.Generic;
using UnityEngine;

namespace LastNeon.Core
{
    /// <summary>Klasy postaci. Admin Marcus: Runomanta + Lowca od 0 lvl. Echo: Technomanta.</summary>
    public enum PlayerClass
    {
        None = 0,
        Zlomiarz = 1,    // Zlomiarz - scavenger / craft z ruin
        Runomanta = 2,   // magia runiczna
        Lowca = 3,       // Lowca - tropienie, luk, stworzenia
        Technik = 4,     // Technik / Technomanta - maszyny, neon
        Medyk = 5,       // leczenie, ziola, alchemia
        Wojownik = 6     // walka wrecz, obrona
    }

    /// <summary>Trzy kamery przelaczane jednym przyciskiem C.</summary>
    public enum CameraMode
    {
        FirstPerson = 0,
        ThirdPerson = 1,
        Isometric = 2
    }

    /// <summary>8 zasobow gry. Kolejnosc = kolejnosc w Inventory / hotbarze.</summary>
    public enum ResourceType
    {
        Wood = 0,        // Drewno
        Stone = 1,       // Kamien
        MetalScrap = 2,  // Zlom metalowy
        NeonCrystal = 3, // Krysztal neonowy
        RuneStone = 4,   // Kamien runiczny
        Herbs = 5,       // Ziola
        Food = 6,        // Zywnosc
        Cloth = 7        // Tkanina
    }

    /// <summary>Sciezka losu na podstawie moralnosci -100..100.</summary>
    public enum FatePath
    {
        Clean = 0,    // czysty / niewinny (>= 25)
        Neutral = 1,  // neutralny (-24..24)
        Guilty = 2    // winny (<= -25)
    }

    /// <summary>Czyny oceniane przez system losu i NEON-a.</summary>
    public enum DeedType
    {
        None = 0,
        HelpNPC = 1,
        HealPlayer = 2,
        RescueFromEarthquake = 3,
        BuildShelter = 4,
        PlantTree = 5,
        ShareFood = 6,
        DefeatHostileCreature = 7,
        Steal = 8,
        LootRuin = 9,
        LootEarthquakeRuin = 10,
        AttackInnocent = 11,
        KillInnocent = 12,
        DestroyPlayerBuilding = 13,
        DestroyNature = 14,
        RepairBuilding = 15,
        CompleteQuest = 16,
        KillInSelfDefense = 17,      // zabojstwo w samoobronie - lagodniej niz niewinny
        CaptureBountyTarget = 18,    // pojmanie zywcem celu z listu gonczego
        CompleteBountyContract = 19, // kontrakt lowcy nagrod na winnego
        CompleteAssassinContract = 20,// kontrakt gildii zabojcow (NEON widzi prawde)
        PoisonKill = 21,             // zabojstwo trucizna - ciezszy czyn winny
        BuryCorpse = 22,             // pochowek ciala
        ProtectNPC = 23,             // ochrona NPC przed zagrozeniem
        RedeemPath = 24,             // odkupienie: porzucenie sciezki zabojcy
        BetrayGuild = 25             // zdrada gildii (zlamanie przysiegi)
    }

    /// <summary>7 wysp archipelagu Meta Universum. Regiony zyja na wyspach, miedzy nimi morze.</summary>
    public enum IslandId
    {
        Poludniowa = 0,  // Bielsko-Biala, Katowice, Krakow, Rzeszow (gory)
        Centralna = 1,   // Lodz, Warszawa
        Zachodnia = 2,   // Opole, Wroclaw, Zielona Gora, Poznan, Gorzow
        Polnocna = 3,    // Szczecin, Bydgoszcz, Torun, Gdansk (wybrzeze)
        Jezior = 4,      // Olsztyn / Mazury
        Puszczy = 5,     // Bialystok / Puszcza Bialowieska
        Wschodnia = 6    // Kielce, Lublin
    }

    /// <summary>Kategorie broni (WeaponSystem).</summary>
    public enum WeaponCategory
    {
        Melee = 0,   // biala: topory, maczety, wlocznie, mloty
        Ranged = 1,  // dystansowa: luki, kusze, bron palna postapo
        Magic = 2    // magiczna: kostury runiczne, artefakty
    }

    /// <summary>Amunicja broni dystansowej (crafting + zuzycie).</summary>
    public enum AmmoType
    {
        None = 0,
        Arrow = 1,   // strzaly (luk)
        Bolt = 2,    // belty (kusza)
        Bullet = 3   // naboje postapo (pistolet / karabin)
    }

    /// <summary>Zywiol broni: ogien podpala, woda spowalnia/moczy, neon rani magicznie i swieci.</summary>
    public enum ElementType
    {
        None = 0,
        Fire = 1,
        Water = 2,
        Neon = 3
    }

    /// <summary>19 regionow Meta Universum (Polska).</summary>
    public enum RegionId
    {
        BielskoBiala = 0,
        Krakow = 1,
        Wroclaw = 2,
        Warszawa = 3,
        Gdansk = 4,
        Poznan = 5,
        Lodz = 6,
        Szczecin = 7,
        Lublin = 8,
        Katowice = 9,
        Bialystok = 10,
        Rzeszow = 11,
        Torun = 12,
        Bydgoszcz = 13,
        Opole = 14,
        Kielce = 15,
        Olsztyn = 16,
        Gorzow = 17,
        ZielonaGora = 18
    }

    public enum WeatherType
    {
        Clear = 0,
        Rain = 1,
        Snow = 2,
        NeonStorm = 3,
        Drizzle = 4   // mzawka - czesty deszcz archipelagu (art direction: swiat deszczu)
    }

    public enum BiomeType
    {
        Lowland = 0,       // niziny
        Mountains = 1,     // gory (Tatry, Sudety, Beskidy)
        LakeDistrict = 2,  // Mazury
        RiverValley = 3,   // Wisla / Odra / Warta
        PrimevalForest = 4,// Puszcza Bialowieska
        BalticCoast = 5,   // Baltyk
        Highlands = 6,     // wyzyny
        NeonRuins = 7      // neonowe ruiny miast
    }

    public enum BuildingPieceType
    {
        Foundation = 0,
        Wall = 1,
        Roof = 2,
        Campfire = 3,
        Chest = 4,
        CraftingTable = 5
    }

    public enum CreatureType
    {
        NeonWolf = 0,
        RunicFirefly = 1,
        Golem = 2,
        RunicRaven = 3,
        HostileMutant = 4
    }

    public enum GameState
    {
        Boot = 0,
        MainMenu = 1,
        Loading = 2,
        Playing = 3,
        Paused = 4,
        Dead = 5
    }

    /// <summary>Stala konfiguracja swiata Meta Universum.</summary>
    public static class WorldConstants
    {
        public const float WorldSizeMeters = 7500f;          // 7,5 x 7,5 km
        public const float WorldPerimeterMeters = 30000f;    // obwod 30 km
        public const float WalkSpeedMetersPerSecond = 1.67f; // ~6 km/h
        // 30000 / 1.67 / 3600 ~= 5 h pieszo wokol swiata
        public const float PerimeterWalkHours = 5f;
        public const int TargetFrameRate = 30;
        public const int RegionCount = 19;
        public const int ResourceCount = 8;
        public const int HotbarSlots = 8;
        public const int DualClassLevel = 60;
        public const int MaxLevel = 100;
        public const float BuildingRepairCostRatio = 0.30f;  // naprawa = 30% kosztu budowy
        public const int MaxAntiSeismicLevel = 3;

        // --- Archipelag ---
        public const int IslandCount = 7;
        public const float SeaLevelMeters = 0f;              // poziom morza miedzy wyspami
        public const float ArchipelagoExploreHours = 5f;     // zwiedzenie calego archipelagu ~5 h
        public const float RaftSpeedMps = 3.5f;              // tratwa
        public const float SailboatSpeedMps = 6f;            // lodz zaglowa
        public const float NeonBoatSpeedMps = 9.5f;          // lodz neonowa
        public const int MaxWeaponUpgradeLevel = 5;
    }

    /// <summary>Wagi moralne czynow. Dodatnie = czyste, ujemne = winne.</summary>
    public static class DeedWeights
    {
        private static readonly Dictionary<DeedType, int> Weights = new Dictionary<DeedType, int>
        {
            { DeedType.HelpNPC, 5 },
            { DeedType.HealPlayer, 8 },
            { DeedType.RescueFromEarthquake, 12 },
            { DeedType.BuildShelter, 4 },
            { DeedType.PlantTree, 3 },
            { DeedType.ShareFood, 4 },
            { DeedType.DefeatHostileCreature, 3 },
            { DeedType.Steal, -6 },
            { DeedType.LootRuin, -3 },
            { DeedType.LootEarthquakeRuin, -10 },
            { DeedType.AttackInnocent, -12 },
            { DeedType.KillInnocent, -25 },
            { DeedType.DestroyPlayerBuilding, -15 },
            { DeedType.DestroyNature, -5 },
            { DeedType.RepairBuilding, 3 },
            { DeedType.CompleteQuest, 5 },
            { DeedType.KillInSelfDefense, -3 },
            { DeedType.CaptureBountyTarget, 10 },
            { DeedType.CompleteBountyContract, 8 },
            { DeedType.CompleteAssassinContract, -20 },
            { DeedType.PoisonKill, -22 },
            { DeedType.BuryCorpse, 6 },
            { DeedType.ProtectNPC, 6 },
            { DeedType.RedeemPath, 10 },
            { DeedType.BetrayGuild, -2 }
        };

        public static int GetWeight(DeedType deed)
        {
            int w;
            return Weights.TryGetValue(deed, out w) ? w : 0;
        }
    }

    /// <summary>DTO czynu wysylane do NEON-a (endpoint /deed).</summary>
    [Serializable]
    public class DeedReport
    {
        public string accountId;
        public string playerName;
        public string deedType;
        public int weight;
        public int moralityAfter;
        public string regionId;
        public float posX;
        public float posY;
        public float posZ;
        public string timestampUtc;
        public string note;

        public DeedReport() { }

        public DeedReport(string accountId, string playerName, DeedType deed, int moralityAfter, RegionId region, Vector3 pos, string note)
        {
            this.accountId = accountId;
            this.playerName = playerName;
            this.deedType = deed.ToString();
            this.weight = DeedWeights.GetWeight(deed);
            this.moralityAfter = moralityAfter;
            this.regionId = region.ToString();
            this.posX = pos.x;
            this.posY = pos.y;
            this.posZ = pos.z;
            this.timestampUtc = DateTime.UtcNow.ToString("o");
            this.note = note ?? string.Empty;
        }
    }

    /// <summary>
    /// Interfejs klienta NEON-a. Implementuje go NeonCoreClient z namespace LastNeon.NEON
    /// (tworzony w osobnym torze). Core nie zalezy kompilacyjnie od tamtej klasy:
    /// GameManager wykrywa ja w runtime i podpina pod ten interfejs.
    /// Endpointy serwera: /deed, /world-state, /evolve, /earthquake, /qbrain/*, /qpy/*,
    /// /sci/*, /metaseed/*, /responsibility/*, /reputation.
    /// </summary>
    public interface INeonCoreClient
    {
        bool IsConnected { get; }
        void ReportDeed(DeedReport report);
        void RequestWorldState(Action<string> onJson, Action<string> onError);
        void TriggerEarthquake(RegionId region, float magnitude);
        void RequestEvolutionCycle();
    }

    /// <summary>Definicja regionu swiata (wypelniana w WorldMap).</summary>
    [Serializable]
    public class RegionDefinition
    {
        public RegionId id;
        public string displayName;
        public IslandId island;         // wyspa archipelagu, na ktorej lezy region
        public BiomeType biome;
        public Vector2 center;          // srodek w metrach swiata (x,z)
        public Vector2 size;            // rozmiar prostokata granicznego
        public float neonLevel;         // 0..1 natezenie neonu
        public float magicLevel;        // 0..1 magia
        public float dangerLevel;       // 0..1 zagrozenie
        public float vegetationLevel;   // 0..1 roslinnosc
        public int seismicLevel;        // 0 = bezpieczny, >0 = sejsmiczny
        public float baseTemperatureC;  // srednia temperatura regionu

        public bool IsSeismic { get { return seismicLevel > 0; } }
        public bool IsSafeFromEarthquakes { get { return seismicLevel <= 0; } }

        public bool Contains(Vector3 worldPos)
        {
            float halfX = size.x * 0.5f;
            float halfZ = size.y * 0.5f;
            return worldPos.x >= center.x - halfX && worldPos.x <= center.x + halfX
                && worldPos.z >= center.y - halfZ && worldPos.z <= center.y + halfZ;
        }

        public Vector3 Center3D(float y)
        {
            return new Vector3(center.x, y, center.y);
        }
    }

    /// <summary>Dane konta gracza (lokalne). Haslo tylko jako hash z sola.</summary>
    [Serializable]
    public class PlayerAccount
    {
        public string accountId;
        public string displayName;
        public string passwordHash;
        public string salt;
        public bool isAdmin;
        public bool isGuest;
        public string createdUtc;
        public string lastLoginUtc;
    }

    /// <summary>Polskie nazwy wyswietlane dla enumow (UI).</summary>
    public static class PolishNames
    {
        public static string ForClass(PlayerClass c)
        {
            switch (c)
            {
                case PlayerClass.Zlomiarz: return "Złomiarz";
                case PlayerClass.Runomanta: return "Runomanta";
                case PlayerClass.Lowca: return "Łowca";
                case PlayerClass.Technik: return "Technik";
                case PlayerClass.Medyk: return "Medyk";
                case PlayerClass.Wojownik: return "Wojownik";
                default: return "Brak klasy";
            }
        }

        public static string ForResource(ResourceType r)
        {
            switch (r)
            {
                case ResourceType.Wood: return "Drewno";
                case ResourceType.Stone: return "Kamień";
                case ResourceType.MetalScrap: return "Złom metalowy";
                case ResourceType.NeonCrystal: return "Kryształ neonowy";
                case ResourceType.RuneStone: return "Kamień runiczny";
                case ResourceType.Herbs: return "Zioła";
                case ResourceType.Food: return "Żywność";
                case ResourceType.Cloth: return "Tkanina";
                default: return r.ToString();
            }
        }

        public static string ForFate(FatePath f)
        {
            switch (f)
            {
                case FatePath.Clean: return "Czysty";
                case FatePath.Guilty: return "Winny";
                default: return "Neutralny";
            }
        }

        public static string ForIsland(IslandId island)
        {
            switch (island)
            {
                case IslandId.Poludniowa: return "Wyspa Południowa";
                case IslandId.Centralna: return "Wyspa Centralna";
                case IslandId.Zachodnia: return "Wyspa Zachodnia";
                case IslandId.Polnocna: return "Wyspa Północna";
                case IslandId.Jezior: return "Wyspa Jezior";
                case IslandId.Puszczy: return "Wyspa Puszczy";
                case IslandId.Wschodnia: return "Wyspa Wschodnia";
                default: return island.ToString();
            }
        }

        public static string ForElement(ElementType element)
        {
            switch (element)
            {
                case ElementType.Fire: return "Ogień";
                case ElementType.Water: return "Woda";
                case ElementType.Neon: return "Neon";
                default: return "Brak żywiołu";
            }
        }

        public static string ForAmmo(AmmoType ammo)
        {
            switch (ammo)
            {
                case AmmoType.Arrow: return "Strzały";
                case AmmoType.Bolt: return "Bełty";
                case AmmoType.Bullet: return "Naboje";
                default: return "Brak amunicji";
            }
        }
    }
}
