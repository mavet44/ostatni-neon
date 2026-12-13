// Last Neon — Corpse: pojedyncze ciało i jego rozkład w czasie gry.
// Etapy: świeże -> rozkład (ciemnieje, muchy, kruki/padlinożercy) -> szczątki/kości -> zniknięcie.
// Interakcje: przeszukaj (łup), pochowaj (czyn czysty), ograbij (czyn winny przy świadkach).
using System;
using System.Collections.Generic;
using UnityEngine;
using LastNeon.Core;
using LastNeon.Player;

namespace LastNeon.World
{
    [Serializable]
    public class CorpseLootEntry
    {
        public ResourceType resource;
        public int amount;
    }

    public class Corpse : MonoBehaviour
    {
        public string CorpseId { get; private set; }
        public string CreatureType { get; private set; }
        public string KillerName { get; private set; }
        public CorpseStage Stage { get; private set; }
        public float TotalDecayGameMinutes { get; private set; }
        public bool Looted { get; private set; }
        public bool Buried { get; private set; }
        public int ScavengerCount { get; set; }
        public List<CorpseLootEntry> Loot { get; private set; }

        private CorpseSystem _system;
        private float _spawnGameMinutes;
        private float _elapsedGameMinutes;
        private GameObject _bodyVisual;
        private GameObject _bonesVisual;
        private ParticleSystem _flies;
        private bool _scavengersCalled;
        private bool _lootedByPlayer;

        // Progi etapów jako ułamek całkowitego czasu rozkładu.
        private const float DecomposeAt = 0.25f;  // po 25% czasu: rozkład
        private const float RemainsAt = 0.70f;    // po 70% czasu: szczątki/kości

        public void Init(CorpseSystem system, string creatureType, float totalDecayGameMinutes, float nowGameMinutes, string killerName, GameObject sourceBody = null)
        {
            _system = system;
            CreatureType = creatureType ?? "Unknown";
            KillerName = killerName;
            TotalDecayGameMinutes = Mathf.Max(1f, totalDecayGameMinutes);
            _spawnGameMinutes = nowGameMinutes;
            CorpseId = Guid.NewGuid().ToString("N").Substring(0, 8);
            Stage = CorpseStage.Fresh;
            Loot = BuildLoot(CreatureType);
            BuildVisuals(sourceBody);
            ApplyStageVisuals();
        }

        public void Restore(CorpseSaveData data, float nowGameMinutes)
        {
            if (data == null) return;
            CorpseId = data.corpseId;
            CreatureType = data.creatureType;
            KillerName = data.killerName;
            TotalDecayGameMinutes = Mathf.Max(1f, data.totalDecayGameMinutes);
            _elapsedGameMinutes = data.elapsedGameMinutes;
            _spawnGameMinutes = nowGameMinutes - _elapsedGameMinutes;
            Looted = data.looted;
            Buried = data.buried;
            Stage = (CorpseStage)data.stage;
            ApplyStageVisuals();
        }

        public CorpseSaveData ToSaveData()
        {
            return new CorpseSaveData
            {
                corpseId = CorpseId,
                creatureType = CreatureType,
                x = transform.position.x,
                y = transform.position.y,
                z = transform.position.z,
                totalDecayGameMinutes = TotalDecayGameMinutes,
                elapsedGameMinutes = _elapsedGameMinutes,
                stage = (int)Stage,
                looted = Looted,
                buried = Buried,
                killerName = KillerName
            };
        }

        public void Tick(float nowGameMinutes)
        {
            if (Stage == CorpseStage.Gone) return;
            _elapsedGameMinutes = nowGameMinutes - _spawnGameMinutes;
            float f = TotalDecayGameMinutes <= 0f ? 1f : _elapsedGameMinutes / TotalDecayGameMinutes;
            CorpseStage next = f >= 1f ? CorpseStage.Gone
                : f >= RemainsAt ? CorpseStage.Remains
                : f >= DecomposeAt ? CorpseStage.Decomposing
                : CorpseStage.Fresh;
            if (next != Stage)
            {
                Stage = next;
                ApplyStageVisuals();
                if (Stage == CorpseStage.Decomposing && !_scavengersCalled)
                {
                    _scavengersCalled = true;
                    if (_system != null) _system.AttractScavengers(this);
                }
                if (Stage == CorpseStage.Gone)
                {
                    Destroy(gameObject);
                }
            }
        }

        /// <summary>Przeszukaj ciało: zwraca łup i dodaje zasoby do ekwipunku gracza.</summary>
        public List<CorpseLootEntry> Search(Inventory inventory, string actorName)
        {
            if (Looted || Buried || Stage == CorpseStage.Gone) return new List<CorpseLootEntry>();
            Looted = true;
            _lootedByPlayer = true;
            if (inventory != null)
            {
                for (int i = 0; i < Loot.Count; i++)
                {
                    inventory.AddResource(Loot[i].resource.ToString(), Loot[i].amount);
                }
            }
            // Ograbienie ciała: czyn winny przy świadkach (NEON odnotowuje zawsze).
            if (_system != null) _system.ReportCorpseDeed("LootedCorpse", _system.lootDeedWeight, transform.position, actorName);
            return Loot;
        }

        /// <summary>Pochowaj ciało: czyn czysty, ciało znika (grób), padlinożercy odchodzą.</summary>
        public void Bury(string actorName)
        {
            if (Buried || Stage == CorpseStage.Gone) return;
            Buried = true;
            if (_system != null) _system.ReportCorpseDeed("BuriedCorpse", _system.buryDeedWeight, transform.position, actorName);
            Stage = CorpseStage.Gone;
            Destroy(gameObject);
        }

        /// <summary>Czy ciało można jeszcze przeszukać/pochować.</summary>
        public bool CanInteract { get { return !Buried && Stage != CorpseStage.Gone; } }

        public string GetStageName()
        {
            switch (Stage)
            {
                case CorpseStage.Fresh: return "świeże ciało";
                case CorpseStage.Decomposing: return "rozkładające się ciało";
                case CorpseStage.Remains: return "szczątki";
                default: return "zniknęło";
            }
        }

        private List<CorpseLootEntry> BuildLoot(string creatureType)
        {
            List<CorpseLootEntry> loot = new List<CorpseLootEntry>();
            string t = (creatureType ?? "").ToLowerInvariant();
            if (t.Contains("wolf"))
            {
                loot.Add(new CorpseLootEntry { resource = ResourceType.Food, amount = UnityEngine.Random.Range(1, 4) });
                if (UnityEngine.Random.value < 0.35f) loot.Add(new CorpseLootEntry { resource = ResourceType.NeonCrystal, amount = 1 });
            }
            else if (t.Contains("golem"))
            {
                loot.Add(new CorpseLootEntry { resource = ResourceType.MetalScrap, amount = UnityEngine.Random.Range(2, 6) });
                loot.Add(new CorpseLootEntry { resource = ResourceType.Stone, amount = UnityEngine.Random.Range(1, 4) });
            }
            else if (t.Contains("crow"))
            {
                loot.Add(new CorpseLootEntry { resource = ResourceType.Food, amount = 1 });
                if (UnityEngine.Random.value < 0.25f) loot.Add(new CorpseLootEntry { resource = ResourceType.RuneStone, amount = 1 });
            }
            else if (t.Contains("npc") || t.Contains("survivor") || t.Contains("human"))
            {
                loot.Add(new CorpseLootEntry { resource = ResourceType.Food, amount = UnityEngine.Random.Range(0, 3) });
                if (UnityEngine.Random.value < 0.4f) loot.Add(new CorpseLootEntry { resource = ResourceType.Herbs, amount = 1 });
                if (UnityEngine.Random.value < 0.3f) loot.Add(new CorpseLootEntry { resource = ResourceType.Wood, amount = UnityEngine.Random.Range(1, 3) });
            }
            else
            {
                loot.Add(new CorpseLootEntry { resource = ResourceType.Food, amount = UnityEngine.Random.Range(0, 2) });
            }
            return loot;
        }

        private void BuildVisuals(GameObject sourceBody)
        {
            // Ciało: jeśli przekazano model źródła, użyj go (odłączony od martwego obiektu);
            // inaczej prosty kształt zastępczy (w edytorze podmieniany prefabem).
            if (sourceBody != null)
            {
                _bodyVisual = sourceBody;
                _bodyVisual.transform.SetParent(transform, false);
                _bodyVisual.transform.localPosition = Vector3.zero;
            }
            else
            {
                _bodyVisual = GameObject.CreatePrimitive(PrimitiveType.Capsule);
                _bodyVisual.transform.SetParent(transform, false);
                _bodyVisual.transform.localScale = new Vector3(0.5f, 0.25f, 1.1f);
                _bodyVisual.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
                Destroy(_bodyVisual.GetComponent<Collider>());
            }
            // Kości: jasny, spłaszczony kształt widoczny w etapie szczątków.
            _bonesVisual = GameObject.CreatePrimitive(PrimitiveType.Cube);
            _bonesVisual.transform.SetParent(transform, false);
            _bonesVisual.transform.localScale = new Vector3(0.4f, 0.08f, 0.9f);
            _bonesVisual.SetActive(false);
            Destroy(_bonesVisual.GetComponent<Collider>());
            SetColor(_bonesVisual, new Color(0.85f, 0.82f, 0.72f));

            // Muchy: prosty system cząsteczek nad ciałem (etap rozkładu).
            GameObject fliesGo = new GameObject("Flies");
            fliesGo.transform.SetParent(transform, false);
            fliesGo.transform.localPosition = new Vector3(0f, 0.4f, 0f);
            _flies = fliesGo.AddComponent<ParticleSystem>();
            var main = _flies.main;
            main.loop = true;
            main.startSize = 0.03f;
            main.startSpeed = 0.6f;
            main.startLifetime = 1.2f;
            main.maxParticles = 24;
            var emission = _flies.emission;
            emission.rateOverTime = 10f;
            var shape = _flies.shape;
            shape.shapeType = ParticleSystemShapeType.Sphere;
            shape.radius = 0.5f;
            _flies.Stop();
        }

        private void ApplyStageVisuals()
        {
            if (_bodyVisual != null)
            {
                _bodyVisual.SetActive(Stage == CorpseStage.Fresh || Stage == CorpseStage.Decomposing);
                if (Stage == CorpseStage.Fresh) SetColor(_bodyVisual, new Color(0.55f, 0.5f, 0.48f));
                else if (Stage == CorpseStage.Decomposing) SetColor(_bodyVisual, new Color(0.25f, 0.22f, 0.18f));
            }
            if (_bonesVisual != null) _bonesVisual.SetActive(Stage == CorpseStage.Remains);
            if (_flies != null)
            {
                if (Stage == CorpseStage.Decomposing) _flies.Play();
                else _flies.Stop();
            }
        }

        private void SetColor(GameObject go, Color color)
        {
            Renderer r = go.GetComponent<Renderer>();
            if (r == null) return;
            Material m = new Material(r.sharedMaterial);
            if (m.HasProperty("_BaseColor")) m.SetColor("_BaseColor", color);
            else if (m.HasProperty("_Color")) m.SetColor("_Color", color);
            r.material = m;
        }
    }
}
