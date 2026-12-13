// Last Neon — LivingWorld: żywy świat (autorski szlif).
// Świat oddycha niezależnie od gracza: odległe wycie wilków, stada kruków,
// roje świetlików o zmierzchu, migotanie neonów w ruinach, podmuchy wiatru
// i ticker wydarzeń NEON-a. Klimat futurystyczno-brutalistyczny i posępny.
using System.Collections;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.World
{
    public class LivingWorld : MonoBehaviour
    {
        [Header("Ambience")]
        public float eventMinInterval = 45f;
        public float eventMaxInterval = 120f;
        public AudioSource ambienceSource;

        private Transform _player;

        private void Start()
        {
            if (ambienceSource == null) ambienceSource = gameObject.AddComponent<AudioSource>();
            StartCoroutine(AmbientLoop());
        }

        private IEnumerator AmbientLoop()
        {
            while (true)
            {
                yield return new WaitForSeconds(Random.Range(eventMinInterval, eventMaxInterval));
                TriggerAmbientEvent();
            }
        }

        private void TriggerAmbientEvent()
        {
            if (_player == null)
            {
                GameObject p = GameObject.FindGameObjectWithTag("Player");
                if (p != null) _player = p.transform;
            }
            int roll = Random.Range(0, 5);
            switch (roll)
            {
                case 0: DistantWolfHowl(); break;
                case 1: CrowFlock(); break;
                case 2: NeonFlicker(); break;
                case 3: WindGust(); break;
                case 4: FireflySwarm(); break;
            }
        }

        private void DistantWolfHowl()
        {
            PlayTone(392f, 1.6f, 0.10f); // odległe wycie wilka
            LastNeon.NEON.NeonVoice voice = LastNeon.NEON.NeonVoice.Instance;
            if (voice != null && Random.value < 0.3f)
                voice.Speak("NEON: Stado ruszyło. Słyszysz? Świat nie śpi, nawet gdy ty śpisz.");
        }

        private void CrowFlock()
        {
            // Stado kruków przelatuje nad graczem (proste sylwetki w locie).
            if (_player == null) return;
            Vector3 start = _player.position + new Vector3(-60f, 25f, Random.Range(-20f, 20f));
            for (int i = 0; i < 5; i++)
            {
                GameObject crow = GameObject.CreatePrimitive(PrimitiveType.Cube);
                crow.transform.position = start + new Vector3(i * 1.5f, Random.Range(-1f, 1f), i * 0.8f);
                crow.transform.localScale = new Vector3(0.5f, 0.1f, 0.2f);
                Destroy(crow.GetComponent<Collider>());
                StartCoroutine(FlyCrow(crow));
            }
        }

        private IEnumerator FlyCrow(GameObject crow)
        {
            float t = 0f;
            while (crow != null && t < 8f)
            {
                t += Time.deltaTime;
                crow.transform.position += new Vector3(14f, Mathf.Sin(Time.time * 6f) * 0.4f, 0f) * Time.deltaTime;
                yield return null;
            }
            if (crow != null) Destroy(crow);
        }

        private void NeonFlicker()
        {
            // Neon w ruinach migocze i gaśnie — świat pamięta dawne miasta.
            PlayTone(1200f, 0.15f, 0.05f);
            Light[] lights = FindObjectsOfType<Light>();
            for (int i = 0; i < lights.Length; i++)
            {
                if (lights[i] != null && lights[i].type == LightType.Point && Random.value < 0.3f)
                    StartCoroutine(FlickerLight(lights[i]));
            }
        }

        private IEnumerator FlickerLight(Light light)
        {
            float original = light.intensity;
            for (int i = 0; i < 6; i++)
            {
                light.intensity = original * Random.Range(0.1f, 1.2f);
                yield return new WaitForSeconds(Random.Range(0.03f, 0.12f));
            }
            light.intensity = original;
        }

        private void WindGust()
        {
            // Podmuch wiatru: globalna siła wiatru dla roślinności.
            Shader.SetGlobalFloat("_WindStrength", Random.Range(1.5f, 3f));
            StartCoroutine(CalmWind());
        }

        private IEnumerator CalmWind()
        {
            yield return new WaitForSeconds(Random.Range(4f, 9f));
            Shader.SetGlobalFloat("_WindStrength", 1f);
        }

        private void FireflySwarm()
        {
            int hour = System.DateTime.Now.Hour;
            if (hour < 19 && hour > 5) return; // świetliki tylko o zmierzchu/nocy
            if (_player == null) return;
            GameObject go = new GameObject("FireflySwarm");
            go.transform.position = _player.position + new Vector3(Random.Range(-15f, 15f), 1.5f, Random.Range(-15f, 15f));
            ParticleSystem ps = go.AddComponent<ParticleSystem>();
            var main = ps.main;
            main.startSize = 0.06f;
            main.startSpeed = 0.4f;
            main.startLifetime = 3f;
            main.maxParticles = 40;
            var emission = ps.emission;
            emission.rateOverTime = 8f;
            var shape = ps.shape;
            shape.shapeType = ParticleSystemShapeType.Sphere;
            shape.radius = 4f;
            Destroy(go, 20f);
        }

        private void PlayTone(float frequency, float duration, float volume)
        {
            if (ambienceSource == null) return;
            int sampleRate = 22050;
            int samples = (int)(sampleRate * duration);
            float[] data = new float[samples];
            for (int i = 0; i < samples; i++)
            {
                float t = (float)i / sampleRate;
                float env = Mathf.Sin(Mathf.PI * i / samples);
                float f = frequency * (1f + 0.1f * Mathf.Sin(2f * Mathf.PI * 0.7f * t));
                data[i] = env * volume * Mathf.Sin(2f * Mathf.PI * f * t);
            }
            AudioClip clip = AudioClip.Create("Ambience", samples, 1, sampleRate, false);
            clip.SetData(data, 0);
            ambienceSource.PlayOneShot(clip);
        }
    }
}
