// Last Neon — LoginScreen: local account creation/login, class and region
// selection, progress saving (PlayerPrefs + JSON export/import). The account
// named "Marcus" is the admin version used for live beta testing.
using System;
using System.IO;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;
using LastNeon.NEON;

namespace LastNeon.UI
{
    [Serializable]
    public class PlayerAccount
    {
        public string username = "";
        public string passwordHash = "";
        public string playerClass = "Zlomiarz";   // PlayerClass name (LastNeon.Core)
        public string region = "BielskoBiala";    // RegionId name (LastNeon.Core)
        public bool isAdmin;
        public int level = 1;
        public float fateScore;
        public long createdUnix;
        public long lastLoginUnix;
    }

    public class LoginScreen : MonoBehaviour
    {
        [Header("UI")]
        public InputField usernameField;
        public InputField passwordField;
        public Dropdown classDropdown;
        public Dropdown regionDropdown;
        public Button loginButton;
        public Button createAccountButton;
        public Button exportButton;
        public Button importButton;
        public Text statusText;
        public Text adminBadgeText;

        [Header("Flow")]
        public string gameScene = "Game";
        public string adminUsername = "Marcus";

        // Mirrors PlayerClass / RegionId from LastNeon.Core.GameTypes.
        // Real PlayerClass names from LastNeon.Core.GameTypes.
        public string[] playerClasses = { "Zlomiarz", "Runomanta", "Lowca", "Technik", "Medyk", "Wojownik" };
        // Real RegionId names (19 regions) from LastNeon.Core.GameTypes.
        public string[] regions =
        {
            "BielskoBiala", "Krakow", "Wroclaw", "Warszawa", "Gdansk", "Poznan",
            "Lodz", "Szczecin", "Lublin", "Katowice", "Bialystok", "Rzeszow",
            "Torun", "Bydgoszcz", "Opole", "Kielce", "Olsztyn", "Gorzow",
            "ZielonaGora"
        };

        public PlayerAccount CurrentAccount { get; private set; }

        private string SavePath => Path.Combine(Application.persistentDataPath, "lastneon_account.json");

        private void Awake()
        {
            Branding.ApplyMonochrome(transform); // transparent monochrome UI
            if (classDropdown != null)
            {
                classDropdown.ClearOptions();
                classDropdown.AddOptions(new System.Collections.Generic.List<string>(playerClasses));
            }
            if (regionDropdown != null)
            {
                regionDropdown.ClearOptions();
                regionDropdown.AddOptions(new System.Collections.Generic.List<string>(regions));
            }
            if (passwordField != null) passwordField.contentType = InputField.ContentType.Password;
            if (loginButton != null) loginButton.onClick.AddListener(OnLogin);
            if (createAccountButton != null) createAccountButton.onClick.AddListener(OnCreateAccount);
            if (exportButton != null) exportButton.onClick.AddListener(ExportProgress);
            if (importButton != null) importButton.onClick.AddListener(ImportProgress);
            if (usernameField != null) usernameField.onValueChanged.AddListener(UpdateAdminBadge);

            CurrentAccount = LoadAccount();
            if (CurrentAccount != null && usernameField != null)
            {
                usernameField.text = CurrentAccount.username;
                SetStatus("Witaj ponownie, " + CurrentAccount.username + ". Zaloguj się, aby grać.");
            }
            UpdateAdminBadge(usernameField != null ? usernameField.text : "");
        }

        private void UpdateAdminBadge(string username)
        {
            // Ekran logowania pokazuje tylko opcje gracza: zadnych wzmianek o adminie.
            // Admin loguje sie ukrytym sposobem (HiddenAdminLogin na ekranie tytulowym).
            if (adminBadgeText != null)
            {
                adminBadgeText.text = "";
                adminBadgeText.gameObject.SetActive(false);
            }
        }

        public void OnCreateAccount()
        {
            string user = usernameField != null ? usernameField.text.Trim() : "";
            string pass = passwordField != null ? passwordField.text : "";
            if (user.Length < 3) { SetStatus("Nazwa konta musi mieć co najmniej 3 znaki."); return; }
            if (pass.Length < 4) { SetStatus("Hasło musi mieć co najmniej 4 znaki."); return; }

            var account = new PlayerAccount
            {
                username = user,
                passwordHash = HashPassword(pass, user),
                playerClass = SelectedClass(),
                region = SelectedRegion(),
                isAdmin = LastNeon.Core.AdminAccess.IsAdminSession,
                createdUnix = DateTimeOffset.UtcNow.ToUnixTimeSeconds(),
                lastLoginUnix = DateTimeOffset.UtcNow.ToUnixTimeSeconds()
            };
            SaveAccount(account);
            CurrentAccount = account;
            SetStatus("Konto utworzone: " + user + " (" + account.playerClass + ", " + account.region + ").");
            EnterGame(account);
        }

        public void OnLogin()
        {
            string user = usernameField != null ? usernameField.text.Trim() : "";
            string pass = passwordField != null ? passwordField.text : "";
            var saved = LoadAccount();
            if (saved == null || !string.Equals(saved.username, user, StringComparison.OrdinalIgnoreCase))
            {
                SetStatus("Nie znaleziono konta. Utwórz nowe konto.");
                return;
            }
            if (saved.passwordHash != HashPassword(pass, user))
            {
                SetStatus("Błędne hasło.");
                return;
            }
            saved.lastLoginUnix = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
            saved.playerClass = SelectedClass();
            saved.region = SelectedRegion();
            SaveAccount(saved);
            CurrentAccount = saved;
            SetStatus("Zalogowano: " + user + ".");
            EnterGame(saved);
        }

        private void EnterGame(PlayerAccount account)
        {
            PlayerPrefs.SetString("LN_Username", account.username);
            PlayerPrefs.SetString("LN_Class", account.playerClass);
            PlayerPrefs.SetString("LN_Region", account.region);
            PlayerPrefs.SetInt("LN_IsAdmin", account.isAdmin ? 1 : 0);
            PlayerPrefs.SetInt("LN_Level", account.level);
            PlayerPrefs.Save();

            if (NeonCoreClient.Instance != null)
            {
                NeonCoreClient.Instance.playerName = account.username;
                NeonCoreClient.Instance.SendAdminMessage("Login: " + account.username + " (" + account.playerClass + ", " + account.region + ")");
            }
            SceneManager.LoadScene(gameScene);
        }

        /// <summary>Exports progress JSON to persistent data (shareable save).</summary>
        public void ExportProgress()
        {
            var account = CurrentAccount ?? LoadAccount();
            if (account == null) { SetStatus("Brak konta do eksportu."); return; }
            account.level = CoreBridge.GetLevel();
            account.fateScore = CoreBridge.GetFateScore();
            string json = JsonUtility.ToJson(account, true);
            string path = Path.Combine(Application.persistentDataPath, "lastneon_export.json");
            File.WriteAllText(path, json);
            GUIUtility.systemCopyBuffer = json;
            SetStatus("Postęp wyeksportowany do schowka i pliku: " + path);
        }

        /// <summary>Imports progress JSON from the clipboard.</summary>
        public void ImportProgress()
        {
            string json = GUIUtility.systemCopyBuffer;
            if (string.IsNullOrEmpty(json)) { SetStatus("Schowek jest pusty."); return; }
            try
            {
                var account = JsonUtility.FromJson<PlayerAccount>(json);
                if (account == null || string.IsNullOrEmpty(account.username))
                {
                    SetStatus("Nieprawidłowy zapis postępu.");
                    return;
                }
                SaveAccount(account);
                CurrentAccount = account;
                SetStatus("Zaimportowano postęp gracza " + account.username + " (poziom " + account.level + ").");
            }
            catch (Exception e)
            {
                SetStatus("Import nieudany: " + e.Message);
            }
        }

        private string SelectedClass() =>
            classDropdown != null && classDropdown.value < playerClasses.Length
                ? playerClasses[classDropdown.value] : playerClasses[0];

        private string SelectedRegion() =>
            regionDropdown != null && regionDropdown.value < regions.Length
                ? regions[regionDropdown.value] : regions[0];

        private void SaveAccount(PlayerAccount account)
        {
            File.WriteAllText(SavePath, JsonUtility.ToJson(account, true));
        }

        private PlayerAccount LoadAccount()
        {
            if (!File.Exists(SavePath)) return null;
            try { return JsonUtility.FromJson<PlayerAccount>(File.ReadAllText(SavePath)); }
            catch { return null; }
        }

        private static string HashPassword(string password, string salt)
        {
            // Local-only obfuscation hash for the beta save file (not a server credential).
            using (var sha = System.Security.Cryptography.SHA256.Create())
            {
                byte[] bytes = sha.ComputeHash(System.Text.Encoding.UTF8.GetBytes(salt + ":" + password));
                return Convert.ToBase64String(bytes);
            }
        }

        private void SetStatus(string text)
        {
            if (statusText != null) statusText.text = text;
        }
    }
}
