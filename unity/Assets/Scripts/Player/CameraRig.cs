// Last Neon - CameraRig.cs
// 3 kamery jednym przyciskiem C: FPP / TPP / Izometryczna (ortho).
// Klasyczny Input. Kamera podaza za celem (gracz), obrot mysza w FPP/TPP.
using System;
using UnityEngine;
using LastNeon.Core;

namespace LastNeon.Player
{
    public class CameraRig : MonoBehaviour
    {
        [Header("Cel i kamera")]
        public Transform target;          // gracz
        public Camera mainCamera;         // jesli pusta: Camera.main

        [Header("FPP / TPP")]
        public float mouseSensitivity = 2.5f;
        public float thirdPersonDistance = 6f;
        public float thirdPersonHeight = 2.2f;
        public float firstPersonEyeHeight = 1.7f;
        public float minPitch = -60f;
        public float maxPitch = 70f;

        [Header("Izometryczna")]
        public float isoDistance = 28f;
        public float isoAngleDegrees = 45f;   // kat patrzenia w dol
        public float isoOrthoSize = 14f;
        public float isoYawDegrees = 45f;

        public CameraMode Mode { get; private set; }
        public float Yaw { get; private set; }
        public float Pitch { get; private set; }

        public event Action<CameraMode> OnModeChanged;

        private float _perspectiveFov = 60f;

        private void Awake()
        {
            Mode = CameraMode.ThirdPerson;
            if (mainCamera == null) mainCamera = Camera.main;
            if (mainCamera != null) _perspectiveFov = mainCamera.fieldOfView;
            if (target == null) target = transform;
        }

        private void LateUpdate()
        {
            if (Input.GetKeyDown(KeyCode.C)) CycleMode();

            if (Mode != CameraMode.Isometric)
            {
                Yaw += Input.GetAxis("Mouse X") * mouseSensitivity;
                Pitch -= Input.GetAxis("Mouse Y") * mouseSensitivity;
                Pitch = Mathf.Clamp(Pitch, minPitch, maxPitch);
            }

            ApplyCamera();
        }

        public void CycleMode()
        {
            CameraMode next;
            switch (Mode)
            {
                case CameraMode.FirstPerson: next = CameraMode.ThirdPerson; break;
                case CameraMode.ThirdPerson: next = CameraMode.Isometric; break;
                default: next = CameraMode.FirstPerson; break;
            }
            SetMode(next);
        }

        public void SetMode(CameraMode mode)
        {
            Mode = mode;
            if (mainCamera != null)
            {
                mainCamera.orthographic = (mode == CameraMode.Isometric);
                if (mode == CameraMode.Isometric) mainCamera.orthographicSize = isoOrthoSize;
                else mainCamera.fieldOfView = _perspectiveFov;
            }
            // W FPP ukrywamy model gracza przed kamera (warstwa / renderer na dzieciach "Body").
            SetBodyVisible(mode != CameraMode.FirstPerson);
            if (OnModeChanged != null) OnModeChanged.Invoke(mode);
        }

        private void SetBodyVisible(bool visible)
        {
            if (target == null) return;
            Transform body = target.Find("Body");
            if (body == null) return;
            Renderer[] renderers = body.GetComponentsInChildren<Renderer>(true);
            for (int i = 0; i < renderers.Length; i++) renderers[i].enabled = visible;
        }

        private void ApplyCamera()
        {
            if (mainCamera == null || target == null) return;
            Transform cam = mainCamera.transform;

            switch (Mode)
            {
                case CameraMode.FirstPerson:
                {
                    Vector3 eye = target.position + Vector3.up * firstPersonEyeHeight;
                    cam.position = eye;
                    cam.rotation = Quaternion.Euler(Pitch, Yaw, 0f);
                    target.rotation = Quaternion.Euler(0f, Yaw, 0f);
                    break;
                }
                case CameraMode.ThirdPerson:
                {
                    Quaternion rot = Quaternion.Euler(Pitch, Yaw, 0f);
                    Vector3 focus = target.position + Vector3.up * thirdPersonHeight;
                    Vector3 desired = focus - rot * Vector3.forward * thirdPersonDistance;
                    cam.position = desired;
                    cam.LookAt(focus);
                    break;
                }
                case CameraMode.Isometric:
                {
                    Quaternion rot = Quaternion.Euler(isoAngleDegrees, isoYawDegrees, 0f);
                    Vector3 focus = target.position;
                    cam.position = focus - rot * Vector3.forward * isoDistance;
                    cam.rotation = rot;
                    break;
                }
            }
        }

        /// <summary>Kierunek ruchu wzgledem kamery (dla PlayerController).</summary>
        public Vector3 GetMoveForward()
        {
            if (Mode == CameraMode.Isometric)
            {
                Vector3 f = Quaternion.Euler(0f, isoYawDegrees, 0f) * Vector3.forward;
                return f.normalized;
            }
            Vector3 forward = Quaternion.Euler(0f, Yaw, 0f) * Vector3.forward;
            return forward.normalized;
        }

        public Vector3 GetMoveRight()
        {
            Vector3 right = Vector3.Cross(Vector3.up, GetMoveForward());
            return right.normalized;
        }
    }
}
