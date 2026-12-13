// Last Neon — Branding rules (Amazing Legacy, original identity).
//
// LOGO — art direction: futuristic brutalism, grim and monumental.
// An original Amazing Legacy design: a heavy geometric monolith — a thick,
// dark ring (broken rune circle) cut by a single glowing neon slit in the
// shape of the letter "N" (two vertical strokes joined by a diagonal
// fissure). Massive, weathered, oppressive: the mark reads like a black
// slab of future concrete split by light. The game logo pairs the monolith
// with the words "LAST NEON"; the studio logo pairs it with
// "AMAZING LEGACY", set in a heavy geometric sans with wide tracking.
// No reference to Once Human or any other game: the monolith ring, the
// N-slit and the wordmark are an original composition by Amazing Legacy.
// In the monochrome UI the neon slit is rendered as bright white light on
// near-black stone; the 3D world itself stays coloured and elemental.
//
// SPLASH / LOADING: only the Amazing Legacy logo and the word "BETA".
// No text about creators (no human/AI creator credits on the splash).
//
// INTERFACE: transparent, colourless. Neutral monochrome UI only —
// white / black / greys, semi-transparent panels, readable text.
// World graphics (creatures, effects, QPY structures in 3D) stay coloured;
// only the 2D interface is monochrome.
using UnityEngine;
using UnityEngine.UI;

namespace LastNeon.UI
{
    /// <summary>Monochrome UI palette + helpers enforcing the branding rules.</summary>
    public static class Branding
    {
        // ---- monochrome palette (the ONLY colours allowed in 2D UI) ----
        public static readonly Color TextPrimary = new Color(1f, 1f, 1f, 0.95f);
        public static readonly Color TextSecondary = new Color(0.78f, 0.78f, 0.78f, 0.9f);
        public static readonly Color TextMuted = new Color(0.55f, 0.55f, 0.55f, 0.85f);
        public static readonly Color PanelBackground = new Color(0f, 0f, 0f, 0.45f);
        public static readonly Color PanelBackgroundStrong = new Color(0f, 0f, 0f, 0.65f);
        public static readonly Color Accent = new Color(1f, 1f, 1f, 0.9f);
        public static readonly Color AccentDim = new Color(0.65f, 0.65f, 0.65f, 0.5f);
        public static readonly Color SlotIdle = new Color(0f, 0f, 0f, 0.35f);
        public static readonly Color SlotSelected = new Color(1f, 1f, 1f, 0.35f);

        // ---- logo (futuristic-brutalist monolith with a neon N slit) ----
        public static readonly Color MonolithStone = new Color(0.08f, 0.08f, 0.08f, 1f);
        public static readonly Color MonolithEdge = new Color(0.35f, 0.35f, 0.35f, 1f);
        public static readonly Color NeonSlit = new Color(1f, 1f, 1f, 1f); // white neon in monochrome UI

        public const string GameLogoText = "LAST NEON";
        public const string StudioLogoText = "AMAZING LEGACY";
        public const string BetaText = "BETA";
        public const string LogoMarkText = "N"; // the slit letter inside the monolith ring
        public const string LogoDescription =
            "Ciężki geometryczny monolit: gruby, ciemny krąg przecięty neonową " +
            "szczeliną w kształcie litery N. Futurystyczny brutalizm, posępny klimat. " +
            "Oryginalny projekt Amazing Legacy.";

        /// <summary>
        /// Applies the monochrome interface style under a root: all Text
        /// becomes white/grey, panel background Images become translucent
        /// black. World (3D) objects are never touched.
        /// </summary>
        public static void ApplyMonochrome(Transform root)
        {
            if (root == null) return;
            foreach (var text in root.GetComponentsInChildren<Text>(true))
            {
                if (text == null) continue;
                // Keep relative emphasis: already-dim text stays secondary.
                float lum = text.color.r * 0.299f + text.color.g * 0.587f + text.color.b * 0.114f;
                text.color = lum < 0.45f ? TextMuted : TextPrimary;
            }
            foreach (var image in root.GetComponentsInChildren<Image>(true))
            {
                if (image == null) continue;
                string n = image.gameObject.name;
                bool isPanel = n.IndexOf("Panel", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Background", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Frame", System.StringComparison.OrdinalIgnoreCase) >= 0;
                if (isPanel) image.color = PanelBackground;
            }
        }

        /// <summary>Grayscale value 0..1 to a UI colour (alpha preserved).</summary>
        public static Color Gray(float value, float alpha = 1f)
        {
            float v = Mathf.Clamp01(value);
            return new Color(v, v, v, alpha);
        }

        // ---- Kod jak wzory atomow: atomowe ornamenty paneli NEON-a (monochromatyczne) ----

        private static Sprite _atomPatternSprite;

        /// <summary>
        /// Sprite tla atomowego: jadra, orbity elektronow i siatka molekularna w szarosciach.
        /// Panele NEON-a (Q-BRAIN/SCI/METASeed/karma/kontrakty) uzywaja go jako ornamentu
        /// na przezroczystym monochromatycznym tle.
        /// </summary>
        public static Sprite GetAtomPatternSprite()
        {
            if (_atomPatternSprite != null) return _atomPatternSprite;
            int size = 256;
            var tex = new Texture2D(size, size, TextureFormat.RGBA32, false);
            Color clear = new Color(0f, 0f, 0f, 0f);
            Color orbit = new Color(1f, 1f, 1f, 0.16f);
            Color nucleus = new Color(1f, 1f, 1f, 0.35f);
            Color bond = new Color(1f, 1f, 1f, 0.10f);
            for (int y = 0; y < size; y++)
                for (int x = 0; x < size; x++)
                    tex.SetPixel(x, y, clear);

            // Siatka molekularna: linie wiazan miedzy jadrami siatki.
            int[] centers = { 64, 128, 192 };
            for (int i = 0; i < centers.Length; i++)
            {
                for (int j = 0; j < centers.Length; j++)
                {
                    int cx = centers[i];
                    int cy = centers[j];
                    // Wiazania do sasiadow.
                    if (i + 1 < centers.Length) DrawLine(tex, cx, cy, centers[i + 1], cy, bond);
                    if (j + 1 < centers.Length) DrawLine(tex, cx, cy, cx, centers[j + 1], bond);
                    // Orbity: 3 elipsy pod katami (jak atomowy model Bohra).
                    DrawEllipse(tex, cx, cy, 26, 10, 0f, orbit);
                    DrawEllipse(tex, cx, cy, 26, 10, 60f, orbit);
                    DrawEllipse(tex, cx, cy, 26, 10, 120f, orbit);
                    // Jadro.
                    DrawDisc(tex, cx, cy, 4, nucleus);
                    // Elektrony na orbitach.
                    DrawDisc(tex, cx + 26, cy, 2, nucleus);
                    DrawDisc(tex, cx - 13, cy + 9, 2, nucleus);
                }
            }
            tex.Apply();
            _atomPatternSprite = Sprite.Create(tex, new Rect(0, 0, size, size), new Vector2(0.5f, 0.5f), 100f);
            return _atomPatternSprite;
        }

        private static void DrawDisc(Texture2D tex, int cx, int cy, int radius, Color color)
        {
            for (int y = cy - radius; y <= cy + radius; y++)
                for (int x = cx - radius; x <= cx + radius; x++)
                {
                    if (x < 0 || y < 0 || x >= tex.width || y >= tex.height) continue;
                    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= radius * radius) tex.SetPixel(x, y, color);
                }
        }

        private static void DrawLine(Texture2D tex, int x0, int y0, int x1, int y1, Color color)
        {
            int steps = Mathf.Max(Mathf.Abs(x1 - x0), Mathf.Abs(y1 - y0));
            if (steps <= 0) return;
            for (int s = 0; s <= steps; s++)
            {
                int x = Mathf.RoundToInt(Mathf.Lerp(x0, x1, (float)s / steps));
                int y = Mathf.RoundToInt(Mathf.Lerp(y0, y1, (float)s / steps));
                if (x >= 0 && y >= 0 && x < tex.width && y < tex.height) tex.SetPixel(x, y, color);
            }
        }

        private static void DrawEllipse(Texture2D tex, int cx, int cy, float rx, float ry, float angleDeg, Color color)
        {
            float rad = angleDeg * Mathf.Deg2Rad;
            float cos = Mathf.Cos(rad);
            float sin = Mathf.Sin(rad);
            int steps = 90;
            for (int s = 0; s < steps; s++)
            {
                float t = (float)s / steps * Mathf.PI * 2f;
                float ex = Mathf.Cos(t) * rx;
                float ey = Mathf.Sin(t) * ry;
                int x = Mathf.RoundToInt(cx + ex * cos - ey * sin);
                int y = Mathf.RoundToInt(cy + ex * sin + ey * cos);
                if (x >= 0 && y >= 0 && x < tex.width && y < tex.height) tex.SetPixel(x, y, color);
            }
        }

        /// <summary>Zastosuj atomowe tlo do obrazow paneli pod korzeniem (ornament, nadal monochromatyczny).</summary>
        public static void ApplyAtomPattern(Transform root)
        {
            if (root == null) return;
            Sprite sprite = GetAtomPatternSprite();
            foreach (var image in root.GetComponentsInChildren<Image>(true))
            {
                if (image == null) continue;
                string n = image.gameObject.name;
                bool isPanel = n.IndexOf("Panel", System.StringComparison.OrdinalIgnoreCase) >= 0
                    || n.IndexOf("Background", System.StringComparison.OrdinalIgnoreCase) >= 0;
                if (!isPanel) continue;
                image.sprite = sprite;
                image.type = Image.Type.Tiled;
                image.color = new Color(1f, 1f, 1f, 0.5f);
            }
        }
    }
}
