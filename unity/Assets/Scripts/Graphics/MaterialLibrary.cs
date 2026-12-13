// Last Neon - MaterialLibrary.cs
// Materialy URP Lit (PBR) z proceduralnymi teksturami TextureGeneratora. Cache + GetMaterial(name).
// Nazwy: TerrainGrass, TerrainDirt, Rock, RuinConcrete, RoadAsphalt, Water, ScrapMetal,
//        NeonEmissive, Wood, RuneStone, Sand, VegetationLeaf, VegetationTrunk.
// Kierunek artystyczny (futurystyczny brutalizm): BrutalistConcrete, RustyRebar,
//        Hologram, NeonLine, EmberCrack.
using System.Collections.Generic;
using UnityEngine;

namespace LastNeon.Graphics
{
    public static class MaterialLibrary
    {
        private static readonly Dictionary<string, Material> Cache = new Dictionary<string, Material>();
        private static int _textureSize = 1024;
        private static Shader _litShader;

        public static int TextureSize { get { return _textureSize; } }

        private static Shader LitShader
        {
            get
            {
                if (_litShader == null) _litShader = Shader.Find("Universal Render Pipeline/Lit");
                return _litShader;
            }
        }

        /// <summary>Zmiana jakosci tekstur: czysci cache materialow (przebudowa przy nastepnym Get).</summary>
        public static void SetQuality(GraphicsQuality quality)
        {
            int size = TextureGenerator.SizeForQuality(quality);
            if (size == _textureSize && Cache.Count > 0) return;
            _textureSize = size;
            ClearCache();
        }

        public static void ClearCache()
        {
            foreach (KeyValuePair<string, Material> kv in Cache)
            {
                if (kv.Value != null) Object.Destroy(kv.Value);
            }
            Cache.Clear();
        }

        public static Material GetMaterial(string name)
        {
            if (string.IsNullOrEmpty(name)) name = "TerrainGrass";
            Material mat;
            if (Cache.TryGetValue(name, out mat) && mat != null) return mat;
            mat = Build(name);
            Cache[name] = mat;
            return mat;
        }

        public static bool HasMaterial(string name)
        {
            Material m;
            return Cache.TryGetValue(name, out m) && m != null;
        }

        // ---------- Mokre powierzchnie (swiat deszczu: gladkosc i odbicia po deszczu) ----------

        private static readonly Dictionary<string, float> BaseSmoothness = new Dictionary<string, float>();
        private static readonly Dictionary<string, Color> BaseColors = new Dictionary<string, Color>();
        private static float _wetness;

        public static float Wetness { get { return _wetness; } }

        /// <summary>
        /// Mokrosc 0..1 (z WeatherSystem): mokry kamien/drewno/beton ciemnieja i odbijaja swiatlo
        /// (wyzsza gladkosc), mokra trawa blyszczy. Materialy wody/emisyjne bez zmian.
        /// </summary>
        public static void SetWetness(float wetness)
        {
            _wetness = Mathf.Clamp01(wetness);
            foreach (KeyValuePair<string, Material> kv in Cache)
            {
                if (kv.Value == null) continue;
                string name = kv.Key;
                if (name == "Water" || name == "NeonEmissive" || name == "Hologram" || name == "NeonLine") continue;
                float baseSmooth;
                if (!BaseSmoothness.TryGetValue(name, out baseSmooth))
                {
                    baseSmooth = kv.Value.HasProperty("_Smoothness") ? kv.Value.GetFloat("_Smoothness") : 0.1f;
                    BaseSmoothness[name] = baseSmooth;
                    BaseColors[name] = kv.Value.HasProperty("_BaseColor") ? kv.Value.GetColor("_BaseColor") : Color.white;
                }
                if (kv.Value.HasProperty("_Smoothness"))
                    kv.Value.SetFloat("_Smoothness", Mathf.Clamp01(baseSmooth + _wetness * 0.55f));
                if (kv.Value.HasProperty("_BaseColor"))
                {
                    Color dry = BaseColors[name];
                    Color wet = dry * 0.72f; // mokre powierzchnie ciemnieja
                    wet.a = dry.a;
                    kv.Value.SetColor("_BaseColor", Color.Lerp(dry, wet, _wetness));
                }
            }
        }

        private static Material Build(string name)
        {
            switch (name)
            {
                case "TerrainGrass": return Lit(TextureType.GrassGround, 0f, 0.08f, 1.2f, new Vector2(8f, 8f));
                case "TerrainDirt": return Lit(TextureType.DirtGround, 0f, 0.05f, 1.4f, new Vector2(8f, 8f));
                case "Rock": return Lit(TextureType.Rock, 0f, 0.12f, 2.2f, new Vector2(3f, 3f));
                case "RuinConcrete": return Lit(TextureType.ConcreteRuin, 0f, 0.10f, 1.6f, new Vector2(2f, 2f));
                case "RoadAsphalt": return Lit(TextureType.AsphaltRoad, 0f, 0.18f, 1.0f, new Vector2(4f, 4f));
                case "ScrapMetal": return Lit(TextureType.ScrapMetal, 0.85f, 0.55f, 1.2f, new Vector2(2f, 2f));
                case "Wood": return Lit(TextureType.Wood, 0f, 0.20f, 1.0f, new Vector2(1f, 2f));
                case "RuneStone": return RuneStoneMaterial();
                case "NeonEmissive": return NeonMaterial();
                case "Water": return WaterMaterial();
                case "Sand":
                {
                    Material m = Lit(TextureType.DirtGround, 0f, 0.06f, 0.8f, new Vector2(6f, 6f));
                    m.SetColor("_BaseColor", new Color(1.15f, 1.05f, 0.75f));
                    return m;
                }
                case "VegetationLeaf":
                {
                    Material m = Lit(TextureType.GrassGround, 0f, 0.15f, 0.6f, new Vector2(1f, 1f));
                    m.SetColor("_BaseColor", new Color(0.7f, 1f, 0.7f));
                    m.SetFloat("_AlphaClip", 0f);
                    m.SetFloat("_Cull", 0f); // dwustronne liscie/trawa
                    return m;
                }
                case "VegetationTrunk": return Lit(TextureType.Wood, 0f, 0.10f, 1.3f, new Vector2(1f, 3f));
                case "BrutalistConcrete": return BrutalistConcreteMaterial();
                case "RustyRebar": return RustyRebarMaterial();
                case "Hologram": return HologramMaterial();
                case "NeonLine": return NeonLineMaterial();
                case "EmberCrack": return EmberCrackMaterial();
                default: return Lit(TextureType.Rock, 0f, 0.1f, 1f, Vector2.one);
            }
        }

        private static Material Lit(TextureType type, float metallic, float smoothness, float bumpScale, Vector2 tiling)
        {
            var mat = new Material(LitShader);
            mat.name = "LN_" + type;
            Texture2D albedo = TextureGenerator.GenerateAlbedo(type, _textureSize);
            Texture2D normal = TextureGenerator.GenerateNormalMap(type, _textureSize, 2f);
            mat.SetTexture("_BaseMap", albedo);
            mat.SetTextureScale("_BaseMap", tiling);
            mat.SetColor("_BaseColor", Color.white);
            if (normal != null)
            {
                mat.SetTexture("_BumpMap", normal);
                mat.SetTextureScale("_BumpMap", tiling);
                mat.SetFloat("_BumpScale", bumpScale);
                mat.EnableKeyword("_NORMALMAP");
            }
            mat.SetFloat("_Metallic", metallic);
            mat.SetFloat("_Smoothness", smoothness);
            mat.SetFloat("_Surface", 0f); // opaque
            mat.SetFloat("_AlphaClip", 0f);
            mat.renderQueue = -1;
            return mat;
        }

        private static Material NeonMaterial()
        {
            Material mat = Lit(TextureType.NeonEmissive, 0.2f, 0.6f, 0.4f, new Vector2(2f, 2f));
            Texture2D emission = TextureGenerator.GenerateAlbedo(TextureType.NeonEmissive, _textureSize);
            mat.SetTexture("_EmissionMap", emission);
            mat.SetTextureScale("_EmissionMap", new Vector2(2f, 2f));
            mat.SetColor("_EmissionColor", new Color(0.2f, 2.2f, 2.6f)); // HDR -> Bloom
            mat.EnableKeyword("_EMISSION");
            mat.globalIlluminationFlags = MaterialGlobalIlluminationFlags.RealtimeEmissive;
            return mat;
        }

        private static Material RuneStoneMaterial()
        {
            Material mat = Lit(TextureType.RuneStone, 0f, 0.25f, 1.8f, new Vector2(1f, 1f));
            Texture2D emission = TextureGenerator.GenerateAlbedo(TextureType.RuneStone, _textureSize);
            mat.SetTexture("_EmissionMap", emission);
            mat.SetColor("_EmissionColor", new Color(0.1f, 0.9f, 1.0f));
            mat.EnableKeyword("_EMISSION");
            return mat;
        }

        // ---------- Kierunek artystyczny: futurystyczny brutalizm ----------

        private static Material BrutalistConcreteMaterial()
        {
            // Monolity i surowe ruiny: ciemny beton, mocne pekniecia, szorstka powierzchnia.
            Material mat = Lit(TextureType.ConcreteRuin, 0f, 0.06f, 2.4f, new Vector2(1.5f, 1.5f));
            mat.name = "LN_BrutalistConcrete";
            mat.SetColor("_BaseColor", new Color(0.55f, 0.55f, 0.58f)); // przyciemnienie do surowego betonu
            return mat;
        }

        private static Material RustyRebarMaterial()
        {
            // Odsłoniete zbrojenia: skorodowany metal, wysoka metaliczność pod rdza.
            Material mat = Lit(TextureType.ScrapMetal, 0.9f, 0.35f, 1.6f, new Vector2(3f, 1f));
            mat.name = "LN_RustyRebar";
            mat.SetColor("_BaseColor", new Color(0.85f, 0.62f, 0.45f)); // ton rdzy
            return mat;
        }

        private static Material HologramMaterial()
        {
            // Futurystyczny hologram: polprzezroczysty, swiecacy cyjan, bez cieni, dwustronny.
            var mat = new Material(LitShader);
            mat.name = "LN_Hologram";
            Texture2D grid = TextureGenerator.GenerateAlbedo(TextureType.NeonEmissive, _textureSize);
            mat.SetTexture("_BaseMap", grid);
            mat.SetTextureScale("_BaseMap", new Vector2(3f, 3f));
            mat.SetColor("_BaseColor", new Color(0.15f, 0.85f, 1f, 0.35f));
            mat.SetTexture("_EmissionMap", grid);
            mat.SetColor("_EmissionColor", new Color(0.1f, 1.4f, 1.8f));
            mat.EnableKeyword("_EMISSION");
            mat.SetFloat("_Metallic", 0f);
            mat.SetFloat("_Smoothness", 0.9f);
            mat.SetFloat("_Surface", 1f);
            mat.SetFloat("_Blend", 1f); // Additive - hologram swieci na tle mroku
            mat.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.SrcAlpha);
            mat.SetFloat("_DstBlend", (float)UnityEngine.Rendering.BlendMode.One);
            mat.SetFloat("_ZWrite", 0f);
            mat.SetFloat("_Cull", 0f);
            mat.SetFloat("_ReceiveShadows", 0f);
            mat.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
            mat.renderQueue = (int)UnityEngine.Rendering.RenderQueue.Transparent + 10;
            return mat;
        }

        private static Material NeonLineMaterial()
        {
            // Neonowe linie swietlne (krawedzie monolitow, sciezki, oznaczenia): silna emisja HDR pod Bloom.
            Material mat = Lit(TextureType.NeonEmissive, 0.1f, 0.8f, 0.2f, new Vector2(6f, 1f));
            mat.name = "LN_NeonLine";
            Texture2D emission = TextureGenerator.GenerateAlbedo(TextureType.NeonEmissive, _textureSize);
            mat.SetTexture("_EmissionMap", emission);
            mat.SetTextureScale("_EmissionMap", new Vector2(6f, 1f));
            mat.SetColor("_EmissionColor", new Color(0.3f, 3.2f, 3.8f));
            mat.EnableKeyword("_EMISSION");
            mat.globalIlluminationFlags = MaterialGlobalIlluminationFlags.RealtimeEmissive;
            return mat;
        }

        private static Material EmberCrackMaterial()
        {
            // Zarzace sie pekniecia sejsmiczne: ciemna skala + ognista emisja w szczelinach.
            Material mat = Lit(TextureType.EmberCrack, 0f, 0.15f, 2.0f, new Vector2(2f, 2f));
            mat.name = "LN_EmberCrack";
            Texture2D emission = TextureGenerator.GenerateAlbedo(TextureType.EmberCrack, _textureSize);
            mat.SetTexture("_EmissionMap", emission);
            mat.SetTextureScale("_EmissionMap", new Vector2(2f, 2f));
            mat.SetColor("_EmissionColor", new Color(2.2f, 0.85f, 0.25f));
            mat.EnableKeyword("_EMISSION");
            mat.globalIlluminationFlags = MaterialGlobalIlluminationFlags.RealtimeEmissive;
            return mat;
        }

        private static Material WaterMaterial()
        {
            var mat = new Material(LitShader);
            mat.name = "LN_Water";
            Texture2D albedo = TextureGenerator.GenerateAlbedo(TextureType.Water, _textureSize);
            Texture2D normal = TextureGenerator.GenerateNormalMap(TextureType.Water, _textureSize, 1.2f);
            mat.SetTexture("_BaseMap", albedo);
            mat.SetTextureScale("_BaseMap", new Vector2(12f, 12f));
            mat.SetColor("_BaseColor", new Color(0.55f, 0.8f, 0.9f, 0.72f));
            if (normal != null)
            {
                mat.SetTexture("_BumpMap", normal);
                mat.SetTextureScale("_BumpMap", new Vector2(12f, 12f));
                mat.SetFloat("_BumpScale", 0.7f);
                mat.EnableKeyword("_NORMALMAP");
            }
            mat.SetFloat("_Metallic", 0f);
            mat.SetFloat("_Smoothness", 0.92f);
            // Przezroczystosc URP Lit: surface transparent + blending.
            mat.SetFloat("_Surface", 1f);
            mat.SetFloat("_Blend", 0f); // Alpha
            mat.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.SrcAlpha);
            mat.SetFloat("_DstBlend", (float)UnityEngine.Rendering.BlendMode.OneMinusSrcAlpha);
            mat.SetFloat("_ZWrite", 0f);
            mat.SetFloat("_AlphaClip", 0f);
            mat.SetFloat("_ReceiveShadows", 0f);
            mat.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
            mat.renderQueue = (int)UnityEngine.Rendering.RenderQueue.Transparent;
            return mat;
        }
    }
}
