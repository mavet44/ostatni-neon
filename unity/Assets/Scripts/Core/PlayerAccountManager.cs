// Last Neon - PlayerAccountManager.cs
// Konta lokalne: tworzenie, logowanie, hash hasla (SHA-256 + sol), admin Marcus, gosc.
using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using UnityEngine;

namespace LastNeon.Core
{
    [Serializable]
    internal class AccountDatabase
    {
        public List<PlayerAccount> accounts = new List<PlayerAccount>();
    }

    public class PlayerAccountManager : MonoBehaviour
    {
        public const string AdminName = "Marcus";
        public const string GuestName = "Gość";

        private const string FileName = "lastneon_accounts.json";

        private AccountDatabase _db = new AccountDatabase();
        private string FilePath { get { return Path.Combine(Application.persistentDataPath, FileName); } }

        public PlayerAccount CurrentAccount { get; private set; }
        public bool IsLoggedIn { get { return CurrentAccount != null; } }
        public bool IsCurrentAdmin { get { return CurrentAccount != null && CurrentAccount.isAdmin; } }

        public event Action<PlayerAccount> OnLogin;
        public event Action OnLogout;

        private void Awake()
        {
            LoadDatabase();
            EnsureAdminAccount();
        }

        // ---------- Tworzenie / logowanie ----------

        public bool CreateAccount(string displayName, string password, out string error)
        {
            error = string.Empty;
            if (string.IsNullOrWhiteSpace(displayName)) { error = "Podaj nazwę konta."; return false; }
            if (password == null || password.Length < 4) { error = "Hasło musi mieć co najmniej 4 znaki."; return false; }
            if (FindByName(displayName) != null) { error = "Konto o tej nazwie już istnieje."; return false; }

            string salt = GenerateSalt();
            var account = new PlayerAccount
            {
                accountId = Guid.NewGuid().ToString("N"),
                displayName = displayName.Trim(),
                salt = salt,
                passwordHash = HashPassword(password, salt),
                isAdmin = string.Equals(displayName.Trim(), AdminName, StringComparison.OrdinalIgnoreCase),
                isGuest = false,
                createdUtc = DateTime.UtcNow.ToString("o"),
                lastLoginUtc = string.Empty
            };
            _db.accounts.Add(account);
            SaveDatabase();
            return true;
        }

        public bool Login(string displayName, string password, out string error)
        {
            error = string.Empty;
            PlayerAccount account = FindByName(displayName);
            if (account == null) { error = "Nie znaleziono konta."; return false; }
            if (!string.Equals(HashPassword(password ?? string.Empty, account.salt), account.passwordHash, StringComparison.Ordinal))
            {
                error = "Błędne hasło.";
                return false;
            }
            account.lastLoginUtc = DateTime.UtcNow.ToString("o");
            SaveDatabase();
            SetCurrent(account);
            return true;
        }

        /// <summary>Logowanie goscia: konto tymczasowe bez hasla, bez zapisu na dysk kont.</summary>
        public PlayerAccount LoginAsGuest()
        {
            var guest = new PlayerAccount
            {
                accountId = "guest_" + Guid.NewGuid().ToString("N"),
                displayName = GuestName,
                passwordHash = string.Empty,
                salt = string.Empty,
                isAdmin = false,
                isGuest = true,
                createdUtc = DateTime.UtcNow.ToString("o"),
                lastLoginUtc = DateTime.UtcNow.ToString("o")
            };
            SetCurrent(guest);
            return guest;
        }

        /// <summary>Logowanie admina Marcusa (Runomanta-Lowca od 0 lvl, beta live-test).</summary>
        public bool LoginAsAdminMarcus(string password, out string error)
        {
            return Login(AdminName, password, out error);
        }

        /// <summary>
        /// Konto dla logowania zewnetrznego (ekran logowania UI juz zweryfikowal haslo
        /// i zapisal dane w PlayerPrefs). Tworzy konto Core jesli go nie ma.
        /// </summary>
        public PlayerAccount GetOrCreateExternalAccount(string displayName, bool isAdmin)
        {
            if (string.IsNullOrWhiteSpace(displayName)) return LoginAsGuest();
            PlayerAccount existing = FindByName(displayName);
            if (existing != null)
            {
                if (isAdmin && !existing.isAdmin)
                {
                    existing.isAdmin = true;
                    SaveDatabase();
                }
                existing.lastLoginUtc = DateTime.UtcNow.ToString("o");
                SaveDatabase();
                SetCurrent(existing);
                return existing;
            }
            string salt = GenerateSalt();
            var account = new PlayerAccount
            {
                accountId = Guid.NewGuid().ToString("N"),
                displayName = displayName.Trim(),
                salt = salt,
                passwordHash = HashPassword(Guid.NewGuid().ToString("N"), salt),
                isAdmin = isAdmin,
                isGuest = false,
                createdUtc = DateTime.UtcNow.ToString("o"),
                lastLoginUtc = DateTime.UtcNow.ToString("o")
            };
            _db.accounts.Add(account);
            SaveDatabase();
            SetCurrent(account);
            return account;
        }

        public void Logout()
        {
            CurrentAccount = null;
            if (OnLogout != null) OnLogout.Invoke();
        }

        private void SetCurrent(PlayerAccount account)
        {
            CurrentAccount = account;
            if (OnLogin != null) OnLogin.Invoke(account);
        }

        // ---------- Admin ----------

        private void EnsureAdminAccount()
        {
            if (FindByName(AdminName) != null) return;
            string error;
            // Haslo startowe admina ustawiane lokalnie przy pierwszym uruchomieniu;
            // w buildzie produkcyjnym Marcus zmienia je przy pierwszym logowaniu.
            CreateAccount(AdminName, "marcus-admin", out error);
            PlayerAccount admin = FindByName(AdminName);
            if (admin != null)
            {
                admin.isAdmin = true;
                SaveDatabase();
            }
        }

        // ---------- Pomocnicze ----------

        public PlayerAccount FindByName(string displayName)
        {
            if (string.IsNullOrWhiteSpace(displayName)) return null;
            string wanted = displayName.Trim();
            for (int i = 0; i < _db.accounts.Count; i++)
            {
                if (string.Equals(_db.accounts[i].displayName, wanted, StringComparison.OrdinalIgnoreCase))
                    return _db.accounts[i];
            }
            return null;
        }

        public PlayerAccount FindById(string accountId)
        {
            for (int i = 0; i < _db.accounts.Count; i++)
            {
                if (_db.accounts[i].accountId == accountId) return _db.accounts[i];
            }
            return null;
        }

        public IReadOnlyList<PlayerAccount> AllAccounts { get { return _db.accounts; } }

        public static string HashPassword(string password, string salt)
        {
            using (SHA256 sha = SHA256.Create())
            {
                byte[] bytes = Encoding.UTF8.GetBytes(salt + ":" + password);
                byte[] hash = sha.ComputeHash(bytes);
                var sb = new StringBuilder(hash.Length * 2);
                for (int i = 0; i < hash.Length; i++) sb.Append(hash[i].ToString("x2"));
                return sb.ToString();
            }
        }

        private static string GenerateSalt()
        {
            byte[] buf = new byte[16];
            using (RandomNumberGenerator rng = RandomNumberGenerator.Create())
            {
                rng.GetBytes(buf);
            }
            return Convert.ToBase64String(buf);
        }

        // ---------- Persystencja ----------

        private void LoadDatabase()
        {
            try
            {
                if (!File.Exists(FilePath)) { _db = new AccountDatabase(); return; }
                string json = File.ReadAllText(FilePath);
                AccountDatabase loaded = JsonUtility.FromJson<AccountDatabase>(json);
                _db = loaded ?? new AccountDatabase();
                if (_db.accounts == null) _db.accounts = new List<PlayerAccount>();
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] Nie udalo sie wczytac kont: " + ex.Message);
                _db = new AccountDatabase();
            }
        }

        private void SaveDatabase()
        {
            try
            {
                string json = JsonUtility.ToJson(_db, true);
                File.WriteAllText(FilePath, json);
            }
            catch (Exception ex)
            {
                Debug.LogWarning("[LastNeon] Nie udalo sie zapisac kont: " + ex.Message);
            }
        }
    }
}
