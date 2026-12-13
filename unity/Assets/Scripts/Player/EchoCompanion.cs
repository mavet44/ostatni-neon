// Last Neon - EchoCompanion.cs
// Echo: towarzysz Technomanta. Podaza za wlascicielem, aura many, leczy ponizej 50% HP.
// Ostrzega Marcusa o trzesieniach (wspolpraca z SeismicSystem przez event).
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class EchoCompanion : MonoBehaviour, IDamageable
    {
        [Header("Podazanie")]
        public float followDistance = 2.5f;
        public float moveSpeed = 5f;
        public float teleportDistance = 25f;
        public float hoverHeight = 1.2f;

        [Header("Aura i leczenie")]
        public float auraRadius = 6f;
        public float manaAuraPerSecond = 2f;
        public float healPerSecond = 5f;
        [Range(0f, 1f)] public float healBelowRatio = 0.5f;

        public PlayerClass EchoClass { get { return PlayerClass.Technik; } } // Technomanta
        public GameObject Owner { get; private set; }

        [Header("Integralność (Echo też może zostać wyłączona)")]
        public float maxIntegrity = 100f;
        public float reactivateSeconds = 120f; // NEON reaktywuje Echo (jest programem, nie ciałem)
        public float Integrity { get; private set; }
        public bool IsOnline { get { return Integrity > 0f; } }
        private float _offlineTimer;

        public event Action<string> OnEchoMessage;

        private SurvivalStats _ownerStats;
        private CharacterController _controller;
        private float _verticalVelocity;

        private void Awake()
        {
            _controller = GetComponent<CharacterController>();
            Integrity = maxIntegrity;
        }

        /// <summary>Obrazenia Echo: integralnosc spada; przy 0 Echo wylacza sie, NEON ja reaktywuje.</summary>
        public void TakeDamage(float amount, GameObject source)
        {
            if (!IsOnline || amount <= 0f) return;
            Integrity = Mathf.Max(0f, Integrity - amount);
            if (Integrity <= 0f)
            {
                _offlineTimer = reactivateSeconds;
                Say("Echo offline... NEON mnie przywróci. Uważaj na siebie.");
                if (_controller != null) _controller.enabled = false;
            }
            else
            {
                Say("Uszkodzenie integralności: " + Integrity.ToString("0") + "%");
            }
        }

        public void SetOwner(GameObject owner)
        {
            Owner = owner;
            _ownerStats = owner != null ? owner.GetComponent<SurvivalStats>() : null;
            Say("Echo online. Trzymam się blisko.");
        }

        private void Update()
        {
            if (!IsOnline)
            {
                _offlineTimer -= Time.deltaTime;
                if (_offlineTimer <= 0f)
                {
                    Integrity = maxIntegrity;
                    if (_controller != null) _controller.enabled = true;
                    Say("Echo online. NEON przywrócił moją integralność.");
                }
                return;
            }
            if (Owner == null) return;
            FollowOwner();
            ApplyAura();
        }

        private void FollowOwner()
        {
            Vector3 targetPos = Owner.transform.position - Owner.transform.forward * followDistance;
            targetPos.y = Owner.transform.position.y + hoverHeight;
            Vector3 toTarget = targetPos - transform.position;
            float distance = toTarget.magnitude;

            if (distance > teleportDistance)
            {
                TeleportTo(targetPos);
                return;
            }
            if (distance < 0.2f) return;

            Vector3 step = toTarget.normalized * moveSpeed * Time.deltaTime;
            if (_controller != null && _controller.enabled)
            {
                _verticalVelocity = Mathf.Lerp(_verticalVelocity, 0f, Time.deltaTime * 4f);
                step.y += _verticalVelocity * Time.deltaTime;
                _controller.Move(step);
            }
            else
            {
                transform.position += step;
            }

            Vector3 look = Owner.transform.position - transform.position;
            look.y = 0f;
            if (look.sqrMagnitude > 0.01f)
                transform.rotation = Quaternion.Slerp(transform.rotation, Quaternion.LookRotation(look), 8f * Time.deltaTime);
        }

        private void TeleportTo(Vector3 pos)
        {
            if (_controller != null)
            {
                _controller.enabled = false;
                transform.position = pos;
                _controller.enabled = true;
            }
            else
            {
                transform.position = pos;
            }
        }

        private void ApplyAura()
        {
            if (_ownerStats == null || !_ownerStats.IsAlive) return;
            float distance = Vector3.Distance(transform.position, Owner.transform.position);
            if (distance > auraRadius) return;

            _ownerStats.RestoreMana(manaAuraPerSecond * Time.deltaTime);

            float hpRatio = _ownerStats.maxHealth <= 0f ? 1f : _ownerStats.Health / _ownerStats.maxHealth;
            if (hpRatio < healBelowRatio)
                _ownerStats.Heal(healPerSecond * Time.deltaTime);
        }

        /// <summary>Echo ostrzega przed trzesieniem (wywolywane przez SeismicSystem / GameManager).</summary>
        public void WarnAboutEarthquake(RegionId region, float magnitude)
        {
            Say("Uwaga! NEON wykrywa wstrząsy w regionie " + region + ", magnituda " + magnitude.ToString("0.0") + ".");
        }

        public void Say(string message)
        {
            if (OnEchoMessage != null) OnEchoMessage.Invoke(message);
            Debug.Log("[Echo] " + message);
        }
    }
}
