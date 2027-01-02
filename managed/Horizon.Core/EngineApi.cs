using System;
using System.Collections.Generic;

namespace Horizon.Core
{
    /// <summary>Delegate invoked by <see cref="EngineBridge"/> to retrieve the first attached script component of a type.</summary>
    /// <param name="entityId">Stable native entity identifier.</param>
    /// <param name="componentType">Managed <see cref="GameBehaviour"/> subclass type.</param>
    /// <returns>The matching component instance, or <c>null</c> if none is attached.</returns>
    public delegate GameBehaviour ComponentQueryDelegate(ulong entityId, Type componentType);

    /// <summary>Delegate invoked by <see cref="EngineBridge"/> to retrieve all attached script components of a type.</summary>
    /// <param name="entityId">Stable native entity identifier.</param>
    /// <param name="componentType">Managed <see cref="GameBehaviour"/> subclass type.</param>
    /// <returns>Array of matching component instances.</returns>
    public delegate GameBehaviour[] ComponentsQueryDelegate(ulong entityId, Type componentType);

    /// <summary>Delegate invoked by <see cref="EngineBridge"/> to perform a native physics raycast.</summary>
    /// <param name="origin">World-space ray origin.</param>
    /// <param name="direction">Ray direction vector.</param>
    /// <param name="maxDist">Maximum ray distance.</param>
    /// <param name="ignoreId">Entity ID to exclude from hits (<c>0</c> for none).</param>
    /// <param name="layerMask">32-bit collision layer filter mask.</param>
    /// <param name="hit">Populated with hit details when returning <c>true</c>.</param>
    /// <returns><c>true</c> if the ray intersected a collider within <paramref name="maxDist"/>.</returns>
    public delegate bool RaycastQueryDelegate(Vec3 origin, Vec3 direction, float maxDist, ulong ignoreId, uint layerMask, out HitResult hit);

    /// <summary>Delegate invoked by <see cref="EngineBridge"/> to query vehicle telemetry (C-ABI v4).</summary>
    /// <param name="entityId">Stable native entity identifier of the vehicle.</param>
    /// <param name="telemetry">Populated with current chassis and wheel telemetry when returning <c>true</c>.</param>
    /// <returns><c>true</c> if the entity has an active vehicle instance.</returns>
    public delegate bool VehicleTelemetryQueryDelegate(ulong entityId, out VehicleTelemetryData telemetry);

    /// <summary>
    /// Per-wheel telemetry snapshot reported by either the built-in vehicle physics or Jolt Physics backend (C-ABI v4).
    /// </summary>
    public struct WheelTelemetryData
    {
        /// <summary>Normalized or linear suspension compression value.</summary>
        public float Compression;
        /// <summary>Current suspension length in meters.</summary>
        public float SuspensionLength;
        /// <summary>Applied suspension spring/damper force in newtons.</summary>
        public float SuspensionForce;
        /// <summary>Normal tire load in newtons.</summary>
        public float NormalLoad;
        /// <summary>Wheel steering angle in degrees.</summary>
        public float SteerAngleDeg;
        /// <summary>Wheel angular velocity in radians per second.</summary>
        public float AngularVelocity;
        /// <summary>Cumulative wheel spin angle in degrees.</summary>
        public float SpinAngleDeg;
        /// <summary>Longitudinal tire slip ratio.</summary>
        public float SlipRatio;
        /// <summary>Lateral tire slip angle in degrees.</summary>
        public float SlipAngleDeg;
        /// <summary>Longitudinal tire force in newtons.</summary>
        public float LongForce;
        /// <summary>Lateral tire force in newtons.</summary>
        public float LatForce;
        /// <summary><c>true</c> when the wheel is in contact with ground.</summary>
        public bool Grounded;
        /// <summary><c>true</c> when the wheel is locked under braking.</summary>
        public bool IsLocked;
        /// <summary><c>true</c> when anti-lock braking is actively modulating the wheel.</summary>
        public bool AbsActive;
        /// <summary>World-space position of the wheel hub.</summary>
        public Vec3 WorldHubPosition;
        /// <summary>World-space ground contact point.</summary>
        public Vec3 ContactPoint;
        /// <summary>World-space ground contact normal.</summary>
        public Vec3 ContactNormal;
    }

    /// <summary>
    /// Full chassis and four-wheel telemetry snapshot reported by <see cref="Vehicle.GetTelemetry"/> (C-ABI v4).
    /// Contains no physics-backend-specific types so C# scripts work identically on <c>horizon</c> and <c>jolt</c>.
    /// </summary>
    public struct VehicleTelemetryData
    {
        /// <summary>World-space chassis position.</summary>
        public Vec3 Position;
        /// <summary>Chassis Euler rotation in degrees.</summary>
        public Vec3 EulerDeg;
        /// <summary>World-space linear velocity in m/s.</summary>
        public Vec3 LinearVelocity;
        /// <summary>World-space angular velocity in rad/s.</summary>
        public Vec3 AngularVelocity;
        /// <summary>Total chassis speed magnitude in m/s.</summary>
        public float SpeedMs;
        /// <summary>Signed forward speed in m/s.</summary>
        public float ForwardSpeedMs;
        /// <summary>Chassis speed in km/h.</summary>
        public float SpeedKmh;
        /// <summary>Engine speed in revolutions per minute (RPM).</summary>
        public float EngineRpm;
        /// <summary>Active gear index reported by the vehicle drivetrain.</summary>
        public int CurrentGear;
        /// <summary>Applied throttle input (<c>0..1</c>).</summary>
        public float Throttle;
        /// <summary>Applied brake input (<c>0..1</c>).</summary>
        public float Brake;
        /// <summary>Effective steering angle in degrees.</summary>
        public float SteerAngleDeg;
        /// <summary>Physics fixed timestep in seconds.</summary>
        public float FixedTimeStep;
        /// <summary>Accumulated vehicle simulation time in seconds.</summary>
        public float SimulationTime;
        /// <summary>CPU duration of the last vehicle simulation step in milliseconds.</summary>
        public float LastStepCpuMs;
        /// <summary>Number of wheels currently touching ground (<c>0..4</c>).</summary>
        public int GroundedWheelCount;
        /// <summary><c>true</c> when the handbrake is engaged.</summary>
        public bool Handbrake;
        /// <summary><c>true</c> when a chassis collision occurred during the step.</summary>
        public bool CollisionOccurred;
        /// <summary><c>true</c> when automatic transmission shifting is active.</summary>
        public bool AutoTransmission;
        /// <summary>Front-left wheel telemetry.</summary>
        public WheelTelemetryData WheelFL;
        /// <summary>Front-right wheel telemetry.</summary>
        public WheelTelemetryData WheelFR;
        /// <summary>Rear-left wheel telemetry.</summary>
        public WheelTelemetryData WheelRL;
        /// <summary>Rear-right wheel telemetry.</summary>
        public WheelTelemetryData WheelRR;
    }

    /// <summary>
    /// Result returned by <see cref="Physics.Raycast"/> when a ray intersects a collider.
    /// </summary>
    public struct HitResult
    {
        /// <summary>The entity whose collider was hit.</summary>
        public Entity Entity;
        /// <summary>Distance along the ray from its origin to the hit point.</summary>
        public float Distance;
        /// <summary>World-space intersection point.</summary>
        public Vec3 Point;
    }

    /// <summary>
    /// Audio mixer channel categories layered under master volume.
    /// </summary>
    public enum AudioChannel
    {
        /// <summary>Sound effects channel.</summary>
        SFX = 0,
        /// <summary>Background music channel.</summary>
        Music = 1,
        /// <summary>User interface feedback channel.</summary>
        UI = 2
    }

    /// <summary>
    /// Internal runtime bridge populated by <c>Horizon.Runtime.dll</c> to bind safe managed calls
    /// to native C++20 C-ABI v4 function pointers without exposing <c>unsafe</c> code to game scripts.
    /// </summary>
    public sealed class EngineBridge
    {
        /// <summary>Gets or sets the active bridge instance for the current process.</summary>
        public static EngineBridge Current { get; set; }

        /// <summary>Logs an informational message to the native logger.</summary>
        public Action<string> LogInfo;
        /// <summary>Logs a warning message to the native logger.</summary>
        public Action<string> LogWarning;
        /// <summary>Logs an error message to the native logger.</summary>
        public Action<string> LogError;

        /// <summary>Checks whether a native entity ID is still alive.</summary>
        public Func<ulong, bool> EntityExists;
        /// <summary>Finds an entity ID by exact name.</summary>
        public Func<string, ulong> FindEntityByName;
        /// <summary>Finds the first entity ID with the given tag.</summary>
        public Func<string, ulong> FindEntityByTag;
        /// <summary>Finds all entity IDs with the given tag.</summary>
        public Func<string, ulong[]> FindEntitiesByTag;
        /// <summary>Creates a new entity with the given name and returns its ID.</summary>
        public Func<string, ulong> CreateEntity;
        /// <summary>Destroys the entity with the specified ID.</summary>
        public Func<ulong, bool> DestroyEntity;
        /// <summary>Gets the total active entity count in the scene.</summary>
        public Func<int> GetEntityCount;

        /// <summary>Gets an entity's name.</summary>
        public Func<ulong, string> GetEntityName;
        /// <summary>Sets an entity's name.</summary>
        public Action<ulong, string> SetEntityName;
        /// <summary>Gets an entity's tag.</summary>
        public Func<ulong, string> GetEntityTag;
        /// <summary>Sets an entity's tag.</summary>
        public Action<ulong, string> SetEntityTag;
        /// <summary>Gets whether an entity is visible.</summary>
        public Func<ulong, bool> GetEntityVisible;
        /// <summary>Sets whether an entity is visible.</summary>
        public Action<ulong, bool> SetEntityVisible;

        /// <summary>Gets an entity's local position.</summary>
        public Func<ulong, Vec3> GetPosition;
        /// <summary>Sets an entity's local position.</summary>
        public Action<ulong, Vec3> SetPosition;
        /// <summary>Gets an entity's local Euler rotation in degrees.</summary>
        public Func<ulong, Vec3> GetRotation;
        /// <summary>Sets an entity's local Euler rotation in degrees.</summary>
        public Action<ulong, Vec3> SetRotation;
        /// <summary>Gets an entity's local scale.</summary>
        public Func<ulong, Vec3> GetScale;
        /// <summary>Sets an entity's local scale.</summary>
        public Action<ulong, Vec3> SetScale;

        /// <summary>Gets an entity material's base RGB color.</summary>
        public Func<ulong, Vec3> GetMaterialColor;
        /// <summary>Sets an entity material's base RGB color.</summary>
        public Action<ulong, Vec3> SetMaterialColor;

        /// <summary>Gets an entity physics body's linear velocity.</summary>
        public Func<ulong, Vec3> GetVelocity;
        /// <summary>Sets an entity physics body's linear velocity.</summary>
        public Action<ulong, Vec3> SetVelocity;
        /// <summary>Gets whether an entity physics body is grounded.</summary>
        public Func<ulong, bool> IsGrounded;

        /// <summary>Returns whether a key is currently held.</summary>
        public Func<int, bool> GetKey;
        /// <summary>Returns whether a key was pressed this frame.</summary>
        public Func<int, bool> GetKeyDown;
        /// <summary>Returns whether a key was released this frame.</summary>
        public Func<int, bool> GetKeyUp;

        /// <summary>Gets the frame delta time in seconds.</summary>
        public Func<float> GetDeltaTime;
        /// <summary>Gets the fixed physics timestep in seconds.</summary>
        public Func<float> GetFixedDeltaTime;
        /// <summary>Gets elapsed runtime in seconds.</summary>
        public Func<float> GetElapsedTime;
        /// <summary>Gets the rendered frame counter.</summary>
        public Func<int> GetFrameCount;

        /// <summary>Plays a named audio clip with volume on the default channel.</summary>
        public Func<string, float, bool> PlayAudio;
        /// <summary>Plays a named audio clip with volume on an explicit <see cref="AudioChannel"/>.</summary>
        public Func<string, float, int, bool> PlayAudioChannel;

        /// <summary>Gets an entity material's metallic factor.</summary>
        public Func<ulong, float> GetMaterialMetallic;
        /// <summary>Sets an entity material's metallic factor.</summary>
        public Action<ulong, float> SetMaterialMetallic;
        /// <summary>Gets an entity material's roughness factor.</summary>
        public Func<ulong, float> GetMaterialRoughness;
        /// <summary>Sets an entity material's roughness factor.</summary>
        public Action<ulong, float> SetMaterialRoughness;

        /// <summary>Performs a raycast query against the active physics world.</summary>
        public RaycastQueryDelegate Raycast;

        /// <summary>Gets the active camera position (ABI v3+).</summary>
        public Func<Vec3> GetCameraPosition;
        /// <summary>Sets the active camera position (ABI v3+).</summary>
        public Action<Vec3> SetCameraPosition;
        /// <summary>Gets the active camera rotation in degrees (ABI v3+).</summary>
        public Func<Vec3> GetCameraRotation;
        /// <summary>Sets the active camera rotation in degrees (ABI v3+).</summary>
        public Action<Vec3> SetCameraRotation;
        /// <summary>Orients the active camera toward a world-space target (ABI v3+).</summary>
        public Action<Vec3> CameraLookAt;
        /// <summary>Gets the camera vertical field of view in degrees (ABI v3+).</summary>
        public Func<float> GetCameraFov;
        /// <summary>Sets the camera vertical field of view in degrees (ABI v3+).</summary>
        public Action<float> SetCameraFov;
        /// <summary>Gets the camera forward direction (ABI v3+).</summary>
        public Func<Vec3> GetCameraForward;
        /// <summary>Gets the camera right direction (ABI v3+).</summary>
        public Func<Vec3> GetCameraRight;
        /// <summary>Gets the camera projection mode integer (ABI v3+).</summary>
        public Func<int> GetCameraProjectionMode;
        /// <summary>Sets the camera projection mode integer (ABI v3+).</summary>
        public Action<int> SetCameraProjectionMode;
        /// <summary>Gets the orthographic camera size (ABI v3+).</summary>
        public Func<float> GetCameraOrthoSize;
        /// <summary>Sets the orthographic camera size (ABI v3+).</summary>
        public Action<float> SetCameraOrthoSize;

        /// <summary>Returns whether a mouse button is currently pressed (ABI v3+).</summary>
        public Func<int, bool> GetMouseButton;
        /// <summary>Gets the cursor position in pixels (ABI v3+).</summary>
        public Func<Vec3> GetMousePosition;
        /// <summary>Gets the cursor movement delta since the previous frame (ABI v3+).</summary>
        public Func<Vec3> GetMouseDelta;
        /// <summary>Gets the vertical scroll delta for the current frame (ABI v3+).</summary>
        public Func<float> GetMouseScroll;
        /// <summary>Evaluates a named input axis (ABI v3+).</summary>
        public Func<string, float> GetAxis;

        /// <summary>Gets an entity's world-space position (ABI v3+).</summary>
        public Func<ulong, Vec3> GetWorldPosition;
        /// <summary>Gets an entity's parent entity ID (ABI v3+).</summary>
        public Func<ulong, ulong> GetParent;
        /// <summary>Reparents an entity under another entity (ABI v3+).</summary>
        public Func<ulong, ulong, bool> SetParent;
        /// <summary>Finds a direct or descendant child entity by name (ABI v3+).</summary>
        public Func<ulong, string, ulong> FindChildByName;

        /// <summary>Creates a physics vehicle instance for an entity (ABI v4).</summary>
        public Func<ulong, string, bool> VehicleCreate;
        /// <summary>Destroys the physics vehicle instance attached to an entity (ABI v4).</summary>
        public Func<ulong, bool> VehicleDestroy;
        /// <summary>Applies throttle, brake, steer, and handbrake inputs to a vehicle (ABI v4).</summary>
        public Func<ulong, float, float, float, bool, bool> VehicleSetInputs;
        /// <summary>Resets a vehicle's world position and Euler orientation (ABI v4).</summary>
        public Func<ulong, Vec3, Vec3, bool> VehicleReset;
        /// <summary>Queries the latest telemetry snapshot for a vehicle (ABI v4).</summary>
        public VehicleTelemetryQueryDelegate VehicleGetTelemetry;
        /// <summary>Toggles automatic or manual transmission on a vehicle (ABI v4).</summary>
        public Func<ulong, bool, bool> VehicleSetAutoTransmission;
        /// <summary>Selects a specific gear index on a vehicle (ABI v4).</summary>
        public Func<ulong, int, bool> VehicleSetGear;
        /// <summary>Synchronizes a vehicle physics pose to the entity transform (ABI v4).</summary>
        public Func<ulong, bool> VehicleSyncToTransform;
        /// <summary>Advances a vehicle simulation step by delta time in seconds (ABI v4).</summary>
        public Func<ulong, float, bool> VehicleStep;

        /// <summary>Queries the first script component matching a type on an entity.</summary>
        public ComponentQueryDelegate GetComponent;
        /// <summary>Queries all script components matching a type on an entity.</summary>
        public ComponentsQueryDelegate GetComponents;
    }

    /// <summary>
    /// Provides read/write access to an entity's local position, rotation, scale, and world position.
    /// </summary>
    public sealed class Transform
    {
        private readonly ulong entityId;

        internal Transform(ulong id) { entityId = id; }

        /// <summary>Gets or sets the entity's local position.</summary>
        public Vec3 Position
        {
            get => EngineBridge.Current?.GetPosition?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetPosition?.Invoke(entityId, value);
        }

        /// <summary>Gets or sets the entity's local Euler rotation in degrees.</summary>
        public Vec3 Rotation
        {
            get => EngineBridge.Current?.GetRotation?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetRotation?.Invoke(entityId, value);
        }

        /// <summary>Gets or sets the entity's local scale multipliers.</summary>
        public Vec3 Scale
        {
            get => EngineBridge.Current?.GetScale?.Invoke(entityId) ?? Vec3.One;
            set => EngineBridge.Current?.SetScale?.Invoke(entityId, value);
        }

        /// <summary>Offsets <see cref="Position"/> by <paramref name="delta"/>.</summary>
        /// <param name="delta">World/local translation offset to add.</param>
        public void Translate(Vec3 delta)
        {
            Position = Position + delta;
        }

        /// <summary>Offsets <see cref="Rotation"/> by <paramref name="eulerDelta"/> degrees.</summary>
        /// <param name="eulerDelta">Euler rotation delta in degrees.</param>
        public void Rotate(Vec3 eulerDelta)
        {
            Rotation = Rotation + eulerDelta;
        }

        /// <summary>Gets the entity's computed world-space position (falls back to local <see cref="Position"/> if unavailable).</summary>
        public Vec3 WorldPosition => EngineBridge.Current?.GetWorldPosition?.Invoke(entityId) ?? Position;
    }

    /// <summary>
    /// Provides read/write access to an entity's PBR material base color, metallic, and roughness properties.
    /// </summary>
    public sealed class Material
    {
        private readonly ulong entityId;
        internal Material(ulong id) { entityId = id; }

        /// <summary>Gets or sets the material RGB albedo color.</summary>
        public Vec3 Color
        {
            get => EngineBridge.Current?.GetMaterialColor?.Invoke(entityId) ?? Vec3.One;
            set => EngineBridge.Current?.SetMaterialColor?.Invoke(entityId, value);
        }

        /// <summary>Gets or sets the metallic factor (<c>0..1</c>).</summary>
        public float Metallic
        {
            get => EngineBridge.Current?.GetMaterialMetallic?.Invoke(entityId) ?? 0f;
            set => EngineBridge.Current?.SetMaterialMetallic?.Invoke(entityId, value);
        }

        /// <summary>Gets or sets the roughness factor (<c>0..1</c>).</summary>
        public float Roughness
        {
            get => EngineBridge.Current?.GetMaterialRoughness?.Invoke(entityId) ?? 0.5f;
            set => EngineBridge.Current?.SetMaterialRoughness?.Invoke(entityId, value);
        }
    }

    /// <summary>
    /// Provides read/write access to an entity's physics velocity and grounded status.
    /// </summary>
    public sealed class PhysicsBody
    {
        private readonly ulong entityId;
        internal PhysicsBody(ulong id) { entityId = id; }

        /// <summary>Gets or sets the body's linear velocity in m/s.</summary>
        public Vec3 Velocity
        {
            get => EngineBridge.Current?.GetVelocity?.Invoke(entityId) ?? Vec3.Zero;
            set => EngineBridge.Current?.SetVelocity?.Invoke(entityId, value);
        }

        /// <summary>Gets whether the body is currently resting on ground.</summary>
        public bool IsGrounded => EngineBridge.Current?.IsGrounded?.Invoke(entityId) ?? false;
    }

    /// <summary>
    /// Lightweight value-type handle referencing a native <c>GameObject</c> by unique, non-reusable <c>uint64</c> ID.
    /// Native callbacks validate entity liveness via tombstone checks before touching state.
    /// </summary>
    public readonly struct Entity : IEquatable<Entity>
    {
        /// <summary>Gets the stable native entity identifier (<c>0</c> indicates invalid).</summary>
        public ulong Id { get; }

        /// <summary>Initializes an <see cref="Entity"/> handle wrapping the given native ID.</summary>
        /// <param name="id">Native entity identifier.</param>
        public Entity(ulong id) { Id = id; }

        /// <summary>Gets a sentinel invalid entity handle (<see cref="Id"/> = <c>0</c>).</summary>
        public static Entity Invalid => new Entity(0);

        /// <summary>Gets whether this handle references an alive entity in the native scene.</summary>
        public bool IsValid => Id != 0 && (EngineBridge.Current?.EntityExists?.Invoke(Id) ?? false);

        /// <summary>Gets or sets the entity's display name.</summary>
        public string Name
        {
            get => EngineBridge.Current?.GetEntityName?.Invoke(Id) ?? string.Empty;
            set => EngineBridge.Current?.SetEntityName?.Invoke(Id, value ?? string.Empty);
        }

        /// <summary>Gets or sets the entity's tag string.</summary>
        public string Tag
        {
            get => EngineBridge.Current?.GetEntityTag?.Invoke(Id) ?? string.Empty;
            set => EngineBridge.Current?.SetEntityTag?.Invoke(Id, value ?? string.Empty);
        }

        /// <summary>Gets or sets whether the entity is rendered.</summary>
        public bool IsVisible
        {
            get => EngineBridge.Current?.GetEntityVisible?.Invoke(Id) ?? false;
            set => EngineBridge.Current?.SetEntityVisible?.Invoke(Id, value);
        }

        /// <summary>Gets a <see cref="Transform"/> accessor for this entity.</summary>
        public Transform Transform => new Transform(Id);

        /// <summary>Gets a <see cref="Material"/> accessor for this entity.</summary>
        public Material Material => new Material(Id);

        /// <summary>Gets a <see cref="PhysicsBody"/> accessor for this entity.</summary>
        public PhysicsBody Physics => new PhysicsBody(Id);

        /// <summary>Gets or sets the parent entity in the scene hierarchy.</summary>
        public Entity Parent
        {
            get => new Entity(EngineBridge.Current?.GetParent?.Invoke(Id) ?? 0);
            set => EngineBridge.Current?.SetParent?.Invoke(Id, value.Id);
        }

        /// <summary>Searches descendants of this entity by name.</summary>
        /// <param name="childName">Exact child entity name.</param>
        /// <returns>The matching child handle, or <see cref="Invalid"/> if not found.</returns>
        public Entity FindChildByName(string childName)
        {
            ulong cid = EngineBridge.Current?.FindChildByName?.Invoke(Id, childName ?? string.Empty) ?? 0;
            return new Entity(cid);
        }

        /// <summary>Gets the first attached <see cref="GameBehaviour"/> of type <typeparamref name="T"/>.</summary>
        /// <typeparam name="T">Script component type.</typeparam>
        /// <returns>The component instance, or <c>null</c> if not attached.</returns>
        public T GetComponent<T>() where T : GameBehaviour
        {
            return EngineBridge.Current?.GetComponent?.Invoke(Id, typeof(T)) as T;
        }

        /// <summary>Gets all attached <see cref="GameBehaviour"/> instances of type <typeparamref name="T"/>.</summary>
        /// <typeparam name="T">Script component type.</typeparam>
        /// <returns>Array of matching components (empty if none).</returns>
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

        /// <summary>Destroys this entity in the native scene.</summary>
        /// <returns><c>true</c> if the entity was destroyed.</returns>
        public bool Destroy() => EngineBridge.Current?.DestroyEntity?.Invoke(Id) ?? false;

        /// <summary>Compares this entity handle to another by <see cref="Id"/>.</summary>
        /// <param name="other">Other entity handle.</param>
        /// <returns><c>true</c> if both refer to the same ID.</returns>
        public bool Equals(Entity other) => Id == other.Id;

        /// <inheritdoc/>
        public override bool Equals(object obj) => obj is Entity e && Equals(e);

        /// <inheritdoc/>
        public override int GetHashCode() => Id.GetHashCode();

        /// <summary>Checks equality of two entity handles.</summary>
        /// <param name="a">First handle.</param>
        /// <param name="b">Second handle.</param>
        /// <returns><c>true</c> if IDs match.</returns>
        public static bool operator ==(Entity a, Entity b) => a.Id == b.Id;

        /// <summary>Checks inequality of two entity handles.</summary>
        /// <param name="a">First handle.</param>
        /// <param name="b">Second handle.</param>
        /// <returns><c>true</c> if IDs differ.</returns>
        public static bool operator !=(Entity a, Entity b) => a.Id != b.Id;

        /// <summary>Formats the entity handle as <c>Entity(id: Name)</c>.</summary>
        /// <returns>Readable identifier string.</returns>
        public override string ToString() => $"Entity({Id}: {Name})";
    }

    /// <summary>
    /// Base class for all Horizon Engine C# gameplay scripts. Exceptions thrown from lifecycle overrides
    /// are isolated and logged by <c>Horizon.Runtime.dll</c> without crashing the native engine.
    /// </summary>
    /// <example>
    /// <code>
    /// public class Spinner : GameBehaviour
    /// {
    ///     [SerializeField] public float Speed = 90f;
    ///     public override void Update(float deltaTime)
    ///     {
    ///         Transform.Rotate(new Vec3(0f, Speed * deltaTime, 0f));
    ///     }
    /// }
    /// </code>
    /// </example>
    public abstract class GameBehaviour
    {
        /// <summary>Gets the entity to which this script instance is attached.</summary>
        public Entity Entity { get; internal set; }

        /// <summary>Gets the attached entity's <see cref="Horizon.Core.Transform"/> accessor.</summary>
        public Transform Transform => Entity.Transform;

        /// <summary>Gets the attached entity's name.</summary>
        public string Name => Entity.Name;

        /// <summary>Gets the attached entity's tag.</summary>
        public string Tag => Entity.Tag;

        /// <summary>Binds this behaviour instance to a native entity ID (invoked by the runtime host).</summary>
        /// <param name="entityId">Native entity identifier.</param>
        public void AttachEntity(ulong entityId)
        {
            Entity = new Entity(entityId);
        }

        /// <summary>Retrieves the first sibling script component of type <typeparamref name="T"/>.</summary>
        /// <typeparam name="T">Script component type.</typeparam>
        /// <returns>The matching component, or <c>null</c>.</returns>
        public T GetComponent<T>() where T : GameBehaviour => Entity.GetComponent<T>();

        /// <summary>Retrieves all sibling script components of type <typeparamref name="T"/>.</summary>
        /// <typeparam name="T">Script component type.</typeparam>
        /// <returns>Array of matching components.</returns>
        public T[] GetComponents<T>() where T : GameBehaviour => Entity.GetComponents<T>();

        /// <summary>Called immediately after scene scripts are instantiated.</summary>
        public virtual void Awake() { }

        /// <summary>Called after <see cref="Awake"/> completes on all scene scripts.</summary>
        public virtual void Start() { }

        /// <summary>Called once per frame while active.</summary>
        /// <param name="deltaTime">Elapsed time since the previous frame in seconds.</param>
        public virtual void Update(float deltaTime) { }

        /// <summary>Called once per fixed physics step.</summary>
        /// <param name="fixedDeltaTime">Fixed simulation step duration in seconds.</param>
        public virtual void FixedUpdate(float fixedDeltaTime) { }

        /// <summary>Called on solid physics collision with another entity.</summary>
        /// <param name="other">Colliding entity handle.</param>
        public virtual void OnCollisionEnter(Entity other) { }

        /// <summary>Called when overlapping a trigger volume.</summary>
        /// <param name="other">Overlapping entity handle.</param>
        public virtual void OnTriggerEnter(Entity other) { }

        /// <summary>Called at most once when the script instance is destroyed or its assembly unloads.</summary>
        public virtual void OnDestroy() { }
    }

    /// <summary>
    /// Static polling API for keyboard, mouse, and named input axes.
    /// </summary>
    public static class Input
    {
        /// <summary>Returns <c>true</c> while <paramref name="key"/> is held down.</summary>
        /// <param name="key">Key code to query.</param>
        /// <returns><c>true</c> if pressed.</returns>
        public static bool GetKey(KeyCode key) => EngineBridge.Current?.GetKey?.Invoke((int)key) ?? false;

        /// <summary>Returns <c>true</c> only on the frame <paramref name="key"/> transitions down.</summary>
        /// <param name="key">Key code to query.</param>
        /// <returns><c>true</c> if newly pressed.</returns>
        public static bool GetKeyDown(KeyCode key) => EngineBridge.Current?.GetKeyDown?.Invoke((int)key) ?? false;

        /// <summary>Returns <c>true</c> only on the frame <paramref name="key"/> transitions up.</summary>
        /// <param name="key">Key code to query.</param>
        /// <returns><c>true</c> if newly released.</returns>
        public static bool GetKeyUp(KeyCode key) => EngineBridge.Current?.GetKeyUp?.Invoke((int)key) ?? false;

        /// <summary>Returns <c>true</c> while the given mouse button index is held.</summary>
        /// <param name="button">Zero-based GLFW mouse button index.</param>
        /// <returns><c>true</c> if pressed.</returns>
        public static bool GetMouseButton(int button) => EngineBridge.Current?.GetMouseButton?.Invoke(button) ?? false;

        /// <summary>Gets the current cursor position in screen pixels (<c>Z</c> is unused).</summary>
        public static Vec3 MousePosition => EngineBridge.Current?.GetMousePosition?.Invoke() ?? Vec3.Zero;

        /// <summary>Gets the cursor movement delta since the previous frame.</summary>
        public static Vec3 MouseDelta => EngineBridge.Current?.GetMouseDelta?.Invoke() ?? Vec3.Zero;

        /// <summary>Gets the vertical scroll-wheel delta for the current frame.</summary>
        public static float MouseScroll => EngineBridge.Current?.GetMouseScroll?.Invoke() ?? 0f;

        /// <summary>Evaluates a named axis registered in the native <c>InputMap</c>.</summary>
        /// <param name="axisName">Axis name (for example <c>"Horizontal"</c> or <c>"Vertical"</c>).</param>
        /// <returns>Current axis value.</returns>
        public static float GetAxis(string axisName) => EngineBridge.Current?.GetAxis?.Invoke(axisName ?? string.Empty) ?? 0f;
    }

    /// <summary>
    /// Projection modes supported by the active scene camera.
    /// </summary>
    public enum CameraProjectionMode
    {
        /// <summary>Standard perspective projection.</summary>
        Perspective = 0,
        /// <summary>Parallel orthographic projection.</summary>
        Orthographic = 1
    }

    /// <summary>
    /// Static API for querying and controlling the active scene camera (C-ABI v3+).
    /// </summary>
    public static class Camera
    {
        /// <summary>Gets or sets the world-space camera position.</summary>
        public static Vec3 Position
        {
            get => EngineBridge.Current?.GetCameraPosition?.Invoke() ?? Vec3.Zero;
            set => EngineBridge.Current?.SetCameraPosition?.Invoke(value);
        }

        /// <summary>Gets or sets the camera orientation as <c>(pitch, yaw, 0)</c> in degrees.</summary>
        public static Vec3 Rotation
        {
            get => EngineBridge.Current?.GetCameraRotation?.Invoke() ?? Vec3.Zero;
            set => EngineBridge.Current?.SetCameraRotation?.Invoke(value);
        }

        /// <summary>Gets or sets the vertical field of view in degrees.</summary>
        public static float FieldOfView
        {
            get => EngineBridge.Current?.GetCameraFov?.Invoke() ?? 45f;
            set => EngineBridge.Current?.SetCameraFov?.Invoke(value);
        }

        /// <summary>Gets the normalized forward look direction of the camera.</summary>
        public static Vec3 Forward => EngineBridge.Current?.GetCameraForward?.Invoke() ?? new Vec3(0f, 0f, -1f);

        /// <summary>Gets the normalized right direction of the camera.</summary>
        public static Vec3 Right => EngineBridge.Current?.GetCameraRight?.Invoke() ?? new Vec3(1f, 0f, 0f);

        /// <summary>Gets or sets the active projection mode.</summary>
        public static CameraProjectionMode ProjectionMode
        {
            get => (CameraProjectionMode)(EngineBridge.Current?.GetCameraProjectionMode?.Invoke() ?? 0);
            set => EngineBridge.Current?.SetCameraProjectionMode?.Invoke((int)value);
        }

        /// <summary>Gets or sets the vertical half-size used in orthographic projection mode.</summary>
        public static float OrthoSize
        {
            get => EngineBridge.Current?.GetCameraOrthoSize?.Invoke() ?? 10f;
            set => EngineBridge.Current?.SetCameraOrthoSize?.Invoke(value);
        }

        /// <summary>Points the camera toward a world-space target point.</summary>
        /// <param name="target">World-space point to look at.</param>
        public static void LookAt(Vec3 target) => EngineBridge.Current?.CameraLookAt?.Invoke(target);

        /// <summary>
        /// Exponentially damps the camera position toward <paramref name="targetPos"/> plus <paramref name="desiredWorldOffset"/>
        /// and looks at the target shifted vertically by <paramref name="lookHeight"/>.
        /// </summary>
        /// <param name="targetPos">Target entity world position.</param>
        /// <param name="desiredWorldOffset">Desired camera offset relative to <paramref name="targetPos"/>.</param>
        /// <param name="lookHeight">Vertical look-at offset above <paramref name="targetPos"/>.</param>
        /// <param name="smoothFactor">Exponential damping stiffness (clamped to at least <c>0.01</c>).</param>
        /// <param name="deltaTime">Frame delta time in seconds.</param>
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

    /// <summary>
    /// Lightweight procedural math and entity-spinning helpers for C# scripts.
    /// </summary>
    public static class ProceduralAnim
    {
        /// <summary>Clamped linear interpolation between <paramref name="a"/> and <paramref name="b"/>.</summary>
        /// <param name="a">Start value.</param>
        /// <param name="b">End value.</param>
        /// <param name="t">Factor clamped to <c>0..1</c>.</param>
        /// <returns>Interpolated value.</returns>
        public static float Lerp(float a, float b, float t) => a + (b - a) * Math.Clamp(t, 0f, 1f);

        /// <summary>Advances <paramref name="current"/> toward <paramref name="target"/> by at most <paramref name="maxDelta"/>.</summary>
        /// <param name="current">Starting value.</param>
        /// <param name="target">Goal value.</param>
        /// <param name="maxDelta">Maximum step magnitude.</param>
        /// <returns>Updated value.</returns>
        public static float MoveTowards(float current, float target, float maxDelta)
        {
            float diff = target - current;
            if (Math.Abs(diff) <= maxDelta) return target;
            return current + (diff >= 0f ? maxDelta : -maxDelta);
        }

        /// <summary>Shortest-arc linear interpolation between two angles in degrees.</summary>
        /// <param name="aDeg">Start angle in degrees.</param>
        /// <param name="bDeg">End angle in degrees.</param>
        /// <param name="t">Factor clamped to <c>0..1</c>.</param>
        /// <returns>Interpolated angle in degrees.</returns>
        public static float LerpAngle(float aDeg, float bDeg, float t)
        {
            float delta = ((bDeg - aDeg + 540f) % 360f) - 180f;
            return aDeg + delta * Math.Clamp(t, 0f, 1f);
        }

        /// <summary>Rotates an entity locally if its handle is valid.</summary>
        /// <param name="entity">Target entity.</param>
        /// <param name="degreesPerSec">Angular velocity vector in degrees per second.</param>
        /// <param name="deltaTime">Frame delta time in seconds.</param>
        public static void SpinLocal(Entity entity, Vec3 degreesPerSec, float deltaTime)
        {
            if (!entity.IsValid) return;
            entity.Transform.Rotate(degreesPerSec * deltaTime);
        }
    }

    /// <summary>
    /// Static access to frame timing and runtime frame count.
    /// </summary>
    public static class Time
    {
        /// <summary>Gets the previous frame duration in seconds.</summary>
        public static float DeltaTime => EngineBridge.Current?.GetDeltaTime?.Invoke() ?? 0f;

        /// <summary>Gets the fixed physics timestep in seconds (defaults to <c>1/60</c>).</summary>
        public static float FixedDeltaTime => EngineBridge.Current?.GetFixedDeltaTime?.Invoke() ?? (1f / 60f);

        /// <summary>Gets total elapsed play time in seconds.</summary>
        public static float ElapsedTime => EngineBridge.Current?.GetElapsedTime?.Invoke() ?? 0f;

        /// <summary>Gets the total rendered frame count.</summary>
        public static int FrameCount => EngineBridge.Current?.GetFrameCount?.Invoke() ?? 0;
    }

    /// <summary>
    /// Writes formatted diagnostic messages into Horizon Studio's Console panel and native logger.
    /// </summary>
    public static class Debug
    {
        /// <summary>Logs an informational message.</summary>
        /// <param name="message">Object converted via <c>ToString()</c> (<c>"null"</c> if null).</param>
        public static void Log(object message) => EngineBridge.Current?.LogInfo?.Invoke(message?.ToString() ?? "null");

        /// <summary>Logs a warning message.</summary>
        /// <param name="message">Object converted via <c>ToString()</c> (<c>"null"</c> if null).</param>
        public static void LogWarning(object message) => EngineBridge.Current?.LogWarning?.Invoke(message?.ToString() ?? "null");

        /// <summary>Logs an error message.</summary>
        /// <param name="message">Object converted via <c>ToString()</c> (<c>"null"</c> if null).</param>
        public static void LogError(object message) => EngineBridge.Current?.LogError?.Invoke(message?.ToString() ?? "null");
    }

    /// <summary>
    /// Plays built-in synthesized clips (<c>click</c>, <c>jump</c>, <c>coin</c>, <c>hit</c>, <c>win</c>, <c>lose</c>)
    /// or loaded audio files through the active native audio backend.
    /// </summary>
    public static class Audio
    {
        /// <summary>Plays a named clip at the specified volume on the default channel.</summary>
        /// <param name="clipName">Built-in clip identifier or loaded audio asset key.</param>
        /// <param name="volume">Playback gain (default <c>1.0</c>).</param>
        /// <returns><c>true</c> if playback was triggered successfully.</returns>
        public static bool Play(string clipName, float volume = 1.0f) =>
            EngineBridge.Current?.PlayAudio?.Invoke(clipName ?? string.Empty, volume) ?? false;

        /// <summary>Plays a named clip on an explicit mixer channel.</summary>
        /// <param name="clipName">Built-in clip identifier or loaded audio asset key.</param>
        /// <param name="volume">Playback gain.</param>
        /// <param name="channel">Target mixer channel (<see cref="AudioChannel"/>).</param>
        /// <returns><c>true</c> if playback was triggered successfully.</returns>
        public static bool Play(string clipName, float volume, AudioChannel channel) =>
            EngineBridge.Current?.PlayAudioChannel?.Invoke(clipName ?? string.Empty, volume, (int)channel) ?? false;
    }

    /// <summary>
    /// Static physics query API backed by the active native physics world.
    /// </summary>
    public static class Physics
    {
        /// <summary>Casts a ray through the active physics world.</summary>
        /// <param name="origin">World-space ray origin.</param>
        /// <param name="direction">Ray direction vector.</param>
        /// <param name="hit">Populated with hit entity, distance, and contact point when returning <c>true</c>.</param>
        /// <param name="maxDistance">Maximum raycast distance (default <c>500</c>).</param>
        /// <param name="ignoreEntityId">Optional entity ID to ignore (<c>0</c> for none).</param>
        /// <param name="layerMask">32-bit collision layer bitmask (default all layers).</param>
        /// <returns><c>true</c> if a collider was intersected within <paramref name="maxDistance"/>.</returns>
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

    /// <summary>
    /// Static helpers for querying, creating, and destroying entities in the active scene.
    /// </summary>
    public static class Scene
    {
        /// <summary>Gets the total number of active entities in the scene.</summary>
        public static int EntityCount => EngineBridge.Current?.GetEntityCount?.Invoke() ?? 0;

        /// <summary>Finds an entity by exact name.</summary>
        /// <param name="name">Entity name.</param>
        /// <returns>The matching <see cref="Entity"/>, or <see cref="Entity.Invalid"/>.</returns>
        public static Entity FindByName(string name)
        {
            ulong id = EngineBridge.Current?.FindEntityByName?.Invoke(name ?? string.Empty) ?? 0;
            return new Entity(id);
        }

        /// <summary>Finds the first entity matching the specified tag.</summary>
        /// <param name="tag">Entity tag string.</param>
        /// <returns>The matching <see cref="Entity"/>, or <see cref="Entity.Invalid"/>.</returns>
        public static Entity FindByTag(string tag)
        {
            ulong id = EngineBridge.Current?.FindEntityByTag?.Invoke(tag ?? string.Empty) ?? 0;
            return new Entity(id);
        }

        /// <summary>Finds all entities matching the specified tag.</summary>
        /// <param name="tag">Entity tag string.</param>
        /// <returns>Array of matching entity handles (empty if none).</returns>
        public static Entity[] FindAllByTag(string tag)
        {
            ulong[] ids = EngineBridge.Current?.FindEntitiesByTag?.Invoke(tag ?? string.Empty);
            if (ids == null || ids.Length == 0) return Array.Empty<Entity>();
            var entities = new Entity[ids.Length];
            for (int i = 0; i < ids.Length; i++) entities[i] = new Entity(ids[i]);
            return entities;
        }

        /// <summary>Creates a new named entity in the active scene.</summary>
        /// <param name="name">Entity display name (defaults to <c>"Object"</c> if null).</param>
        /// <returns>The newly created <see cref="Entity"/> handle.</returns>
        public static Entity CreateObject(string name)
        {
            ulong id = EngineBridge.Current?.CreateEntity?.Invoke(name ?? "Object") ?? 0;
            return new Entity(id);
        }

        /// <summary>Destroys the specified entity.</summary>
        /// <param name="entity">Entity handle to destroy.</param>
        /// <returns><c>true</c> if destroyed successfully.</returns>
        public static bool DestroyObject(Entity entity) => entity.Destroy();
    }

    /// <summary>
    /// High-level safe C# wrapper around Horizon Engine's vehicle physics runtime (C-ABI v4).
    /// Dispatches transparently to either the built-in <c>VehiclePhysics</c> backend or Jolt Physics v5.7.0
    /// depending on <c>--physics horizon|jolt</c>.
    /// </summary>
    public static class Vehicle
    {
        /// <summary>Creates a physics vehicle instance attached to <paramref name="entity"/>.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="configPath">Optional path to a vehicle configuration file (<c>.hveh</c>).</param>
        /// <returns><c>true</c> if creation succeeded.</returns>
        public static bool Create(Entity entity, string configPath = "") =>
            entity.IsValid && (EngineBridge.Current?.VehicleCreate?.Invoke(entity.Id, configPath ?? string.Empty) ?? false);

        /// <summary>Destroys the vehicle instance attached to <paramref name="entity"/>.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <returns><c>true</c> if destruction succeeded.</returns>
        public static bool Destroy(Entity entity) =>
            entity.IsValid && (EngineBridge.Current?.VehicleDestroy?.Invoke(entity.Id) ?? false);

        /// <summary>Applies driver control inputs to the vehicle.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="throttle">Throttle input (<c>0..1</c>).</param>
        /// <param name="brake">Service brake input (<c>0..1</c>).</param>
        /// <param name="steer">Steering input (<c>-1..1</c>).</param>
        /// <param name="handbrake"><c>true</c> to engage the handbrake.</param>
        /// <returns><c>true</c> if inputs were accepted.</returns>
        public static bool SetInputs(Entity entity, float throttle, float brake, float steer, bool handbrake) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetInputs?.Invoke(entity.Id, throttle, brake, steer, handbrake) ?? false);

        /// <summary>Resets a vehicle's world-space position and Euler orientation.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="worldPosition">New world position.</param>
        /// <param name="eulerDeg">New Euler rotation in degrees.</param>
        /// <returns><c>true</c> if the reset succeeded.</returns>
        public static bool Reset(Entity entity, Vec3 worldPosition, Vec3 eulerDeg) =>
            entity.IsValid && (EngineBridge.Current?.VehicleReset?.Invoke(entity.Id, worldPosition, eulerDeg) ?? false);

        /// <summary>Retrieves the latest chassis and four-wheel telemetry snapshot.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="telemetry">Populated with current telemetry when returning <c>true</c>.</param>
        /// <returns><c>true</c> if telemetry was retrieved.</returns>
        public static bool GetTelemetry(Entity entity, out VehicleTelemetryData telemetry)
        {
            telemetry = default;
            if (!entity.IsValid || EngineBridge.Current?.VehicleGetTelemetry == null) return false;
            return EngineBridge.Current.VehicleGetTelemetry(entity.Id, out telemetry);
        }

        /// <summary>Switches the vehicle between automatic and manual transmission modes.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="automatic"><c>true</c> for automatic shifting; <c>false</c> for manual.</param>
        /// <returns><c>true</c> if updated.</returns>
        public static bool SetAutomaticTransmission(Entity entity, bool automatic) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetAutoTransmission?.Invoke(entity.Id, automatic) ?? false);

        /// <summary>Requests a specific gear index on the vehicle drivetrain.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="gearIndex">Target gear index.</param>
        /// <returns><c>true</c> if accepted.</returns>
        public static bool SetGear(Entity entity, int gearIndex) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSetGear?.Invoke(entity.Id, gearIndex) ?? false);

        /// <summary>Synchronizes the simulated vehicle pose back to the entity's transform.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <returns><c>true</c> if synchronized.</returns>
        public static bool SyncToTransform(Entity entity) =>
            entity.IsValid && (EngineBridge.Current?.VehicleSyncToTransform?.Invoke(entity.Id) ?? false);

        /// <summary>Steps the vehicle physics simulation by <paramref name="deltaTime"/> seconds.</summary>
        /// <param name="entity">Target chassis entity.</param>
        /// <param name="deltaTime">Elapsed step time in seconds.</param>
        /// <returns><c>true</c> if stepped.</returns>
        public static bool Step(Entity entity, float deltaTime) =>
            entity.IsValid && (EngineBridge.Current?.VehicleStep?.Invoke(entity.Id, deltaTime) ?? false);
    }
}
