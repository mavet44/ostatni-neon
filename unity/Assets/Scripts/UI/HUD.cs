// Last Neon — HUD: health/hunger/energy/mana bars, level, fate path,
// collapsible quest tracker, circular minimap with compass (dot rendering
// on a RawImage texture), hotbar. Minimapa archipelagu: lokalna (wybrzeza,
// porty, trasy) i przegladowa calego archipelagu (klawisz M: wyspy, morze,
// porty, trasy morskie, mosty). Bron/amunicja/karma/kontrakty w statusie.
// Branding (Branding.cs): transparent, colourless monochrome UI — white/black/greys only, semi-transparent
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
        public Text weaponText;    // bron + amunicja + zywiol
        public Text karmaText;     // karma NEON-a (odrebna od losu)
        public Text contractText;  // aktywny kontrakt / kariera

        [Header("Minimap archipelagu")]
        public bool archipelagoOverview; // M: przeglad calego archipelagu
        public Color seaColor = new Color(0.08f, 0.08f, 0.08f, 0.75f);
        public Color landColor = new Color(0.38f, 0.38f, 0.38f, 0.85f);
        public Color coastColor = new Color(0.6f, 0.6f, 0.6f, 0.9f);
        public Color portDotColor = new Color(1f, 1f, 1f, 1f);
        public Color routeColor = new Color(0.5f, 0.5f, 0.5f, 0.8f);

        private Texture2D _minimapTexture;
        private Color[] _minimapPixels;
        private float _minimapTimer;
        private LastNeon.World.WorldMap _worldMap;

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

            if (Input.GetKeyDown(KeyCode.M)) archipelagoOverview = !archipelagoOverview;

            _minimapTimer -= Time.deltaTime;
            if (_minimapTimer <= 0f)
            {
                _minimapTimer = archipelagoOverview ? 0.5f : 0.2f;
                if (archipelagoOverview) DrawArchipelagoMinimap();
                else DrawMinimap();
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
            {
                if (_worldMap == null) _worldMap = FindObjectOfType<LastNeon.World.WorldMap>();
                string island = _worldMap != null
                    ? (_worldMap.IsPlayerAtSea ? "Morze archipelagu" : LastNeon.Core.PolishNames.ForIsland(_worldMap.CurrentIsland))
                    : string.Empty;
                regionText.text = "Region: " + CoreBridge.GetCurrentRegionName()
                    + (CoreBridge.IsRegionSeismicallySafe(CoreBridge.GetCurrentRegionName()) ? " (bezpieczny)" : " (sejsmiczny)")
                    + (string.IsNullOrEmpty(island) ? string.Empty : " · " + island);
            }
            if (weaponText != null)
            {
                LastNeon.Player.WeaponSystem weapons = FindObjectOfType<LastNeon.Player.WeaponSystem>();
                if (weapons != null && weapons.EquippedDefinition != null)
                {
                    LastNeon.Player.WeaponDefinition def = weapons.EquippedDefinition;
                    string ammo = def.ammoType != LastNeon.Core.AmmoType.None
                        ? " · " + LastNeon.Core.PolishNames.ForAmmo(def.ammoType) + ": " + weapons.GetAmmo(def.ammoType) : string.Empty;
                    string element = weapons.CurrentElement() != LastNeon.Core.ElementType.None
                        ? " · " + LastNeon.Core.PolishNames.ForElement(weapons.CurrentElement()) : string.Empty;
                    weaponText.text = def.displayName + " +" + weapons.Equipped.upgradeLevel + ammo + element
                        + " · wytrzymałość " + weapons.Equipped.durability.ToString("0") + "%";
                }
                else weaponText.text = "Broń: pięść (wytwórz broń w craftingu)";
            }
            if (karmaText != null)
            {
                LastNeon.NEON.KarmaSystem karma = LastNeon.NEON.KarmaSystem.Instance;
                karmaText.text = karma != null
                    ? "Karma NEON-a: " + karma.KarmaScore + " (" + karma.KarmaPathName + ")" + (karma.PortalsOpen ? string.Empty : " · portale zamknięte")
                    : "Karma NEON-a: —";
            }
            if (contractText != null)
            {
                LastNeon.Quests.ContractSystem contracts = LastNeon.Quests.ContractSystem.Instance;
                if (contracts != null && contracts.ActiveContracts().Count > 0)
                {
                    LastNeon.Quests.Contract c = contracts.ActiveContracts()[0];
                    contractText.text = "Kontrakt: " + c.targetName + " (" + c.targetRegion + ") — " + c.rewardScrap + " złomu";
                }
                else if (contracts != null && contracts.Career != LastNeon.Quests.CareerPath.None)
                {
                    contractText.text = contracts.Career == LastNeon.Quests.CareerPath.BountyHunter
                        ? "Łowca nagród: " + contracts.HunterRankName + " (" + contracts.HunterReputation + ")"
                        : "Gildia Cieni: " + contracts.AssassinRankName + " (" + contracts.AssassinReputation + ")";
                }
                else contractText.text = "Kariera: brak (tablice ogłoszeń w portach)";
            }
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
            Color outside = new Color(0f, 0f, 0f, 0f);
            Vector2 center = new Vector2(size / 2f, size / 2f);
            float radiusPx = size / 2f - 2f;

            // Rotate the world so the player's facing is up (compass-style).
            float yawRad = -player.eulerAngles.y * Mathf.Deg2Rad;
            float cos = Mathf.Cos(yawRad), sin = Mathf.Sin(yawRad);

            // Tlo: lad/wybrzeze/morze z maski archipelagu (minimapa pokazuje wyspy i morze).
            for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                float d = Vector2.Distance(new Vector2(x, y), center);
                if (d > radiusPx) { _minimapPixels[y * size + x] = outside; continue; }
                float rx = (x - center.x) / radiusPx * minimapWorldRadius;
                float rz = (y - center.y) / radiusPx * minimapWorldRadius;
                // Odwroc rotacje kompasu: piksel -> pozycja swiata.
                float wx = player.position.x + rx * cos + rz * sin;
                float wz = player.position.z - rx * sin + rz * cos;
                float mask = LastNeon.World.ArchipelagoData.IslandMask(new Vector2(wx, wz), 20261213);
                _minimapPixels[y * size + x] = mask <= 0.01f ? seaColor : mask < 0.4f ? coastColor : landColor;
            }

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

            // Porty i trasy morskie w zasiegu minimapy.
            if (_worldMap == null) _worldMap = FindObjectOfType<LastNeon.World.WorldMap>();
            if (_worldMap != null)
            {
                foreach (var port in _worldMap.Ports)
                    Plot(port.position, portDotColor, 1);
                LastNeon.Player.BoatTravel boat = player.GetComponent<LastNeon.Player.BoatTravel>();
                if (boat != null && boat.IsSailing && boat.CurrentDestination != null)
                {
                    // Linia trasy do portu docelowego.
                    Vector3 from = player.position;
                    Vector3 to = boat.CurrentDestination.position;
                    for (int s = 0; s <= 24; s++)
                        Plot(Vector3.Lerp(from, to, s / 24f), routeColor, 0);
                }
            }

            Plot(player.position, playerDotColor, 2);

            _minimapTexture.SetPixels(_minimapPixels);
            _minimapTexture.Apply(false);
        }

        /// <summary>Przeglad archipelagu (M): 7 wysp, morze, porty, trasy morskie, mosty, pozycja gracza.</summary>
        private void DrawArchipelagoMinimap()
        {
            if (_minimapTexture == null) return;
            if (_worldMap == null) _worldMap = FindObjectOfType<LastNeon.World.WorldMap>();
            if (_worldMap == null) return;
            var player = CoreBridge.PlayerTransform;

            int size = minimapTextureSize;
            Vector2 center = new Vector2(size / 2f, size / 2f);
            float radiusPx = size / 2f - 2f;
            float halfWorld = LastNeon.Core.WorldConstants.WorldSizeMeters * 0.5f;

            Vector2 WorldToPx(float wx, float wz)
            {
                return new Vector2(center.x + wx / halfWorld * radiusPx, center.y + wz / halfWorld * radiusPx);
            }

            for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++)
            {
                float d = Vector2.Distance(new Vector2(x, y), center);
                if (d > radiusPx) { _minimapPixels[y * size + x] = new Color(0f, 0f, 0f, 0f); continue; }
                float wx = (x - center.x) / radiusPx * halfWorld;
                float wz = (y - center.y) / radiusPx * halfWorld;
                float mask = LastNeon.World.ArchipelagoData.IslandMask(new Vector2(wx, wz), 20261213);
                _minimapPixels[y * size + x] = mask <= 0.01f ? seaColor : mask < 0.4f ? coastColor : landColor;
            }

            void PlotPx(Vector2 px, Color color, int dotRadius)
            {
                if (Vector2.Distance(px, center) > radiusPx) return;
                for (int dy = -dotRadius; dy <= dotRadius; dy++)
                for (int dx = -dotRadius; dx <= dotRadius; dx++)
                {
                    int ix = Mathf.RoundToInt(px.x) + dx;
                    int iy = Mathf.RoundToInt(px.y) + dy;
                    if (ix < 0 || iy < 0 || ix >= size || iy >= size) continue;
                    _minimapPixels[iy * size + ix] = color;
                }
            }

            void PlotLine(Vector3 a, Vector3 b, Color color)
            {
                Vector2 pa = WorldToPx(a.x, a.z);
                Vector2 pb = WorldToPx(b.x, b.z);
                int steps = Mathf.Max(2, Mathf.RoundToInt(Vector2.Distance(pa, pb)));
                for (int s = 0; s <= steps; s++)
                    PlotPx(Vector2.Lerp(pa, pb, (float)s / steps), color, 0);
            }

            // Trasy morskie (szare linie) i mosty (jasne linie).
            foreach (var route in _worldMap.SeaRoutes)
            {
                LastNeon.World.PortDefinition pa = _worldMap.GetPortById(route.fromPortId);
                LastNeon.World.PortDefinition pb = _worldMap.GetPortById(route.toPortId);
                if (pa != null && pb != null) PlotLine(pa.position, pb.position, routeColor);
            }
            foreach (var bridge in _worldMap.Bridges)
                PlotLine(bridge.fromPoint, bridge.toPoint, portDotColor);
            // Porty (biale kropki).
            foreach (var port in _worldMap.Ports)
                PlotPx(WorldToPx(port.position.x, port.position.z), portDotColor, 1);
            // Gracz.
            if (player != null)
                PlotPx(WorldToPx(player.position.x, player.position.z), playerDotColor, 2);

            _minimapTexture.SetPixels(_minimapPixels);
            _minimapTexture.Apply(false);
        }
    }
}
