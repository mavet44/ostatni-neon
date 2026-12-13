// Last Neon - ParticleEffects.cs
// Fabryka ParticleSystem w kodzie. Klimat: futurystyczny brutalizm, zywioły neon/ogien/woda.
// Efekty: CampfireSparks, Dust, Leaves, Rain, Snow, NeonStorm, Footprints, SpellBurst,
//         FireBurst (pozar/wybuch ognia), EmberRain (deszcz zaru), NeonStormLightning (blyskawica neonowa).
using System.Collections;
using UnityEngine;

namespace LastNeon.Graphics
{
    public enum EffectType
    {
        CampfireSparks = 0,
        Dust = 1,
        Leaves = 2,
        Rain = 3,
        Snow = 4,
        NeonStorm = 5,
        Footprints = 6,
        SpellBurst = 7,
        FireBurst = 8,
        EmberRain = 9,
        NeonStormLightning = 10
    }

    /// <summary>Pomocniczy blysk swiatla dla NeonStormLightning (migotanie + autodestrukcja).</summary>
    public class LightningFlash : MonoBehaviour
    {
        public float duration = 0.45f;
        private Light _light;
        private float _t;

        private void Awake()
        {
            _light = GetComponent<Light>();
            if (_light == null) _light = gameObject.AddComponent<Light>();
            _light.type = LightType.Point;
            _light.range = 60f;
            _light.color = new Color(0.45f, 0.85f, 1f);
            _light.intensity = 0f;
        }

        private void Update()
        {
            _t += Time.deltaTime;
            float k = Mathf.Clamp01(_t / duration);
            float flicker = (Mathf.Sin(_t * 90f) > 0f ? 1f : 0.25f) * (1f - k);
            _light.intensity = flicker * 8f;
            if (k >= 1f) Destroy(gameObject);
        }
    }

    public static class ParticleEffects
    {
        private static Material _additiveMat;
        private static Material _alphaMat;
        private static float _countMultiplier = 1f;

        /// <summary>Mnoznik liczby czasteczek wg jakosci (QualityManager).</summary>
        public static float CountMultiplier
        {
            get { return _countMultiplier; }
            set { _countMultiplier = Mathf.Clamp(value, 0.1f, 2f); }
        }

        private static Material AdditiveMaterial
        {
            get
            {
                if (_additiveMat == null)
                {
                    Shader sh = Shader.Find("Universal Render Pipeline/Particles/Unlit");
                    _additiveMat = new Material(sh);
                    _additiveMat.name = "LN_ParticleAdditive";
                    _additiveMat.SetTexture("_BaseMap", TextureGenerator.GenerateSoftCircle(64));
                    _additiveMat.SetFloat("_Surface", 1f);
                    _additiveMat.SetFloat("_Blend", 1f); // Additive
                    _additiveMat.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.SrcAlpha);
                    _additiveMat.SetFloat("_DstBlend", (float)UnityEngine.Rendering.BlendMode.One);
                    _additiveMat.SetFloat("_ZWrite", 0f);
                    _additiveMat.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
                    _additiveMat.renderQueue = (int)UnityEngine.Rendering.RenderQueue.Transparent;
                }
                return _additiveMat;
            }
        }

        private static Material AlphaMaterial
        {
            get
            {
                if (_alphaMat == null)
                {
                    Shader sh = Shader.Find("Universal Render Pipeline/Particles/Unlit");
                    _alphaMat = new Material(sh);
                    _alphaMat.name = "LN_ParticleAlpha";
                    _alphaMat.SetTexture("_BaseMap", TextureGenerator.GenerateSoftCircle(64));
                    _alphaMat.SetFloat("_Surface", 1f);
                    _alphaMat.SetFloat("_Blend", 0f); // Alpha
                    _alphaMat.SetFloat("_SrcBlend", (float)UnityEngine.Rendering.BlendMode.SrcAlpha);
                    _alphaMat.SetFloat("_DstBlend", (float)UnityEngine.Rendering.BlendMode.OneMinusSrcAlpha);
                    _alphaMat.SetFloat("_ZWrite", 0f);
                    _alphaMat.EnableKeyword("_SURFACE_TYPE_TRANSPARENT");
                    _alphaMat.renderQueue = (int)UnityEngine.Rendering.RenderQueue.Transparent;
                }
                return _alphaMat;
            }
        }

        /// <summary>Tworzy efekt w pozycji. autoDestroySeconds > 0: niszczy po czasie (efekty jednorazowe).</summary>
        public static ParticleSystem Create(EffectType type, Vector3 position, Transform parent = null, float autoDestroySeconds = 0f)
        {
            var go = new GameObject("FX_" + type);
            go.transform.position = position;
            if (parent != null) go.transform.SetParent(parent, true);

            var ps = go.AddComponent<ParticleSystem>();
            var renderer = go.GetComponent<ParticleSystemRenderer>();
            renderer.renderMode = ParticleSystemRenderMode.Billboard;
            renderer.sortingOrder = 10;

            switch (type)
            {
                case EffectType.CampfireSparks: SetupCampfireSparks(ps, renderer); break;
                case EffectType.Dust: SetupDust(ps, renderer); break;
                case EffectType.Leaves: SetupLeaves(ps, renderer); break;
                case EffectType.Rain: SetupRain(ps, renderer); break;
                case EffectType.Snow: SetupSnow(ps, renderer); break;
                case EffectType.NeonStorm: SetupNeonStorm(ps, renderer); break;
                case EffectType.Footprints: SetupFootprints(ps, renderer); break;
                case EffectType.SpellBurst: SetupSpellBurst(ps, renderer); break;
                case EffectType.FireBurst: SetupFireBurst(ps, renderer); break;
                case EffectType.EmberRain: SetupEmberRain(ps, renderer); break;
                case EffectType.NeonStormLightning: SetupNeonStormLightning(ps, renderer); break;
            }

            ps.Play();
            if (autoDestroySeconds > 0f) Object.Destroy(go, autoDestroySeconds);
            return ps;
        }

        private static int Scaled(int count)
        {
            return Mathf.Max(1, Mathf.RoundToInt(count * _countMultiplier));
        }

        private static void Base(ParticleSystem ps, float duration, bool loop, int maxParticles)
        {
            var main = ps.main;
            main.duration = duration;
            main.loop = loop;
            main.maxParticles = Scaled(maxParticles);
            main.simulationSpace = ParticleSystemSimulationSpace.World;
            main.playOnAwake = false;
        }

        private static void SetupCampfireSparks(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 2f, true, 200);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.6f, 1.6f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(1.2f, 2.8f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.03f, 0.09f);
            main.gravityModifier = -0.25f; // iskry unosza sie
            main.startColor = new Color(1f, 0.62f, 0.15f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(40);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Cone;
            shape.angle = 18f;
            shape.radius = 0.25f;
            var color = ps.colorOverLifetime;
            color.enabled = true;
            var grad = new Gradient();
            grad.SetKeys(
                new[] { new GradientColorKey(new Color(1f, 0.85f, 0.3f), 0f), new GradientColorKey(new Color(0.9f, 0.25f, 0.05f), 1f) },
                new[] { new GradientAlphaKey(1f, 0f), new GradientAlphaKey(0f, 1f) });
            color.color = grad;
            renderer.material = AdditiveMaterial;
        }

        private static void SetupDust(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 5f, true, 300);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(3f, 6f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(0.1f, 0.4f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.15f, 0.5f);
            main.startColor = new Color(0.75f, 0.72f, 0.65f, 0.25f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(12);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(20f, 3f, 20f);
            var noise = ps.noise;
            noise.enabled = true;
            noise.strength = 0.4f;
            renderer.material = AlphaMaterial;
        }

        private static void SetupLeaves(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 6f, true, 150);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(4f, 8f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(0.2f, 0.6f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.12f, 0.25f);
            main.gravityModifier = 0.12f;
            main.startRotation = new ParticleSystem.MinMaxCurve(0f, 6.28f);
            main.startColor = new Color(0.45f, 0.6f, 0.2f, 0.9f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(8);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(24f, 6f, 24f);
            var noise = ps.noise;
            noise.enabled = true;
            noise.strength = 1.2f;
            noise.frequency = 0.4f;
            var rot = ps.rotationOverLifetime;
            rot.enabled = true;
            rot.z = new ParticleSystem.MinMaxCurve(-2f, 2f);
            renderer.material = AlphaMaterial;
        }

        private static void SetupRain(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 1f, true, 2000);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.7f, 1.1f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(14f, 20f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.04f, 0.07f);
            main.gravityModifier = 0.6f;
            main.startColor = new Color(0.65f, 0.78f, 0.92f, 0.55f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(900);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(40f, 1f, 40f);
            ps.transform.position += Vector3.up * 18f;
            renderer.renderMode = ParticleSystemRenderMode.Stretch;
            renderer.lengthScale = 6f;
            renderer.material = AlphaMaterial;
        }

        private static void SetupSnow(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 4f, true, 1200);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(5f, 9f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(0.8f, 1.6f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.05f, 0.14f);
            main.gravityModifier = 0.25f;
            main.startColor = new Color(0.95f, 0.97f, 1f, 0.9f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(220);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(40f, 1f, 40f);
            ps.transform.position += Vector3.up * 16f;
            var noise = ps.noise;
            noise.enabled = true;
            noise.strength = 0.8f;
            noise.frequency = 0.3f;
            renderer.material = AlphaMaterial;
        }

        private static void SetupNeonStorm(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            // Burza neonowa: dryfujace swietliste drobiny cyjan/magenta + smugi.
            Base(ps, 3f, true, 800);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(1.5f, 3.5f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(2f, 6f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.05f, 0.18f);
            main.startColor = new ParticleSystem.MinMaxGradient(new Color(0f, 0.9f, 1f), new Color(1f, 0.2f, 0.9f));
            var emission = ps.emission;
            emission.rateOverTime = Scaled(160);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(50f, 14f, 50f);
            var noise = ps.noise;
            noise.enabled = true;
            noise.strength = 2.5f;
            noise.frequency = 0.5f;
            renderer.material = AdditiveMaterial;
        }

        private static void SetupFootprints(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            // Slady stop: krotkie, plaskie drobiny pylu przy ziemi (emisja sterowana ruchem gracza).
            Base(ps, 1f, false, 100);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.8f, 1.4f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(0.05f, 0.2f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.18f, 0.3f);
            main.startColor = new Color(0.35f, 0.28f, 0.18f, 0.5f);
            var emission = ps.emission;
            emission.rateOverTime = 0f;
            emission.SetBursts(new[] { new ParticleSystem.Burst(0f, (short)Scaled(6)) });
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Circle;
            shape.radius = 0.25f;
            shape.rotation = new Vector3(90f, 0f, 0f);
            renderer.material = AlphaMaterial;
        }

        private static void SetupSpellBurst(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            Base(ps, 1f, false, 300);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.5f, 1.2f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(3f, 8f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.06f, 0.2f);
            main.startColor = new ParticleSystem.MinMaxGradient(new Color(0.2f, 1f, 0.95f), new Color(0.6f, 0.3f, 1f));
            var emission = ps.emission;
            emission.rateOverTime = 0f;
            emission.SetBursts(new[] { new ParticleSystem.Burst(0f, (short)Scaled(120)) });
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Sphere;
            shape.radius = 0.3f;
            var size = ps.sizeOverLifetime;
            size.enabled = true;
            size.size = new ParticleSystem.MinMaxCurve(1f, AnimationCurve.EaseInOut(0f, 1f, 1f, 0f));
            renderer.material = AdditiveMaterial;
        }

        private static void SetupFireBurst(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            // Zywioł ognia: gwaltowny wybuch plomieni (pozar, eksplozja, pekniecie sejsmiczne).
            Base(ps, 1.2f, false, 600);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.5f, 1.4f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(4f, 11f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.25f, 0.7f);
            main.gravityModifier = -0.35f; // plomienie unosza sie
            main.startColor = new Color(1f, 0.55f, 0.12f);
            var emission = ps.emission;
            emission.rateOverTime = 0f;
            emission.SetBursts(new[]
            {
                new ParticleSystem.Burst(0f, (short)Scaled(220)),
                new ParticleSystem.Burst(0.12f, (short)Scaled(120))
            });
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Sphere;
            shape.radius = 0.5f;
            var color = ps.colorOverLifetime;
            color.enabled = true;
            var grad = new Gradient();
            grad.SetKeys(
                new[]
                {
                    new GradientColorKey(new Color(1f, 0.95f, 0.6f), 0f),
                    new GradientColorKey(new Color(1f, 0.45f, 0.08f), 0.45f),
                    new GradientColorKey(new Color(0.45f, 0.08f, 0.02f), 1f)
                },
                new[] { new GradientAlphaKey(1f, 0f), new GradientAlphaKey(0.9f, 0.6f), new GradientAlphaKey(0f, 1f) });
            color.color = grad;
            var size = ps.sizeOverLifetime;
            size.enabled = true;
            size.size = new ParticleSystem.MinMaxCurve(1f, AnimationCurve.EaseInOut(0f, 0.6f, 1f, 0.1f));
            renderer.material = AdditiveMaterial;
        }

        private static void SetupEmberRain(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            // Deszcz zaru: wolno opadajace zarzace sie drobiny (po pozarze / nad peknieciami).
            Base(ps, 5f, true, 500);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(3f, 6f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(0.4f, 1.2f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.03f, 0.09f);
            main.gravityModifier = 0.35f;
            main.startColor = new Color(1f, 0.5f, 0.1f);
            var emission = ps.emission;
            emission.rateOverTime = Scaled(60);
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Box;
            shape.scale = new Vector3(30f, 1f, 30f);
            ps.transform.position += Vector3.up * 10f;
            var noise = ps.noise;
            noise.enabled = true;
            noise.strength = 1.0f;
            noise.frequency = 0.6f;
            var color = ps.colorOverLifetime;
            color.enabled = true;
            var grad = new Gradient();
            grad.SetKeys(
                new[] { new GradientColorKey(new Color(1f, 0.8f, 0.3f), 0f), new GradientColorKey(new Color(0.6f, 0.12f, 0.02f), 1f) },
                new[] { new GradientAlphaKey(1f, 0f), new GradientAlphaKey(0.4f, 0.8f), new GradientAlphaKey(0f, 1f) });
            color.color = grad;
            renderer.material = AdditiveMaterial;
        }

        private static void SetupNeonStormLightning(ParticleSystem ps, ParticleSystemRenderer renderer)
        {
            // Blyskawica burzy neonowej: szybkie smugi cyjan/magenta + blysk swiatla punktowego.
            Base(ps, 0.5f, false, 200);
            var main = ps.main;
            main.startLifetime = new ParticleSystem.MinMaxCurve(0.12f, 0.35f);
            main.startSpeed = new ParticleSystem.MinMaxCurve(18f, 34f);
            main.startSize = new ParticleSystem.MinMaxCurve(0.05f, 0.12f);
            main.startColor = new ParticleSystem.MinMaxGradient(new Color(0.5f, 0.95f, 1f), new Color(1f, 0.3f, 1f));
            var emission = ps.emission;
            emission.rateOverTime = 0f;
            emission.SetBursts(new[] { new ParticleSystem.Burst(0f, (short)Scaled(90)) });
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Cone;
            shape.angle = 12f;
            shape.radius = 0.4f;
            ps.transform.rotation = Quaternion.Euler(180f, 0f, 0f); // smugi w dol
            renderer.renderMode = ParticleSystemRenderMode.Stretch;
            renderer.lengthScale = 10f;
            renderer.material = AdditiveMaterial;

            var flash = ps.gameObject.AddComponent<LightningFlash>();
            flash.duration = 0.45f;
            Object.Destroy(ps.gameObject, 1.2f);
        }

        /// <summary>Efekt pogodowy sledzacy kamere (deszcz/snieg/burza): przypina do kamery glownej.</summary>
        public static ParticleSystem CreateWeatherEffect(EffectType type)
        {
            Camera cam = Camera.main;
            Vector3 pos = cam != null ? cam.transform.position : Vector3.zero;
            ParticleSystem ps = Create(type, pos, cam != null ? cam.transform : null);
            if (ps != null)
            {
                var main = ps.main;
                main.simulationSpace = ParticleSystemSimulationSpace.World;
            }
            return ps;
        }
    }
}
