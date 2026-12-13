// Last Neon — CorpseSystem: rozkład ciał po zabiciu (mechanika Wiktora).
// Ciała nie znikają od razu: rozkładają się od 30 min do 3 h czasu gry (losowo per ciało).
// Etapy: świeże -> rozkład (wygląd, muchy, kruki) -> szczątki/kości -> zniknięcie.
// Ciała przyciągają padlinożerców, można je przeszukać (łup), pochować (czyn czysty)
// lub ograbić (czyn winny przy świadkach); NEON odnotowuje czyny w losie gracza.
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.World
{
    public enum CorpseStage
    {
        Fresh = 0,       // świeże ciało
        Decomposing = 1, // rozkład: ciemnieje, muchy, kruki
        Remains = 2,     // szczątki / kości
        Gone = 3         // zniknęło
    }

    [Serializable]
    public class CorpseSaveData
    {
        public string corpseId;
        public string creatureType;
        public float x, y, z;
        public float totalDecayGameMinutes;
        public float elapsedGameMinutes;
        public int stage;
        public bool looted;
        public bool buried;
        public string killerName;
    }

    /// <summary>Zarządca ciał w świecie: spawn po śmierci, rozkład w czasie gry, padlinożercy, łup i pochówek.</summary>
    public class CorpseSystem : MonoBehaviour
    {
        public static CorpseSystem Instance { get; private set; }

        [Header("Rozkład (czas gry)")]
        [Tooltip("Minimalny czas rozkładu w minutach czasu gry.")]
        public float minDecayGameMinutes = 30f;
        [Tooltip("Maksymalny czas rozkładu w minutach czasu gry (3 h).")]
        public float maxDecayGameMinutes = 180f;
        [Tooltip("Ile minut czasu gry mija w 1 sekundzie rzeczywistej (skala czasu gry).")]
        public float gameMinutesPerRealSecond = 0.5f;

        [Header("Padlinożercy")]
        public float scavengerAttractRadius = 60f;
        public int maxScavengersPerCorpse = 4;

        [Header("Czyny (los NEON-a)")]
        public float buryDeedWeight = 6f;        // pochówek: czyn czysty
        public float lootDeedWeight = -8f;       // ograbienie przy świadkach: czyn winny
        public float witnessRadius = 30f;

        private readonly List<Corpse> _corpses = new List<Corpse>();
        private float _gameMinutes; // zegar czasu gry (minuty od startu świata)

        public float GameMinutes { get { return _gameMinutes; } }
        public IReadOnlyList<Corpse> Corpses { get { return _corpses; } }

        private void Awake()
        {
            if (Instance != null && Instance != this) { Destroy(gameObject); return; }
            Instance = this;
        }

        private void Update()
        {
            _gameMinutes += Time.deltaTime * gameMinutesPerRealSecond;
            for (int i = _corpses.Count - 1; i >= 0; i--)
            {
                Corpse c = _corpses[i];
                if (c == null) { _corpses.RemoveAt(i); continue; }
                c.Tick(_gameMinutes);
                if (c.Stage == CorpseStage.Gone) _corpses.RemoveAt(i);
            }
        }

        /// <summary>Statyczny spawn ciała po śmierci stworzenia/NPC. Tworzy system, jeśli go nie ma.</summary>
        public static Corpse SpawnCorpse(Vector3 position, string creatureType, string killerName = null, GameObject sourceBody = null)
        {
            if (Instance == null)
            {
                GameObject go = new GameObject("CorpseSystem");
                Instance = go.AddComponent<CorpseSystem>();
            }
            return Instance.Spawn(position, creatureType, killerName, sourceBody);
        }

        public Corpse Spawn(Vector3 position, string creatureType, string killerName = null, GameObject sourceBody = null)
        {
            float total = UnityEngine.Random.Range(minDecayGameMinutes, maxDecayGameMinutes);
            GameObject go = new GameObject("Corpse_" + creatureType);
            go.transform.position = position;
            Corpse corpse = go.AddComponent<Corpse>();
            corpse.Init(this, creatureType, total, _gameMinutes, killerName, sourceBody);
            _corpses.Add(corpse);
            return corpse;
        }

        /// <summary>Zgłoś czyn gracza do losu (FateSystem + NEON). Świadkowie w zasięgu wzmacniają wagę.</summary>
        public void ReportCorpseDeed(string deedName, float weight, Vector3 position, string actorName)
        {
            bool hasWitness = HasWitness(position, actorName);
            float finalWeight = weight;
            if (weight < 0f && !hasWitness) finalWeight = 0f; // ograbienie bez świadków: NPC nie widzą, NEON zna prawdę osobno
            FateSystem fate = FindObjectOfType<FateSystem>();
            if (fate != null)
            {
                fate.RegisterDeed(deedName, finalWeight);
            }
            // NEON odnotowuje czyn w losie niezależnie od świadków (prawda NEON-a).
            if (GameManager.Instance != null && GameManager.Instance.NeonClient != null)
            {
                RegionId region = RegionId.BielskoBiala;
                WorldMap map = FindObjectOfType<WorldMap>();
                if (map != null)
                {
                    RegionDefinition def = map.GetRegionAtPosition(position);
                    if (def != null) region = def.id;
                }
                GameManager.Instance.NeonClient.ReportDeed(new DeedReport
                {
                    playerName = actorName ?? "Marcus",
                    deedType = deedName,
                    weight = Mathf.RoundToInt(weight),
                    regionId = region.ToString(),
                    posX = position.x,
                    posY = position.y,
                    posZ = position.z,
                    timestampUtc = DateTime.UtcNow.ToString("o"),
                    note = hasWitness ? "swiadkowie" : "bez swiadkow"
                });
            }
        }

        public bool HasWitness(Vector3 position, string actorName)
        {
            // Świadek: NPC w zasięgu (komponenty NPC mają nazwę typu zawierającą "NPC").
            MonoBehaviour[] all = FindObjectsOfType<MonoBehaviour>();
            for (int i = 0; i < all.Length; i++)
            {
                if (all[i] == null) continue;
                string t = all[i].GetType().Name;
                if (t.IndexOf("NPC", StringComparison.OrdinalIgnoreCase) < 0) continue;
                if (Vector3.Distance(all[i].transform.position, position) <= witnessRadius) return true;
            }
            return false;
        }

        /// <summary>Przyciągnij padlinożerców (kruki/wilki) do rozkładającego się ciała.</summary>
        public void AttractScavengers(Corpse corpse)
        {
            if (corpse == null) return;
            MonoBehaviour[] all = FindObjectsOfType<MonoBehaviour>();
            int attracted = 0;
            for (int i = 0; i < all.Length && attracted < maxScavengersPerCorpse; i++)
            {
                if (all[i] == null) continue;
                string t = all[i].GetType().Name;
                bool isScavenger = t.Contains("RuneCrow") || t.Contains("NeonWolf");
                if (!isScavenger) continue;
                float d = Vector3.Distance(all[i].transform.position, corpse.transform.position);
                if (d > scavengerAttractRadius * 3f) continue;
                // Wyślij padlinożercę do ciała (metoda SetScavengeTarget, jeśli istnieje).
                var m = all[i].GetType().GetMethod("SetScavengeTarget", new[] { typeof(Vector3) });
                if (m != null) { m.Invoke(all[i], new object[] { corpse.transform.position }); attracted++; }
                else
                {
                    var agent = all[i].GetComponent<UnityEngine.AI.NavMeshAgent>();
                    if (agent != null && agent.enabled) { agent.SetDestination(corpse.transform.position); attracted++; }
                }
            }
            corpse.ScavengerCount = attracted;
        }

        public List<CorpseSaveData> GetSaveData()
        {
            List<CorpseSaveData> list = new List<CorpseSaveData>();
            for (int i = 0; i < _corpses.Count; i++)
            {
                if (_corpses[i] != null) list.Add(_corpses[i].ToSaveData());
            }
            return list;
        }

        public void LoadSaveData(List<CorpseSaveData> data)
        {
            if (data == null) return;
            for (int i = 0; i < data.Count; i++)
            {
                CorpseSaveData d = data[i];
                Corpse c = Spawn(new Vector3(d.x, d.y, d.z), d.creatureType, d.killerName);
                c.Restore(d, _gameMinutes);
            }
        }
    }
}
