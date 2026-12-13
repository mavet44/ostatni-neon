// Last Neon — HUD: health/hunger/energy/mana bars, level, fate path,
// collapsible quest tracker, circular minimap with compass (dot rendering
// on a RawImage texture), hotbar. Branding (Branding.cs): transparent,
// colourless monochrome UI — white/black/greys only, semi-transparent
// panels, readable text. Minimap dots differ by brightness/size, not hue.
// World graphics stay coloured; only this 2D interface is monochrome.
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using LastNeon.NEON;
using LastNeon.Quests;

namespace LastNeon.UI
{
    public class HUD : MonoBehaviour
    {
        [Header("Bars")]
        public Slider healthBar;
        public Slider hungerBar;
        public Slider energyBar;
        public Slider manaBar;
        public Slider xpBar;
        public Text levelText;
        public Text fateText;

        [Header("Quest tracker")]
        public GameObject questTrackerRoot;
        public Text questTrackerText;
        public Button questTrackerToggle;
        public bool questTrackerExpanded = true;

        [Header("Minimap (circular, compass)")]
        public RawImage minimapImage;
        public Text compassText;
        public int minimapTextureSize = 128;
        public float minimapWorldRadius = 60f;
        // Monochrome minimap: brightness + dot size encode the category.
        public Color playerDotColor = new Color(1f, 1f, 1f, 1f);
        public Color npcDotColor = new Color(0.75f, 0.75f, 0.75f, 1f);
        public Color creatureDotColor = new Color(0.4f, 0.4f, 0.4f, 1f);
        public Color questDotColor = new Color(0.92f, 0.92f, 0.92f, 1f);

        [Header("Hotbar")]
        public Image[] hotbarSlots;
        public Text[] hotbarLabels;
        public string[] hotbarItems = { "Food", "Scrap", "NeonShard", "Rune", "Wood", "Stone" };
        public Color selectedSlotColor = new Color(1f, 1f, 1f, 0.35f);
        public Color idleSlotColor = new Color(0f, 0f, 0f, 0.35f);
        public int selectedSlot;

        [Header("Status")]
        public Text neonStatusText;
        public Text regionText;

        private Texture2D _minimapTexture;
        private Color[] _minimapPixels;
        private float _minimapTimer;

        private void Awake()
        {
            if (questTrackerToggle != null)
                questTrackerToggle.onClick.AddListener(ToggleQuestTracker);
            if (minimapImage != null)
            {
                _minimapTexture = new Texture2D(minimapTextureSize, minimapTextureSize, TextureFormat.RGBA32, false);
                _minimapPixels = new Color[minimapTextureSize * minimapTextureSize];
                minimapImage.texture = _minimapTexture;
            }
            ApplyTrackerVisibility();
            Branding.ApplyMonochrome(transform);
        }

        private void Update()
        {
            UpdateBars();
            UpdateQuestTracker();
            UpdateHotbar();
            UpdateStatus();

            _minimapTimer -= Time.deltaTime;
            if (_minimapTimer <= 0f)
            {
                _minimapTimer = 0.2f;
                DrawMinimap();
            }
        }

        private void UpdateBars()
        {
            SetBar(healthBar, CoreBridge.GetHealth(), CoreBridge.GetMaxHealth());
            SetBar(hungerBar, CoreBridge.GetHunger(), CoreBridge.GetMaxHunger());
            SetBar(energyBar, CoreBridge.GetEnergy(), CoreBridge.GetMaxEnergy());
            SetBar(manaBar, CoreBridge.GetMana(), CoreBridge.GetMaxMana());
            SetBar(xpBar, CoreBridge.GetXp(), Mathf.Max(1f, CoreBridge.GetXpToNext()));

            if (levelText != null) levelText.text = "Poziom " + CoreBridge.GetLevel();
            if (fateText != null)
            {
                string fate = CoreBridge.GetFatePathName();
                fateText.text = fate == "Clean" ? "Los: Czysty" : fate == "Guilty" ? "Los: Winny" : "Los: Neutralny";
                // Monochrome: fate shown by brightness (clean brightest, guilty dimmest).
                fateText.color = fate == "Clean" ? Branding.TextPrimary
                    : fate == "Guilty" ? Branding.TextMuted
                    : Branding.TextSecondary;
            }
        }

        private static void SetBar(Slider bar, float value, float max)
        {
            if (bar == null) return;
            bar.minValue = 0f;
            bar.maxValue = Mathf.Max(1f, max);
            bar.value = Mathf.Clamp(value, 0f, bar.maxValue);
        }

        public void ToggleQuestTracker()
        {
            questTrackerExpanded = !questTrackerExpanded;
            ApplyTrackerVisibility();
        }

        private void ApplyTrackerVisibility()
        {
            if (questTrackerRoot != null) questTrackerRoot.SetActive(questTrackerExpanded);
        }

        private void UpdateQuestTracker()
        {
            if (!questTrackerExpanded || questTrackerText == null) return;
            var qs = QuestSystem.Instance;
            questTrackerText.text = qs != null ? qs.GetTrackerText() : "Brak aktywnych zadań.";
        }

        private void UpdateHotbar()
        {
            if (hotbarSlots == null) return;
            for (int i = 0; i < hotbarSlots.Length; i++)
            {
                if (hotbarSlots[i] != null)
                    hotbarSlots[i].color = i == selectedSlot ? selectedSlotColor : idleSlotColor;
                if (hotbarLabels != null && i < hotbarLabels.Length && hotbarLabels[i] != null
                    && i < hotbarItems.Length)
                {
                    hotbarLabels[i].text = hotbarItems[i] + "\n" + CoreBridge.GetResourceCount(hotbarItems[i]);
                }
            }
            // Number keys select slots (desktop testing; mobile uses buttons).
            for (int i = 0; i < Mathf.Min(9, hotbarSlots.Length); i++)
                if (Input.GetKeyDown(KeyCode.Alpha1 + i)) selectedSlot = i;
        }

        public void SelectHotbarSlot(int index)
        {
            if (hotbarSlots == null || index < 0 || index >= hotbarSlots.Length) return;
            selectedSlot = index;
        }

        private void UpdateStatus()
        {
            if (neonStatusText != null)
            {
                bool online = NeonCoreClient.Instance != null && NeonCoreClient.Instance.IsOnline;
                neonStatusText.text = online ? "NEON: połączony" : "NEON: offline (lokalnie)";
            }
            if (regionText != null)
                regionText.text = "Region: " + CoreBridge.GetCurrentRegionName()
                    + (CoreBridge.IsRegionSeismicallySafe(CoreBridge.GetCurrentRegionName()) ? " (bezpieczny)" : " (sejsmiczny)");
            if (compassText != null)
            {
                var player = CoreBridge.PlayerTransform;
                if (player != null)
                {
                    float yaw = player.eulerAngles.y;
                    string[] dirs = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
                    compassText.text = dirs[Mathf.RoundToInt(yaw / 45f) % 8];
                }
            }
        }

        // ------------------------------------------------ minimap
        private void DrawMinimap()
        {
            if (_minimapTexture == null) return;
            var player = CoreBridge.PlayerTransform;
            if (player == null) return;

            int size = minimapTextureSize;
            Color bg = new Color(0f, 0f, 0f, 0.55f); // translucent black, monochrome UI
            Color outside = new Color(0f, 0f, 0f, 0f);
            Vector2 center = new Vector2(size / 2f, size / 2f);
            float radiusPx = size / 2f - 2f;

            for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                float d = Vector2.Distance(new Vector2(x, y), center);
                _minimapPixels[y * size + x] = d <= radiusPx ? bg : outside;
            }

            // Rotate the world so the player's facing is up (compass-style).
            float yawRad = -player.eulerAngles.y * Mathf.Deg2Rad;
            float cos = Mathf.Cos(yawRad), sin = Mathf.Sin(yawRad);

            void Plot(Vector3 worldPos, Color color, int dotRadius)
            {
                Vector3 rel = worldPos - player.position;
                float rx = rel.x * cos - rel.z * sin;
                float rz = rel.x * sin + rel.z * cos;
                float px = center.x + rx / minimapWorldRadius * radiusPx;
                float py = center.y + rz / minimapWorldRadius * radiusPx;
                if (Vector2.Distance(new Vector2(px, py), center) > radiusPx) return;
                for (int dy = -dotRadius; dy <= dotRadius; dy++)
                for (int dx = -dotRadius; dx <= dotRadius; dx++)
                {
                    int ix = Mathf.RoundToInt(px) + dx;
                    int iy = Mathf.RoundToInt(py) + dy;
                    if (ix < 0 || iy < 0 || ix >= size || iy >= size) continue;
                    _minimapPixels[iy * size + ix] = color;
                }
            }

            foreach (var npc in FindObjectsOfType<NPC.NPCPsychology>())
                if (npc != null) Plot(npc.transform.position, npcDotColor, 1);
            foreach (var wolf in FindObjectsOfType<Creatures.NeonWolfAI>())
                if (wolf != null && wolf.IsAlive) Plot(wolf.transform.position, creatureDotColor, 1);
            foreach (var golem in FindObjectsOfType<Creatures.RustGolemAI>())
                if (golem != null && golem.IsAlive) Plot(golem.transform.position, creatureDotColor, 2);

            var qs = QuestSystem.Instance;
            if (qs != null)
                foreach (var marker in qs.GetActiveObjectiveMarkers())
                    Plot(marker, questDotColor, 2);

            Plot(player.position, playerDotColor, 2);

            _minimapTexture.SetPixels(_minimapPixels);
            _minimapTexture.Apply(false);
        }
    }
}
