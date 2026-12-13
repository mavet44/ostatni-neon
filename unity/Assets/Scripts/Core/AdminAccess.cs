// Last Neon — AdminAccess: ukryte logowanie admina (wymóg Wiktora).
// Ekran startowy/logowania pokazuje tylko opcje gracza. Marcus loguje się ukrytym
// sposobem: długie przytrzymanie logo na ekranie tytułowym -> ukryte pole kodu admina.
// Kod ustalany przy pierwszym użyciu; przechowywany wyłącznie jako hash SHA-256 z solą.
// Panele NEON-a i opcje admina istnieją wyłącznie w sesji admina.
using System;
using System.Security.Cryptography;
using System.Text;
using UnityEngine;

namespace LastNeon.Core
{
    public static class AdminAccess
    {
        private const string HashKey = "LN_AdminCodeHash";
        private const string SaltKey = "LN_AdminCodeSalt";

        /// <summary>Czy trwa sesja admina (tylko po ukrytym zalogowaniu kodem).</summary>
        public static bool IsAdminSession { get; private set; }

        public static event Action<bool> OnAdminSessionChanged;

        /// <summary>Czy kod admina został już ustalony (pierwsze użycie go ustala).</summary>
        public static bool IsCodeSet
        {
            get { return PlayerPrefs.HasKey(HashKey) && PlayerPrefs.HasKey(SaltKey); }
        }

        /// <summary>
        /// Próba odblokowania sesji admina kodem. Przy pierwszym użyciu kod jest ustalany.
        /// Zwraca true, jeśli sesja admina została otwarta.
        /// </summary>
        public static bool TryUnlock(string code)
        {
            if (string.IsNullOrWhiteSpace(code) || code.Length < 4) return false;
            if (!IsCodeSet)
            {
                string salt = Guid.NewGuid().ToString("N");
                PlayerPrefs.SetString(SaltKey, salt);
                PlayerPrefs.SetString(HashKey, Hash(code, salt));
                PlayerPrefs.Save();
                SetSession(true);
                return true;
            }
            string stored = PlayerPrefs.GetString(HashKey, "");
            string salt2 = PlayerPrefs.GetString(SaltKey, "");
            bool ok = FixedTimeEquals(Hash(code, salt2), stored);
            if (ok) SetSession(true);
            return ok;
        }

        public static void Lock()
        {
            SetSession(false);
        }

        private static void SetSession(bool active)
        {
            if (IsAdminSession == active) return;
            IsAdminSession = active;
            // Zapis sesji dla GameManager (auto-start): admin wyłącznie z ukrytego logowania.
            PlayerPrefs.SetInt("LN_IsAdmin", active ? 1 : 0);
            if (active) PlayerPrefs.SetString("LN_Username", "Marcus");
            PlayerPrefs.Save();
            if (OnAdminSessionChanged != null) OnAdminSessionChanged.Invoke(active);
        }

        private static string Hash(string code, string salt)
        {
            using (SHA256 sha = SHA256.Create())
            {
                byte[] bytes = sha.ComputeHash(Encoding.UTF8.GetBytes(salt + ":" + code));
                StringBuilder sb = new StringBuilder(bytes.Length * 2);
                for (int i = 0; i < bytes.Length; i++) sb.Append(bytes[i].ToString("x2"));
                return sb.ToString();
            }
        }

        private static bool FixedTimeEquals(string a, string b)
        {
            if (a == null || b == null || a.Length != b.Length) return false;
            int diff = 0;
            for (int i = 0; i < a.Length; i++) diff |= a[i] ^ b[i];
            return diff == 0;
        }
    }

    /// <summary>
    /// Bramka widoczności paneli admina: obiekt aktywny wyłącznie w sesji admina.
    /// Zwykły gracz nigdy nie widzi paneli NEON-a ani opcji admina.
    /// </summary>
    public class AdminGate : MonoBehaviour
    {
        private void OnEnable()
        {
            AdminAccess.OnAdminSessionChanged += OnSessionChanged;
            Apply();
        }

        private void OnDisable()
        {
            AdminAccess.OnAdminSessionChanged -= OnSessionChanged;
        }

        private void OnSessionChanged(bool active) { Apply(); }

        private void Apply()
        {
            gameObject.SetActive(AdminAccess.IsAdminSession);
        }
    }
}
