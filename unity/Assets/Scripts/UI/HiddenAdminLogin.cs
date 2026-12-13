// Last Neon — HiddenAdminLogin: ukryte logowanie admina na ekranie tytułowym.
// Długie przytrzymanie logo gry (2 s) otwiera ukryte pole kodu admina.
// Zwykły gracz nie widzi żadnych opcji ani wzmianek o adminie.
using UnityEngine;
using UnityEngine.UI;
using UnityEngine.EventSystems;
using UnityEngine.SceneManagement;
using LastNeon.Core;

namespace LastNeon.UI
{
    public class HiddenAdminLogin : MonoBehaviour, IPointerDownHandler, IPointerUpHandler, IPointerExitHandler
    {
        [Header("Ukryte logowanie admina")]
        public float holdSeconds = 2f;
        public GameObject codePanel;          // ukryty panel kodu (domyślnie wyłączony)
        public InputField codeField;          // pole kodu (password)
        public Button confirmButton;
        public Button cancelButton;
        public Text hintText;                 // neutralny komunikat w panelu kodu
        public string gameScene = "Poland_MetaUniversum";

        private float _pressTime = -1f;
        private bool _panelOpen;

        private void Awake()
        {
            if (codePanel != null) codePanel.SetActive(false);
            if (confirmButton != null) confirmButton.onClick.AddListener(Confirm);
            if (cancelButton != null) cancelButton.onClick.AddListener(ClosePanel);
            if (codeField != null) codeField.contentType = InputField.ContentType.Password;
        }

        public void OnPointerDown(PointerEventData eventData)
        {
            _pressTime = Time.unscaledTime;
        }

        public void OnPointerUp(PointerEventData eventData)
        {
            _pressTime = -1f;
        }

        public void OnPointerExit(PointerEventData eventData)
        {
            _pressTime = -1f;
        }

        private void Update()
        {
            if (_panelOpen || _pressTime < 0f) return;
            if (Time.unscaledTime - _pressTime >= holdSeconds)
            {
                _pressTime = -1f;
                OpenPanel();
            }
        }

        private void OpenPanel()
        {
            _panelOpen = true;
            if (codePanel != null) codePanel.SetActive(true);
            if (codeField != null) { codeField.text = ""; codeField.ActivateInputField(); }
            if (hintText != null)
                hintText.text = AdminAccess.IsCodeSet ? "Kod dostępu" : "Ustaw kod dostępu (min. 4 znaki)";
        }

        private void ClosePanel()
        {
            _panelOpen = false;
            if (codePanel != null) codePanel.SetActive(false);
        }

        private void Confirm()
        {
            string code = codeField != null ? codeField.text : "";
            if (AdminAccess.TryUnlock(code))
            {
                ClosePanel();
                // Sesja admina: Marcus, wersja administracyjna (Echo, panele NEON-a).
                PlayerPrefs.SetString("LN_Username", "Marcus");
                PlayerPrefs.SetInt("LN_IsAdmin", 1);
                PlayerPrefs.Save();
                SceneManager.LoadScene(gameScene);
            }
            else
            {
                if (hintText != null) hintText.text = "Błędny kod";
                if (codeField != null) codeField.text = "";
            }
        }
    }
}
