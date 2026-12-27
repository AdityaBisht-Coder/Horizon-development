using System;
using System.Collections.Generic;

namespace Horizon.Core
{
    public delegate GameBehaviour ComponentQueryDelegate(ulong entityId, Type componentType);
    public delegate GameBehaviour[] ComponentsQueryDelegate(ulong entityId, Type componentType);
    public delegate bool RaycastQueryDelegate(Vec3 origin, Vec3 direction, float maxDist, ulong ignoreId, uint layerMask, out HitResult hit);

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
}
