// Last Neon - Progression.cs
// XP (krzywa 100 * L^1.6), poziomy, punkty umiejetnosci i intelektu, klasy,
// podwojna klasa po 60 lvl. Admin Marcus: Runomanta-Lowca od 0 lvl.
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class Progression : MonoBehaviour
    {
        public int Level { get; private set; }
        public int CurrentXp { get; private set; }
        public int SkillPoints { get; private set; }
        public int IntellectPoints { get; private set; }
        public PlayerClass PrimaryClass { get; private set; }
        public PlayerClass SecondaryClass { get; private set; }
        public bool IsAdminMarcus { get; private set; }

        public event Action<int> OnLevelUp;          // nowy poziom
        public event Action OnProgressionChanged;

        private void Awake()
        {
            Level = 1;
            CurrentXp = 0;
            PrimaryClass = PlayerClass.None;
            SecondaryClass = PlayerClass.None;
        }

        /// <summary>XP potrzebne do przejscia z poziomu L na L+1: 100 * L^1.6.</summary>
        public static int XpRequiredForLevel(int level)
        {
            int l = Mathf.Max(1, level);
            return Mathf.RoundToInt(100f * Mathf.Pow(l, 1.6f));
        }

        public int XpToNextLevel { get { return XpRequiredForLevel(Level); } }

        // Aliasy dla mostow innych torow (CoreBridge szuka XP / XPToNextLevel / IsAdmin / AddXP).
        public int XP { get { return CurrentXp; } }
        public int XPToNextLevel { get { return XpRequiredForLevel(Level); } }
        public bool IsAdmin { get { return IsAdminMarcus; } }

        public void AddXP(int amount)
        {
            AddXp(amount);
        }
        public bool CanChooseSecondClass { get { return Level >= WorldConstants.DualClassLevel && SecondaryClass == PlayerClass.None; } }
        public bool HasDualClass { get { return SecondaryClass != PlayerClass.None; } }

        public void AddXp(int amount)
        {
            if (amount <= 0) return;
            if (Level >= WorldConstants.MaxLevel && !IsAdminMarcus) return;
            CurrentXp += amount;

            while (CurrentXp >= XpRequiredForLevel(Level))
            {
                CurrentXp -= XpRequiredForLevel(Level);
                Level++;
                SkillPoints += 2;
                IntellectPoints += 1;
                if (OnLevelUp != null) OnLevelUp.Invoke(Level);
                if (Level >= WorldConstants.MaxLevel && !IsAdminMarcus) break;
            }
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
        }

        public bool ChoosePrimaryClass(PlayerClass chosen)
        {
            if (chosen == PlayerClass.None) return false;
            if (PrimaryClass != PlayerClass.None && !IsAdminMarcus) return false;
            PrimaryClass = chosen;
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
            return true;
        }

        /// <summary>Podwojna klasa: dostepna od 60 lvl (Marcus ma ja od 0 jako admin).</summary>
        public bool ChooseSecondClass(PlayerClass chosen)
        {
            if (chosen == PlayerClass.None || chosen == PrimaryClass) return false;
            if (!CanChooseSecondClass && !IsAdminMarcus) return false;
            SecondaryClass = chosen;
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
            return true;
        }

        public bool SpendSkillPoint()
        {
            if (SkillPoints <= 0) return false;
            SkillPoints--;
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
            return true;
        }

        public bool SpendIntellectPoint()
        {
            if (IntellectPoints <= 0) return false;
            IntellectPoints--;
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
            return true;
        }

        public bool HasClass(PlayerClass c)
        {
            return PrimaryClass == c || SecondaryClass == c;
        }

        /// <summary>Admin Marcus: Runomanta + Lowca od poziomu 0, hojne punkty startowe do testow bety.</summary>
        public void SetupAsAdminMarcus()
        {
            IsAdminMarcus = true;
            Level = 0;
            CurrentXp = 0;
            PrimaryClass = PlayerClass.Runomanta;
            SecondaryClass = PlayerClass.Lowca;
            SkillPoints = Mathf.Max(SkillPoints, 20);
            IntellectPoints = Mathf.Max(IntellectPoints, 20);
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
        }

        // ---------- Zapis ----------

        public void LoadFromSave(PlayerSaveData save)
        {
            if (save == null) return;
            Level = Mathf.Clamp(save.level, 0, WorldConstants.MaxLevel);
            CurrentXp = Mathf.Max(0, save.currentXp);
            SkillPoints = Mathf.Max(0, save.skillPoints);
            IntellectPoints = Mathf.Max(0, save.intellectPoints);
            PrimaryClass = (PlayerClass)save.primaryClass;
            SecondaryClass = (PlayerClass)save.secondaryClass;
            if (OnProgressionChanged != null) OnProgressionChanged.Invoke();
        }

        public void SaveTo(PlayerSaveData save)
        {
            if (save == null) return;
            save.level = Level;
            save.currentXp = CurrentXp;
            save.skillPoints = SkillPoints;
            save.intellectPoints = IntellectPoints;
            save.primaryClass = (int)PrimaryClass;
            save.secondaryClass = (int)SecondaryClass;
        }
    }
}
