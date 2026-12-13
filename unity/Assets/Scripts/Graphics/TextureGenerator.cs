// Last Neon - TextureGenerator.cs
// Proceduralne tekstury HD swiata (Perlin FBM, kafowalne): albedo + heightmapa -> normal mapa.
// Rozmiary wg jakosci: Low 512 / Medium 1024 / High 2048 / Ultra 2048 (detal x2).
// Grafika swiata jest kolorowa (monochromatyczne jest tylko UI).
using System;
using System.Collections.Generic;
using UnityEngine;

namespace LastNeon.Graphics
{
    public enum TextureType
    {
        GrassGround = 0,
        DirtGround = 1,
        Rock = 2,
        ConcreteRuin = 3,
        AsphaltRoad = 4,
        Water = 5,
        ScrapMetal = 6,
        NeonEmissive = 7,
        Wood = 8,
        RuneStone = 9,
        EmberCrack = 10 // zarzace sie pekniecia sejsmiczne (ciemna skala + ogien)
    }

    public static class TextureGenerator
    {
        private static readonly Dictionary<string, Texture2D> Cache = new Dictionary<string, Texture2D>();

        public static int SizeForQuality(GraphicsQuality quality)
        {
            switch (quality)
            {
                case GraphicsQuality.Low: return 512;
                case GraphicsQuality.Medium: return 1024;
                case GraphicsQuality.High: return 2048;
                case GraphicsQuality.Ultra: return 2048;
                default: return 1024;
            }
        }

        public static void ClearCache()
        {
            foreach (KeyValuePair<string, Texture2D> kv in Cache)
            {
                if (kv.Value != null) UnityEngine.Object.Destroy(kv.Value);
            }
            Cache.Clear();
        }

        // ---------------- Albedo ----------------

        public static Texture2D GenerateAlbedo(TextureType type, int size, int seed = 1337)
        {
            size = Mathf.Clamp(size, 64, 4096);
            string key = "alb_" + type + "_" + size + "_" + seed;
            Texture2D cached;
            if (Cache.TryGetValue(key, out cached) && cached != null) return cached;

            var tex = new Texture2D(size, size, TextureFormat.RGBA32, true, false);
            tex.name = "LN_" + type + "_Albedo";
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.filterMode = FilterMode.Trilinear;
            tex.anisoLevel = 8;

            Color[] pixels = new Color[size * size];
            for (int y = 0; y < size; y++)
            {
                for (int x = 0; x < size; x++)
                {
                    float u = (float)x / size;
                    float v = (float)y / size;
                    pixels[y * size + x] = SampleAlbedo(type, u, v, seed);
                }
            }
            tex.SetPixels(pixels);
            tex.Apply(true, false);
            Cache[key] = tex;
            return tex;
        }

        private static Color SampleAlbedo(TextureType type, float u, float v, int seed)
        {
            float o = seed * 0.173f;
            float fbm = Fbm(u, v, 6f, 5, o);          // duze plamy
            float detail = Fbm(u, v, 48f, 3, o + 7f); // drobny detal
            float micro = HashNoise(u, v, 256f, seed);

            switch (type)
            {
                case TextureType.GrassGround:
                {
                    Color dark = new Color(0.13f, 0.32f, 0.10f);
                    Color light = new Color(0.42f, 0.62f, 0.22f);
                    Color dry = new Color(0.55f, 0.55f, 0.25f);
                    Color c = Color.Lerp(dark, light, fbm);
                    c = Color.Lerp(c, dry, Mathf.Clamp01((detail - 0.62f) * 2.2f));
                    float blade = Mathf.Clamp01((micro - 0.72f) * 3f);
                    c = Color.Lerp(c, new Color(0.55f, 0.80f, 0.30f), blade * 0.5f);
                    return c;
                }
                case TextureType.DirtGround:
                {
                    Color c = Color.Lerp(new Color(0.28f, 0.20f, 0.12f), new Color(0.48f, 0.36f, 0.22f), fbm);
                    c = Color.Lerp(c, new Color(0.55f, 0.52f, 0.46f), Mathf.Clamp01((micro - 0.86f) * 5f)); // kamyki
                    c *= 0.85f + detail * 0.3f;
                    return c;
                }
                case TextureType.Rock:
                {
                    float ridge = 1f - Mathf.Abs(fbm * 2f - 1f);
                    Color c = Color.Lerp(new Color(0.24f, 0.23f, 0.22f), new Color(0.52f, 0.50f, 0.47f), ridge);
                    float crack = Mathf.Clamp01((0.06f - Mathf.Abs(detail - 0.5f)) * 14f);
                    c = Color.Lerp(c, new Color(0.10f, 0.10f, 0.10f), crack);
                    c = Color.Lerp(c, new Color(0.30f, 0.42f, 0.20f), Mathf.Clamp01((fbm - 0.68f) * 2f) * 0.35f); // mech
                    return c;
                }
                case TextureType.ConcreteRuin:
                {
                    Color c = Color.Lerp(new Color(0.38f, 0.38f, 0.37f), new Color(0.58f, 0.57f, 0.54f), fbm);
                    float stain = Mathf.Clamp01((detail - 0.60f) * 2.4f);
                    c = Color.Lerp(c, new Color(0.25f, 0.24f, 0.20f), stain * 0.6f);
                    float crack = Mathf.Clamp01((0.04f - Mathf.Abs(fbm - 0.5f)) * 18f);
                    c = Color.Lerp(c, Color.black, crack * 0.7f);
                    c *= 0.9f + micro * 0.2f;
                    return c;
                }
                case TextureType.AsphaltRoad:
                {
                    Color c = Color.Lerp(new Color(0.12f, 0.12f, 0.13f), new Color(0.24f, 0.24f, 0.25f), detail);
                    c = Color.Lerp(c, new Color(0.45f, 0.44f, 0.42f), Mathf.Clamp01((micro - 0.88f) * 6f)); // kruszywo
                    float patch = Mathf.Clamp01((fbm - 0.66f) * 2.5f);
                    c = Color.Lerp(c, new Color(0.08f, 0.08f, 0.09f), patch * 0.5f);
                    return c;
                }
                case TextureType.Water:
                {
                    float wave = Fbm(u, v, 10f, 4, o + 31f);
                    Color c = Color.Lerp(new Color(0.03f, 0.16f, 0.24f), new Color(0.10f, 0.38f, 0.48f), wave);
                    float foam = Mathf.Clamp01((detail - 0.78f) * 3.5f);
                    c = Color.Lerp(c, new Color(0.75f, 0.90f, 0.95f), foam * 0.35f);
                    return c;
                }
                case TextureType.ScrapMetal:
                {
                    Color c = Color.Lerp(new Color(0.30f, 0.32f, 0.34f), new Color(0.50f, 0.52f, 0.54f), detail);
                    float rust = Mathf.Clamp01((fbm - 0.55f) * 2.2f);
                    c = Color.Lerp(c, new Color(0.48f, 0.24f, 0.10f), rust * 0.75f);
                    float scratch = Mathf.Clamp01((micro - 0.93f) * 9f);
                    c = Color.Lerp(c, new Color(0.75f, 0.78f, 0.80f), scratch);
                    return c;
                }
                case TextureType.NeonEmissive:
                {
                    // Ciemna plyta z neonowymi sciezkami (cyjan/magenta) - uzywana jako emission map.
                    float gridX = Mathf.Abs(Mathf.Repeat(u * 8f, 1f) - 0.5f);
                    float gridY = Mathf.Abs(Mathf.Repeat(v * 8f, 1f) - 0.5f);
                    float line = Mathf.Clamp01((0.06f - Mathf.Min(gridX, gridY)) * 14f);
                    float node = Mathf.Clamp01((0.10f - Vector2.Distance(new Vector2(gridX, gridY), new Vector2(0.5f, 0.5f))) * 8f);
                    Color glow = Color.Lerp(new Color(0f, 0.9f, 1f), new Color(1f, 0.15f, 0.85f), fbm);
                    Color c = new Color(0.02f, 0.02f, 0.04f);
                    c = Color.Lerp(c, glow, Mathf.Max(line, node) * (0.55f + detail * 0.45f));
                    return c;
                }
                case TextureType.Wood:
                {
                    float rings = Mathf.Repeat(v * 6f + fbm * 0.35f, 1f);
                    float grain = Mathf.Clamp01(1f - Mathf.Abs(rings - 0.5f) * 2f);
                    Color c = Color.Lerp(new Color(0.32f, 0.20f, 0.10f), new Color(0.55f, 0.38f, 0.20f), grain);
                    c *= 0.85f + detail * 0.3f;
                    return c;
                }
                case TextureType.RuneStone:
                {
                    float ridge = 1f - Mathf.Abs(fbm * 2f - 1f);
                    Color c = Color.Lerp(new Color(0.20f, 0.20f, 0.23f), new Color(0.40f, 0.40f, 0.44f), ridge);
                    float rune = Mathf.Clamp01((0.05f - Mathf.Abs(Mathf.Repeat(u * 5f + detail * 0.2f, 1f) - 0.5f)) * 12f)
                               * Mathf.Clamp01((detail - 0.45f) * 2f);
                    c = Color.Lerp(c, new Color(0.1f, 0.85f, 0.9f), rune * 0.8f);
                    return c;
                }
                case TextureType.EmberCrack:
                {
                    // Ciemna, spopielona skala z zarzacymi sie peknieciami (zywioł ognia / sejsmika).
                    float ridge = 1f - Mathf.Abs(fbm * 2f - 1f);
                    Color c = Color.Lerp(new Color(0.06f, 0.05f, 0.05f), new Color(0.22f, 0.20f, 0.19f), ridge);
                    float crack = Mathf.Clamp01((0.05f - Mathf.Abs(detail - 0.5f)) * 16f);
                    float crack2 = Mathf.Clamp01((0.04f - Mathf.Abs(fbm - 0.42f)) * 18f);
                    float heat = Mathf.Max(crack, crack2);
                    Color ember = Color.Lerp(new Color(0.85f, 0.18f, 0.02f), new Color(1f, 0.75f, 0.2f), detail);
                    c = Color.Lerp(c, ember, heat);
                    return c;
                }
                default:
                    return Color.gray;
            }
        }

        // ---------------- Height + Normal ----------------

        public static Texture2D GenerateHeightMap(TextureType type, int size, int seed = 1337)
        {
            size = Mathf.Clamp(size, 64, 4096);
            string key = "hgt_" + type + "_" + size + "_" + seed;
            Texture2D cached;
            if (Cache.TryGetValue(key, out cached) && cached != null) return cached;

            var tex = new Texture2D(size, size, TextureFormat.RGBA32, true, true);
            tex.name = "LN_" + type + "_Height";
            tex.wrapMode = TextureWrapMode.Repeat;
            float o = seed * 0.173f;
            Color[] pixels = new Color[size * size];
            for (int y = 0; y < size; y++)
            {
                for (int x = 0; x < size; x++)
                {
                    float u = (float)x / size;
                    float v = (float)y / size;
                    float h = Fbm(u, v, 8f, 5, o) * 0.65f + Fbm(u, v, 48f, 3, o + 7f) * 0.35f;
                    if (type == TextureType.Wood) h = Mathf.Repeat(v * 6f + h * 0.3f, 1f);
                    if (type == TextureType.Water) h = Fbm(u, v, 12f, 4, o + 31f);
                    pixels[y * size + x] = new Color(h, h, h, 1f);
                }
            }
            tex.SetPixels(pixels);
            tex.Apply(true, false);
            Cache[key] = tex;
            return tex;
        }

        /// <summary>Normal mapa z heightmapy (Sobel, kafowalna - zawijanie krawedzi).</summary>
        public static Texture2D GenerateNormalMap(Texture2D heightTexture, float strength = 2f)
        {
            if (heightTexture == null) return null;
            int w = heightTexture.width;
            int h = heightTexture.height;
            string key = "nrm_" + heightTexture.name + "_" + w + "_" + strength.ToString("F1");
            Texture2D cached;
            if (Cache.TryGetValue(key, out cached) && cached != null) return cached;

            Color[] src = heightTexture.GetPixels();
            Color[] dst = new Color[w * h];
            for (int y = 0; y < h; y++)
            {
                for (int x = 0; x < w; x++)
                {
                    float left = src[y * w + ((x - 1 + w) % w)].r;
                    float right = src[y * w + ((x + 1) % w)].r;
                    float down = src[((y - 1 + h) % h) * w + x].r;
                    float up = src[((y + 1) % h) * w + x].r;
                    Vector3 n = new Vector3((left - right) * strength, (down - up) * strength, 1f).normalized;
                    dst[y * w + x] = new Color(n.x * 0.5f + 0.5f, n.y * 0.5f + 0.5f, n.z * 0.5f + 0.5f, 1f);
                }
            }
            var tex = new Texture2D(w, h, TextureFormat.RGBA32, true, true);
            tex.name = heightTexture.name.Replace("_Height", "_Normal");
            tex.wrapMode = TextureWrapMode.Repeat;
            tex.SetPixels(dst);
            tex.Apply(true, false);
            Cache[key] = tex;
            return tex;
        }

        public static Texture2D GenerateNormalMap(TextureType type, int size, float strength = 2f, int seed = 1337)
        {
            return GenerateNormalMap(GenerateHeightMap(type, size, seed), strength);
        }

        /// <summary>Miekkie kolo do czasteczek (radialny gradient alpha).</summary>
        public static Texture2D GenerateSoftCircle(int size = 64)
        {
            string key = "soft_" + size;
            Texture2D cached;
            if (Cache.TryGetValue(key, out cached) && cached != null) return cached;
            var tex = new Texture2D(size, size, TextureFormat.RGBA32, false, false);
            Color[] pixels = new Color[size * size];
            for (int y = 0; y < size; y++)
            {
                for (int x = 0; x < size; x++)
                {
                    float d = Vector2.Distance(new Vector2(x, y), new Vector2(size * 0.5f, size * 0.5f)) / (size * 0.5f);
                    float a = Mathf.Clamp01(1f - d);
                    pixels[y * size + x] = new Color(1f, 1f, 1f, a * a);
                }
            }
            tex.SetPixels(pixels);
            tex.Apply(false, false);
            Cache[key] = tex;
            return tex;
        }

        // ---------------- Noise helpers ----------------

        /// <summary>Kafowalny Perlin: mieszanie 4 probek (u,v)/(u-1,v)/(u,v-1)/(u-1,v-1).</summary>
        private static float TileablePerlin(float u, float v, float scale, float offset)
        {
            float x = u * scale + offset;
            float y = v * scale + offset;
            float a = Mathf.PerlinNoise(x, y);
            float b = Mathf.PerlinNoise(x - scale, y);
            float c = Mathf.PerlinNoise(x, y - scale);
            float d = Mathf.PerlinNoise(x - scale, y - scale);
            return Mathf.Lerp(Mathf.Lerp(a, b, u), Mathf.Lerp(c, d, u), v);
        }

        private static float Fbm(float u, float v, float scale, int octaves, float offset)
        {
            float sum = 0f;
            float amp = 0.5f;
            float norm = 0f;
            float s = scale;
            for (int i = 0; i < octaves; i++)
            {
                sum += TileablePerlin(u, v, s, offset + i * 13.7f) * amp;
                norm += amp;
                s *= 2f;
                amp *= 0.5f;
            }
            return norm > 0f ? sum / norm : 0f;
        }

        private static float HashNoise(float u, float v, float scale, int seed)
        {
            int x = Mathf.FloorToInt(u * scale);
            int y = Mathf.FloorToInt(v * scale);
            int h = x * 374761393 + y * 668265263 + seed * 1442695041;
            h = (h ^ (h >> 13)) * 1274126177;
            return ((h ^ (h >> 16)) & 0xFFFF) / 65535f;
        }
    }
}
