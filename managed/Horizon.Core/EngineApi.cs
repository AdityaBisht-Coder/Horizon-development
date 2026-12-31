using System;
using System.Collections.Generic;

namespace Horizon.Core
{
    public delegate GameBehaviour ComponentQueryDelegate(ulong entityId, Type componentType);
    public delegate GameBehaviour[] ComponentsQueryDelegate(ulong entityId, Type componentType);
    public delegate bool RaycastQueryDelegate(Vec3 origin, Vec3 direction, float maxDist, ulong ignoreId, uint layerMask, out HitResult hit);
    public delegate bool VehicleTelemetryQueryDelegate(ulong entityId, out VehicleTelemetryData telemetry);

    public struct WheelTelemetryData
    {
        public float Compression;
        public float SuspensionLength;
        public float SuspensionForce;
        public float NormalLoad;
        public float SteerAngleDeg;
        public float AngularVelocity;
        public float SpinAngleDeg;
        public float SlipRatio;
        public float SlipAngleDeg;
        public float LongForce;
        public float LatForce;
        public bool Grounded;
        public bool IsLocked;
        public bool AbsActive;
        public Vec3 WorldHubPosition;
        public Vec3 ContactPoint;
        public Vec3 ContactNormal;
    }

    public struct VehicleTelemetryData
    {
        public Vec3 Position;
        public Vec3 EulerDeg;
        public Vec3 LinearVelocity;
        public Vec3 AngularVelocity;
        public float SpeedMs;
        public float ForwardSpeedMs;
        public float SpeedKmh;
        public float EngineRpm;
        public int CurrentGear;
        public float Throttle;
        public float Brake;
        public float SteerAngleDeg;
        public float FixedTimeStep;
        public float SimulationTime;
        public float LastStepCpuMs;
        public int GroundedWheelCount;
        public bool Handbrake;
        public bool CollisionOccurred;
        public bool AutoTransmission;
        public WheelTelemetryData WheelFL;
        public WheelTelemetryData WheelFR;
        public WheelTelemetryData WheelRL;
        public WheelTelemetryData WheelRR;
    }

    public struct HitResult
    {
        public Entity Entity;
        public float Distance;
        public Vec3 Point;
    }

    public enum AudioChannel
    {
        SFX = 0,
        Music = 1,
        UI = 2
    }

    // Public internal bridge populated by Horizon.Runtime.
    // Keeps unsafe function pointers completely encapsulated away from user scripts.
    public sealed class EngineBridge
    {
        public static EngineBridge Current { get; set; }

        public Action<string> LogInfo;
        public Action<string> LogWarning;
        public Action<string> LogError;

        public Func<ulong, bool> EntityExists;
        public Func<string, ulong> FindEntityByName;
        public Func<string, ulong> FindEntityByTag;
        public Func<string, ulong[]> FindEntitiesByTag;
        public Func<string, ulong> CreateEntity;
        public Func<ulong, bool> DestroyEntity;
        public Func<int> GetEntityCount;

        public Func<ulong, string> GetEntityName;
        public Action<ulong, string> SetEntityName;
        public Func<ulong, string> GetEntityTag;
        public Action<ulong, string> SetEntityTag;
        public Func<ulong, bool> GetEntityVisible;
        public Action<ulong, bool> SetEntityVisible;

        public Func<ulong, Vec3> GetPosition;
        public Action<ulong, Vec3> SetPosition;
        public Func<ulong, Vec3> GetRotation;
        public Action<ulong, Vec3> SetRotation;
        public Func<ulong, Vec3> GetScale;
        public Action<ulong, Vec3> SetScale;

        public Func<ulong, Vec3> GetMaterialColor;
        public Action<ulong, Vec3> SetMaterialColor;

        public Func<ulong, Vec3> GetVelocity;
        public Action<ulong, Vec3> SetVelocity;
        public Func<ulong, bool> IsGrounded;

        public Func<int, bool> GetKey;
        public Func<int, bool> GetKeyDown;
        public Func<int, bool> GetKeyUp;

        public Func<float> GetDeltaTime;
        public Func<float> GetFixedDeltaTime;
        public Func<float> GetElapsedTime;
        public Func<int> GetFrameCount;

        public Func<string, float, bool> PlayAudio;
        public Func<string, float, int, bool> PlayAudioChannel;

        public Func<ulong, float> GetMaterialMetallic;
        public Action<ulong, float> SetMaterialMetallic;
        public Func<ulong, float> GetMaterialRoughness;
        public Action<ulong, float> SetMaterialRoughness;

        public RaycastQueryDelegate Raycast;

        // Camera API (ABI v3)
        public Func<Vec3> GetCameraPosition;
        public Action<Vec3> SetCameraPosition;
        public Func<Vec3> GetCameraRotation;
        public Action<Vec3> SetCameraRotation;
        public Action<Vec3> CameraLookAt;
        public Func<float> GetCameraFov;
        public Action<float> SetCameraFov;
        public Func<Vec3> GetCameraForward;
        public Func<Vec3> GetCameraRight;
        public Func<int> GetCameraProjectionMode;
        public Action<int> SetCameraProjectionMode;
        public Func<float> GetCameraOrthoSize;
        public Action<float> SetCameraOrthoSize;

        // Extended Input API (ABI v3)
        public Func<int, bool> GetMouseButton;
        public Func<Vec3> GetMousePosition;
        public Func<Vec3> GetMouseDelta;
        public Func<float> GetMouseScroll;
        public Func<string, float> GetAxis;

        // Extended Transform & Hierarchy API (ABI v3)
        public Func<ulong, Vec3> GetWorldPosition;
        public Func<ulong, ulong> GetParent;
        public Func<ulong, ulong, bool> SetParent;
        public Func<ulong, string, ulong> FindChildByName;

        // Vehicle Physics API (ABI v4)
        public Func<ulong, string, bool> VehicleCreate;
        public Func<ulong, bool> VehicleDestroy;
        public Func<ulong, float, float, float, bool, bool> VehicleSetInputs;
        public Func<ulong, Vec3, Vec3, bool> VehicleReset;
        public VehicleTelemetryQueryDelegate VehicleGetTelemetry;
        public Func<ulong, bool, bool> VehicleSetAutoTransmission;
        public Func<ulong, int, bool> VehicleSetGear;
        public Func<ulong, bool> VehicleSyncToTransform;
        public Func<ulong, float, bool> VehicleStep;

        public ComponentQueryDelegate GetComponent;
        public ComponentsQueryDelegate GetComponents;
    }

    public sealed class Transform
    {
        private readonly ulong entityId;

        internal Transform(ulong id) { entityId = id; }

        public Vec3 Position
        {
            get => EngineBridge.Current?.GetPosition?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetPosition?.Invoke(entityId, value);
        }

        public Vec3 Rotation
        {
            get => EngineBridge.Current?.GetRotation?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetRotation?.Invoke(entityId, value);
        }

        public Vec3 Scale
        {
            get => EngineBridge.Current?.GetScale?.Invoke(entityId) ?? Vec3.One;
            set => EngineBridge.Current?.SetScale?.Invoke(entityId, value);
        }

        public void Translate(Vec3 delta)
        {
            Position = Position + delta;
        }

        public void Rotate(Vec3 eulerDelta)
        {
            Rotation = Rotation + eulerDelta;
        }

        public Vec3 WorldPosition => EngineBridge.Current?.GetWorldPosition?.Invoke(entityId) ?? Position;
    }

    public sealed class Material
    {
        private readonly ulong entityId;
        internal Material(ulong id) { entityId = id; }

        public Vec3 Color
        {
            get => EngineBridge.Current?.GetMaterialColor?.Invoke(entityId) ?? Vec3.One;
            set => EngineBridge.Current?.SetMaterialColor?.Invoke(entityId, value);
        }

        public float Metallic
        {
            get => EngineBridge.Current?.GetMaterialMetallic?.Invoke(entityId) ?? 0f;
            set => EngineBridge.Current?.SetMaterialMetallic?.Invoke(entityId, value);
        }

        public float Roughness
        {
            get => EngineBridge.Current?.GetMaterialRoughness?.Invoke(entityId) ?? 0.5f;
            set => EngineBridge.Current?.SetMaterialRoughness?.Invoke(entityId, value);
        }
    }

    public sealed class PhysicsBody
    {
        private readonly ulong entityId;
        internal PhysicsBody(ulong id) { entityId = id; }

        public Vec3 Velocity
        {
            get => EngineBridge.Current?.GetVelocity?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetVelocity?.Invoke(entityId, value);
        }

        public bool IsGrounded => EngineBridge.Current?.IsGrounded?.Invoke(entityId) ?? false;
    }

    public readonly struct Entity : IEquatable<Entity>
    {
        public ulong Id { get; }

        public Entity(ulong id) { Id = id; }

        public static Entity Invalid => new Entity(0);

        public bool IsValid => Id != 0 && (EngineBridge.Current?.EntityExists?.Invoke(Id) ?? false);

        public string Name
        {
            get => EngineBridge.Current?.GetEntityName?.Invoke(Id) ?? string.Empty;
            set => EngineBridge.Current?.SetEntityName?.Invoke(Id, value ?? string.Empty);
        }

        public string Tag
        {
            get => EngineBridge.Current?.GetEntityTag?.Invoke(Id) ?? string.Empty;
            set => EngineBridge.Current?.SetEntityTag?.Invoke(Id, value ?? string.Empty);
        }

        public bool IsVisible
        {
            get => EngineBridge.Current?.GetEntityVisible?.Invoke(Id) ?? false;
            set => EngineBridge.Current?.SetEntityVisible?.Invoke(Id, value);
        }

        public Transform Transform => new Transform(Id);
        public Material Material => new Material(Id);
        public PhysicsBody Physics => new PhysicsBody(Id);

        public Entity Parent
        {
            get => new Entity(EngineBridge.Current?.GetParent?.Invoke(Id) ?? 0);
            set => EngineBridge.Current?.SetParent?.Invoke(Id, value.Id);
        }

        public Entity FindChildByName(string childName)
        {
            ulong cid = EngineBridge.Current?.FindChildByName?.Invoke(Id, childName ?? string.Empty) ?? 0;
            return new Entity(cid);
        }

        public T GetComponent<T>() where T : GameBehaviour
        {
            return EngineBridge.Current?.GetComponent?.Invoke(Id, typeof(T)) as T;
        }

        public T[] GetComponents<T>() where T : GameBehaviour
        {
            var raw = EngineBridge.Current?.GetComponents?.Invoke(Id, typeof(T));
            if (raw == null || raw.Length == 0)
            {
                return Array.Empty<T>();
            }
            var result = new List<T>(raw.Length);
            for (int i = 0; i < raw.Length; i++)
            {
                if (raw[i] is T typed) result.Add(typed);
            }
            return result.ToArray();
        }

        public bool Destroy() => EngineBridge.Current?.DestroyEntity?.Invoke(Id) ?? false;

        public bool Equals(Entity other) => Id == other.Id;
        public override bool Equals(object obj) => obj is Entity e && Equals(e);
        public override int GetHashCode() => Id.GetHashCode();
        public static bool operator ==(Entity a, Entity b) => a.Id == b.Id;
        public static bool operator !=(Entity a, Entity b) => a.Id != b.Id;
        public override string ToString() => $"Entity({Id}: {Name})";
    }

    public abstract class GameBehaviour
    {
        public Entity Entity { get; internal set; }
        public Transform Transform => Entity.Transform;
        public string Name => Entity.Name;
        public string Tag => Entity.Tag;

        public void AttachEntity(ulong entityId)
        {
            Entity = new Entity(entityId);
        }

        public T GetComponent<T>() where T : GameBehaviour => Entity.GetComponent<T>();
        public T[] GetComponents<T>() where T : GameBehaviour => Entity.GetComponents<T>();

        public virtual void Awake() { }
        public virtual void Start() { }
        public virtual void Update(float deltaTime) { }
        public virtual void FixedUpdate(float fixedDeltaTime) { }
        public virtual void OnCollisionEnter(Entity other) { }
        public virtual void OnTriggerEnter(Entity other) { }
        public virtual void OnDestroy() { }
    }

    public static class Input
    {
        public static bool GetKey(KeyCode key) => EngineBridge.Current?.GetKey?.Invoke((int)key) ?? false;
        public static bool GetKeyDown(KeyCode key) => EngineBridge.Current?.GetKeyDown?.Invoke((int)key) ?? false;
        public static bool GetKeyUp(KeyCode key) => EngineBridge.Current?.GetKeyUp?.Invoke((int)key) ?? false;
        public static bool GetMouseButton(int button) => EngineBridge.Current?.GetMouseButton?.Invoke(button) ?? false;
        public static Vec3 MousePosition => EngineBridge.Current?.GetMousePosition?.Invoke() ?? Vec3.Zero;
        public static Vec3 MouseDelta => EngineBridge.Current?.GetMouseDelta?.Invoke() ?? Vec3.Zero;
        public static float MouseScroll => EngineBridge.Current?.GetMouseScroll?.Invoke() ?? 0f;
        public static float GetAxis(string axisName) => EngineBridge.Current?.GetAxis?.Invoke(axisName ?? string.Empty) ?? 0f;
    }

    public enum CameraProjectionMode
    {
        Perspective = 0,
        Orthographic = 1
    }

    public static class Camera
    {
        public static Vec3 Position
        {
            get => EngineBridge.Current?.GetCameraPosition?.Invoke() ?? Vec3.Zero;
            set => EngineBridge.Current?.SetCameraPosition?.Invoke(value);
        }

        // (pitch, yaw, 0) in degrees.
        public static Vec3 Rotation
        {
            get => EngineBridge.Current?.GetCameraRotation?.Invoke() ?? Vec3.Zero;
            set => EngineBridge.Current?.SetCameraRotation?.Invoke(value);
        }

        public static float FieldOfView
        {
            get => EngineBridge.Current?.GetCameraFov?.Invoke() ?? 45f;
            set => EngineBridge.Current?.SetCameraFov?.Invoke(value);
        }

        public static Vec3 Forward => EngineBridge.Current?.GetCameraForward?.Invoke() ?? new Vec3(0f, 0f, -1f);
        public static Vec3 Right => EngineBridge.Current?.GetCameraRight?.Invoke() ?? new Vec3(1f, 0f, 0f);

        public static CameraProjectionMode ProjectionMode
        {
            get => (CameraProjectionMode)(EngineBridge.Current?.GetCameraProjectionMode?.Invoke() ?? 0);
            set => EngineBridge.Current?.SetCameraProjectionMode?.Invoke((int)value);
        }

        public static float OrthoSize
        {
            get => EngineBridge.Current?.GetCameraOrthoSize?.Invoke() ?? 10f;
            set => EngineBridge.Current?.SetCameraOrthoSize?.Invoke(value);
        }

        public static void LookAt(Vec3 target) => EngineBridge.Current?.CameraLookAt?.Invoke(target);

        public static void FollowTarget(Vec3 targetPos, Vec3 desiredWorldOffset, float lookHeight, float smoothFactor, float deltaTime)
        {
            float t = 1f - (float)Math.Exp(-Math.Max(0.01f, smoothFactor) * Math.Max(0f, deltaTime));
            Vec3 cur = Position;
            Vec3 desired = targetPos + desiredWorldOffset;
            Position = new Vec3(
                cur.X + (desired.X - cur.X) * t,
                cur.Y + (desired.Y - cur.Y) * t,
                cur.Z + (desired.Z - cur.Z) * t
            );
            LookAt(new Vec3(targetPos.X, targetPos.Y + lookHeight, targetPos.Z));
        }
    }

    public static class ProceduralAnim
    {
        public static float Lerp(float a, float b, float t) => a + (b - a) * Math.Clamp(t, 0f, 1f);

        public static float MoveTowards(float current, float target, float maxDelta)
        {
            float diff = target - current;
            if (Math.Abs(diff) <= maxDelta) return target;
            return current + (diff >= 0f ? maxDelta : -maxDelta);
        }

        public static float LerpAngle(float aDeg, float bDeg, float t)
        {
            float delta = ((bDeg - aDeg + 540f) % 360f) - 180f;
            return aDeg + delta * Math.Clamp(t, 0f, 1f);
        }

        public static void SpinLocal(Entity entity, Vec3 degreesPerSec, float deltaTime)
        {
            if (!entity.IsValid) return;
            entity.Transform.Rotate(degreesPerSec * deltaTime);
        }
    }

    public static class Time
    {
        public static float DeltaTime => EngineBridge.Current?.GetDeltaTime?.Invoke() ?? 0f;
        public static float FixedDeltaTime => EngineBridge.Current?.GetFixedDeltaTime?.Invoke() ?? (1f / 60f);
        public static float ElapsedTime => EngineBridge.Current?.GetElapsedTime?.Invoke() ?? 0f;
        public static int FrameCount => EngineBridge.Current?.GetFrameCount?.Invoke() ?? 0;
    }

    public static class Debug
    {
        public static void Log(object message) => EngineBridge.Current?.LogInfo?.Invoke(message?.ToString() ?? "null");
        public static void LogWarning(object message) => EngineBridge.Current?.LogWarning?.Invoke(message?.ToString() ?? "null");
        public static void LogError(object message) => EngineBridge.Current?.LogError?.Invoke(message?.ToString() ?? "null");
    }

    public static class Audio
    {
        public static bool Play(string clipName, float volume = 1.0f) =>
            EngineBridge.Current?.PlayAudio?.Invoke(clipName ?? string.Empty, volume) ?? false;

        public static bool Play(string clipName, float volume, AudioChannel channel) =>
            EngineBridge.Current?.PlayAudioChannel?.Invoke(clipName ?? string.Empty, volume, (int)channel) ?? false;
    }

    public static class Physics
    {
        public static bool Raycast(
            Vec3 origin,
            Vec3 direction,
            out HitResult hit,
            float maxDistance = 500f,
            ulong ignoreEntityId = 0,
            uint layerMask = 0xFFFFFFFFu
        )
        {
            hit = default;
            if (EngineBridge.Current?.Raycast == null) return false;
            return EngineBridge.Current.Raycast(origin, direction, maxDistance, ignoreEntityId, layerMask, out hit);
        }
    }

    public static class Scene
    {
        public static int EntityCount => EngineBridge.Current?.GetEntityCount?.Invoke() ?? 0;

        public static Entity FindByName(string name)
        {
            ulong id = EngineBridge.Current?.FindEntityByName?.Invoke(name ?? string.Empty) ?? 0;
            return new Entity(id);
        }

        public static Entity FindByTag(string tag)
        {
            ulong id = EngineBridge.Current?.FindEntityByTag?.Invoke(tag ?? string.Empty) ?? 0;
            return new Entity(id);
        }

        public static Entity[] FindAllByTag(string tag)
        {
            ulong[] ids = EngineBridge.Current?.FindEntitiesByTag?.Invoke(tag ?? string.Empty);
            if (ids == null || ids.Length == 0) return Array.Empty<Entity>();
            var entities = new Entity[ids.Length];
            for (int i = 0; i < ids.Length; i++) entities[i] = new Entity(ids[i]);
            return entities;
        }

        public static Entity CreateObject(string name)
        {
            ulong id = EngineBridge.Current?.CreateEntity?.Invoke(name ?? "Object") ?? 0;
            return new Entity(id);
        }

        public static bool DestroyObject(Entity entity) => entity.Destroy();
    }

    /// <summary>
    /// High-level safe C# wrapper around Horizon Engine's 120 Hz VehiclePhysics module (ABI v4).
    /// </summary>
    public static class Vehicle
    {
        public static bool Create(Entity entity, string configPath = "") =>
            entity.IsValid && (EngineBridge.Current?.VehicleCreate?.Invoke(entity.Id, configPath ?? string.Empty) ?? false);

        public static bool Destroy(Entity entity) =>
            entity.IsValid && (EngineBridge.Current?.VehicleDestroy?.Invoke(entity.Id) ?? false);

        public static bool SetInputs(Entity entity, float throttle, float brake, float steer, bool handbrake) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetInputs?.Invoke(entity.Id, throttle, brake, steer, handbrake) ?? false);

        public static bool Reset(Entity entity, Vec3 worldPosition, Vec3 eulerDeg) =>
            entity.IsValid && (EngineBridge.Current?.VehicleReset?.Invoke(entity.Id, worldPosition, eulerDeg) ?? false);

        public static bool GetTelemetry(Entity entity, out VehicleTelemetryData telemetry)
        {
            telemetry = default;
            if (!entity.IsValid || EngineBridge.Current?.VehicleGetTelemetry == null) return false;
            return EngineBridge.Current.VehicleGetTelemetry(entity.Id, out telemetry);
        }

        public static bool SetAutomaticTransmission(Entity entity, bool automatic) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetAutoTransmission?.Invoke(entity.Id, automatic) ?? false);

        public static bool SetGear(Entity entity, int gearIndex) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetGear?.Invoke(entity.Id, gearIndex) ?? false);

        public static bool SyncToTransform(Entity entity) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSyncToTransform?.Invoke(entity.Id) ?? false);

        public static bool Step(Entity entity, float deltaTime) =>
            entity.IsValid && (EngineBridge.Current?.VehicleStep?.Invoke(entity.Id, deltaTime) ?? false);
    }
}
