// Last Neon — Secrets: sekrety i easter eggi (autorski szlif).
// Ukryte miejsca Meta Universum: kręgi runiczne, zakopane skrzynie,
// monolit z inskrypcją, kapliczka pierwszego wilka, tablica Amazing Legacy.
// Odkrycie sekretu odnotowuje NEON; Echo czasem podpowiada szeptem.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.World
{
    [Serializable]
    public class SecretDefinition
    {
        public string id;
        public string title;
        public string lore;
        public RegionId region;
        public Vector3 position;
        public float discoverRadius = 12f;
        public string rewardResource;
        public int rewardAmount;
    }

    public class Secrets : MonoBehaviour
    {
        public static Secrets Instance { get; private set; }
        public event Action<SecretDefinition> OnSecretDiscovered;

        public List<SecretDefinition> secrets = new List<SecretDefinition>();
        private readonly HashSet<string> _discovered = new HashSet<string>();
        private Transform _player;

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
            BuildDefaultSecrets();
            LoadDiscovered();
        }

        private void Start()
        {
            GameObject p = GameObject.FindGameObjectWithTag("Player");
            if (p != null) _player = p.transform;
        }

        private void Update()
        {
            if (_player == null)
            {
                GameObject p = GameObject.FindGameObjectWithTag("Player");
                if (p != null) _player = p.transform;
                return;
            }
            for (int i = 0; i < secrets.Count; i++)
            {
                SecretDefinition s = secrets[i];
                if (_discovered.Contains(s.id)) continue;
                if (Vector3.Distance(_player.position, s.position) <= s.discoverRadius)
                    Discover(s);
            }
        }

        public void Discover(SecretDefinition secret)
        {
            if (secret == null || _discovered.Contains(secret.id)) return;
            _discovered.Add(secret.id);
            SaveDiscovered();
            if (OnSecretDiscovered != null) OnSecretDiscovered.Invoke(secret);
            // NEON odnotowuje odkrycie; Echo komentuje w grze.
            LastNeon.NEON.NeonVoice voice = LastNeon.NEON.NeonVoice.Instance;
            if (voice != null) voice.Speak("NEON: Odkryłeś sekret: " + secret.title + ". " + secret.lore);
        }

        public bool IsDiscovered(string id) { return _discovered.Contains(id); }
        public int DiscoveredCount { get { return _discovered.Count; } }

        private void BuildDefaultSecrets()
        {
            if (secrets.Count > 0) return;
            secrets.Add(new SecretDefinition
            {
                id = "monolith_bielsko",
                title = "Monolit pod Bielskiem",
                lore = "Ciężki krąg z neonową szczeliną N. Pod nim śpią stare runy.",
                region = RegionId.BielskoBiala,
                position = new Vector3(-2600f, 0f, -2600f),
                rewardResource = "RuneStone", rewardAmount = 2
            });
            secrets.Add(new SecretDefinition
            {
                id = "first_wolf_shrine",
                title = "Kapliczka pierwszego wilka",
                lore = "Tu NEON obudził pierwsze stado. Wilki omijają to miejsce w ciszy.",
                region = RegionId.Wroclaw,
                position = new Vector3(-2400f, 0f, -600f),
                rewardResource = "NeonCrystal", rewardAmount = 1
            });
            secrets.Add(new SecretDefinition
            {
                id = "buried_cache_krakow",
                title = "Zakopana skrzynia",
                lore = "Ktoś zakopał zapasy przed burzą neonową i nigdy nie wrócił.",
                region = RegionId.Krakow,
                position = new Vector3(-600f, 0f, -2800f),
                rewardResource = "MetalScrap", rewardAmount = 6
            });
            secrets.Add(new SecretDefinition
            {
                id = "puszcza_heart",
                title = "Serce Puszczy",
                lore = "Prastare drzewo, przy którym golemy stoją jak strażnicy. Świetliki krążą tu nocą.",
                region = RegionId.Bialystok,
                position = new Vector3(2800f, 0f, 1400f),
                rewardResource = "Herbs", rewardAmount = 5
            });
            secrets.Add(new SecretDefinition
            {
                id = "amazing_legacy_plaque",
                title = "Tablica Amazing Legacy",
                lore = "Na betonie wyryto: 'Świat budują ci, którzy nie boją się go zmieniać.'",
                region = RegionId.Warszawa,
                position = new Vector3(600f, 0f, 600f),
                rewardResource = "NeonCrystal", rewardAmount = 2
            });
            secrets.Add(new SecretDefinition
            {
                id = "echo_whisper",
                title = "Szept Echo",
                lore = "Miejsce, w którym Echo po raz pierwszy powiedziała 'Marcus'.",
                region = RegionId.BielskoBiala,
                position = new Vector3(-2400f, 0f, -2400f),
                rewardResource = "RuneStone", rewardAmount = 1
            });
        }

        private void SaveDiscovered()
        {
            PlayerPrefs.SetString("LN_Secrets", string.Join(",", _discovered));
            PlayerPrefs.Save();
        }

        private void LoadDiscovered()
        {
            string raw = PlayerPrefs.GetString("LN_Secrets", "");
            if (string.IsNullOrEmpty(raw)) return;
            string[] parts = raw.Split(',');
            for (int i = 0; i < parts.Length; i++)
                if (!string.IsNullOrEmpty(parts[i])) _discovered.Add(parts[i]);
        }
    }
}
