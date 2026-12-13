// Last Neon - SaveSystem.cs
// JSON zapis postepu per konto: poziom/XP/punkty/klasy/moralnosc/zasoby/region/pozycja.
using System;
using System.IO;
using UnityEngine;

namespace LastNeon.Core
{
    [Serializable]
    public class PlayerSaveData
    {
        public string accountId;
        public string displayName;
        public int level = 1;
        public int currentXp;
        public int skillPoints;
        public int intellectPoints;
        public int primaryClass = (int)PlayerClass.None;
        public int secondaryClass = (int)PlayerClass.None;
        public int morality;
        public int[] resources = new int[WorldConstants.ResourceCount];
        public int[] hotbar = new int[WorldConstants.HotbarSlots]; // -1 = pusty, inaczej (int)ResourceType
        public int regionId = (int)RegionId.BielskoBiala;
        public float posX;
        public float posY = 2f;
        public float posZ;
        public float health = 100f;
        public float hunger = 100f;
        public float energy = 100f;
        public float mana = 100f;
        public string savedUtc;

        // --- Archipelag / lodz (BoatTravel) ---
        public int boatType = -1;              // -1 = brak lodzi, inaczej (int)BoatType
        public float boatHealth = 100f;

        // --- Karma NEON-a (KarmaSystem): los = kim jestes, karma = co wraca ---
        public int karmaScore;                 // -100..100
        public int[] karmaPendingAmounts = new int[0];   // odlozone powroty karmy
        public float[] karmaPendingDue = new float[0];   // termin powrotu (minuty czasu gry)

        // --- Bron (WeaponSystem) ---
        public string[] ownedWeaponIds = new string[0];
        public int[] weaponUpgradeLevels = new int[0];
        public int[] weaponElements = new int[0];        // (int)ElementType per bron
        public string equippedWeaponId = "";
        public int[] ammoCounts = new int[3];            // Arrow, Bolt, Bullet
        public int poisonCharges;                        // ladunki trucizny na broni
        public int poisonType;                           // (int)PoisonType

        // --- Kariery i kontrakty (ContractSystem) ---
        public int careerPath;                           // (int)CareerPath: 0 brak, 1 lowca, 2 zabojca
        public int hunterReputation;
        public int assassinReputation;
        public string[] activeContractTargets = new string[0];
        public int[] activeContractTypes = new int[0];

        // --- Emergencja NEON-a (EmergentSystem): aktywne lancuchy interakcji systemow ---
        public string[] emergentChainRuleIds = new string[0];
        public string[] emergentChainScopes = new string[0];
        public float[] emergentChainIntensities = new float[0];

        // --- METASeedy (MetaSeedSystem): rdzenny seed NEON-a i swiata ---
        public int metaseedCoreGeneration;                 // generacja rdzenia seeda
        public float[] metaseedGenome = new float[0];      // genom rdzenia (18 genow, kolejnosc MetaSeedSystem.GeneNames)
        public bool metaseedFrozen;                        // zamrozona ewolucja seeda
        public int metaseedEvolutionCount;                 // cykle ewolucji seeda
        public int[] metaseedHistoryGenerations = new int[0];   // generacje rdzenia w historii (rollback)
        public float[] metaseedHistoryGenomes = new float[0];   // genomy historii splaszczone (18 genow x generacje)

        // --- Swiat po smierciach NPC (NpcDeathConsequences) ---
        public string[] deadNpcIds = new string[0];
        public string[] capturedNpcIds = new string[0];

        public PlayerSaveData()
        {
            for (int i = 0; i < hotbar.Length; i++) hotbar[i] = -1;
        }

        public static PlayerSaveData NewFor(PlayerAccount account)
        {
            var data = new PlayerSaveData
            {
                accountId = account != null ? account.accountId : "guest",
                displayName = account != null ? account.displayName : PlayerAccountManager.GuestName,
                savedUtc = DateTime.UtcNow.ToString("o")
            };
            if (account != null && account.isAdmin)
            {
                // Marcus: Runomanta-Lowca od poziomu 0 (admin beta).
                data.level = 0;
                data.primaryClass = (int)PlayerClass.Runomanta;
                data.secondaryClass = (int)PlayerClass.Lowca;
            }
            return data;
        }
    }

    public class SaveSystem : MonoBehaviour
    {
        private string SavePathFor(string accountId)
        {
            string safe = string.IsNullOrEmpty(accountId) ? "guest" : accountId;
            foreach (char c in Path.GetInvalidFileNameChars()) safe = safe.Replace(c, '_');
            return Path.Combine(Application.persistentDataPath, "lastneon_save_" + safe + ".json");
        }

        public bool HasSave(string accountId)
        {
            return File.Exists(SavePathFor(accountId));
        }

        public void Save(PlayerSaveData data)
        {
            if (data == null) return;
            data.savedUtc = DateTime.UtcNow.ToString("o");
            try
            {
                string json = JsonUtility.ToJson(data, true);
                File.WriteAllText(SavePathFor(data.accountId), json);
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] Blad zapisu: " + ex.Message);
            }
        }

        public PlayerSaveData Load(string accountId)
        {
            string path = SavePathFor(accountId);
            if (!File.Exists(path)) return null;
            try
            {
                string json = File.ReadAllText(path);
                PlayerSaveData data = JsonUtility.FromJson<PlayerSaveData>(json);
                if (data == null) return null;
                if (data.resources == null || data.resources.Length != WorldConstants.ResourceCount)
                {
                    int[] fixedRes = new int[WorldConstants.ResourceCount];
                    if (data.resources != null)
                        Array.Copy(data.resources, fixedRes, Mathf.Min(data.resources.Length, fixedRes.Length));
                    data.resources = fixedRes;
                }
                if (data.hotbar == null || data.hotbar.Length != WorldConstants.HotbarSlots)
                {
                    int[] fixedHot = new int[WorldConstants.HotbarSlots];
                    for (int i = 0; i < fixedHot.Length; i++) fixedHot[i] = -1;
                    if (data.hotbar != null)
                        Array.Copy(data.hotbar, fixedHot, Mathf.Min(data.hotbar.Length, fixedHot.Length));
                    data.hotbar = fixedHot;
                }
                return data;
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] Blad wczytania zapisu: " + ex.Message);
                return null;
            }
        }

        public PlayerSaveData LoadOrCreate(PlayerAccount account)
        {
            if (account == null) return PlayerSaveData.NewFor(null);
            PlayerSaveData existing = Load(account.accountId);
            if (existing != null) return existing;
            PlayerSaveData fresh = PlayerSaveData.NewFor(account);
            Save(fresh);
            return fresh;
        }

        public void DeleteSave(string accountId)
        {
            string path = SavePathFor(accountId);
            if (File.Exists(path)) File.Delete(path);
        }

        /// <summary>Eksport zapisu do stringa JSON (np. chmura / import-eksport w UI).</summary>
        public string ExportJson(PlayerSaveData data)
        {
            return data == null ? string.Empty : JsonUtility.ToJson(data, true);
        }

        public PlayerSaveData ImportJson(string json)
        {
            if (string.IsNullOrWhiteSpace(json)) return null;
            try { return JsonUtility.FromJson<PlayerSaveData>(json); }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] Import zapisu nieudany: " + ex.Message);
                return null;
            }
        }
    }
}
