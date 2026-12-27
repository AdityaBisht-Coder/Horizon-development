using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Runtime.Loader;
using System.Text;
using Horizon.Core;

namespace Horizon.Runtime
{
    [StructLayout(LayoutKind.Sequential)]
    public struct NativeVec3
    {
        public float X;
        public float Y;
        public float Z;

        public Vec3 ToVec3() => new Vec3(X, Y, Z);
        public static NativeVec3 FromVec3(Vec3 v) => new NativeVec3 { X = v.X, Y = v.Y, Z = v.Z };
    }

    [StructLayout(LayoutKind.Sequential)]
    public unsafe struct ScriptFieldInfo
    {
        public fixed byte Name[64];
        public int Type;
    }

    [StructLayout(LayoutKind.Sequential)]
    public unsafe struct HorizonNativeApi
    {
        public uint AbiVersion;

        public delegate* unmanaged[Cdecl]<byte*, void> LogInfo;
        public delegate* unmanaged[Cdecl]<byte*, void> LogWarning;
        public delegate* unmanaged[Cdecl]<byte*, void> LogError;

        public delegate* unmanaged[Cdecl]<ulong, byte> EntityExists;
        public delegate* unmanaged[Cdecl]<byte*, ulong> FindEntityByName;
        public delegate* unmanaged[Cdecl]<byte*, ulong> FindEntityByTag;
        public delegate* unmanaged[Cdecl]<byte*, ulong*, int, int> FindEntitiesByTag;
        public delegate* unmanaged[Cdecl]<byte*, ulong> CreateEntity;
        public delegate* unmanaged[Cdecl]<ulong, byte> DestroyEntity;
        public delegate* unmanaged[Cdecl]<int> GetEntityCount;

        public delegate* unmanaged[Cdecl]<ulong, byte*, int, int> GetEntityName;
        public delegate* unmanaged[Cdecl]<ulong, byte*, byte> SetEntityName;
        public delegate* unmanaged[Cdecl]<ulong, byte*, int, int> GetEntityTag;
        public delegate* unmanaged[Cdecl]<ulong, byte*, byte> SetEntityTag;
        public delegate* unmanaged[Cdecl]<ulong, byte> GetEntityVisible;
        public delegate* unmanaged[Cdecl]<ulong, byte, byte> SetEntityVisible;

        public delegate* unmanaged[Cdecl]<ulong, NativeVec3*, byte> GetPosition;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3, byte> SetPosition;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3*, byte> GetRotation;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3, byte> SetRotation;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3*, byte> GetScale;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3, byte> SetScale;

        public delegate* unmanaged[Cdecl]<ulong, NativeVec3*, byte> GetMaterialColor;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3, byte> SetMaterialColor;

        public delegate* unmanaged[Cdecl]<ulong, NativeVec3*, byte> GetVelocity;
        public delegate* unmanaged[Cdecl]<ulong, NativeVec3, byte> SetVelocity;
        public delegate* unmanaged[Cdecl]<ulong, byte> IsGrounded;

        public delegate* unmanaged[Cdecl]<int, byte> GetKey;
        public delegate* unmanaged[Cdecl]<int, byte> GetKeyDown;
        public delegate* unmanaged[Cdecl]<int, byte> GetKeyUp;

        public delegate* unmanaged[Cdecl]<float> GetDeltaTime;
        public delegate* unmanaged[Cdecl]<float> GetFixedDeltaTime;
        public delegate* unmanaged[Cdecl]<float> GetElapsedTime;
        public delegate* unmanaged[Cdecl]<int> GetFrameCount;

        public delegate* unmanaged[Cdecl]<byte*, float, byte> PlayAudio;
        public delegate* unmanaged[Cdecl]<byte*, float, int, byte> PlayAudioChannel;

        public delegate* unmanaged[Cdecl]<ulong, float*, byte> GetMaterialMetallic;
        public delegate* unmanaged[Cdecl]<ulong, float, byte> SetMaterialMetallic;
        public delegate* unmanaged[Cdecl]<ulong, float*, byte> GetMaterialRoughness;
        public delegate* unmanaged[Cdecl]<ulong, float, byte> SetMaterialRoughness;

        public delegate* unmanaged[Cdecl]<NativeVec3, NativeVec3, float, ulong, uint, ulong*, float*, NativeVec3*, byte> Raycast;
    }

    internal sealed class CollectibleScriptLoadContext : AssemblyLoadContext
    {
        public CollectibleScriptLoadContext() : base(isCollectible: true) { }

        protected override Assembly Load(AssemblyName assemblyName)
        {
            if (assemblyName.Name == "Horizon.Core")
            {
                return typeof(GameBehaviour).Assembly;
            }
            return null;
        }
    }

    internal sealed class FieldEntry
    {
        public FieldInfo Info;
        public int FieldType;
    }

    internal sealed class ScriptInstanceRecord
    {
        public ulong InstanceId;
        public ulong EntityId;
        public GameBehaviour Behaviour;
        public List<FieldEntry> EditableFields;
        public bool Destroyed;
    }

    public static unsafe class ScriptHost
    {
        private const int FieldFloat = 0;
        private const int FieldInt = 1;
        private const int FieldBool = 2;
        private const int FieldString = 3;
        private const int FieldVec3 = 4;

        private static HorizonNativeApi nativeApi;
        private static bool apiReady;

        private static CollectibleScriptLoadContext activeAlc;
        private static readonly List<Type> scriptTypes = new List<Type>();
        private static readonly Dictionary<string, Type> scriptTypeMap = new Dictionary<string, Type>(StringComparer.Ordinal);
        private static readonly Dictionary<ulong, ScriptInstanceRecord> instances = new Dictionary<ulong, ScriptInstanceRecord>();
        private static readonly Dictionary<ulong, List<ulong>> entityInstances = new Dictionary<ulong, List<ulong>>();

        private static ulong nextInstanceId = 1;
        private static string lastError = string.Empty;
        private static int exceptionCount;

        private static string ReadUtf8(byte* ptr)
        {
            if (ptr == null) return string.Empty;
            int len = 0;
            while (ptr[len] != 0) len++;
            return len == 0 ? string.Empty : Encoding.UTF8.GetString(ptr, len);
        }

        private static int WriteUtf8(string value, byte* buf, int bufSize)
        {
            if (buf == null || bufSize <= 0) return 0;
            byte[] bytes = Encoding.UTF8.GetBytes(value ?? string.Empty);
            int count = Math.Min(bytes.Length, bufSize - 1);
            if (count > 0) Marshal.Copy(bytes, 0, (IntPtr)buf, count);
            buf[count] = 0;
            return count;
        }

        private static void RecordException(string context, Exception ex)
        {
            exceptionCount++;
            lastError = $"[{context}] {ex.GetType().Name}: {ex.Message}";
            string full = $"{lastError}\n{ex.StackTrace}";
            if (apiReady && nativeApi.LogError != null)
            {
                byte[] utf8 = Encoding.UTF8.GetBytes(full + "\0");
                fixed (byte* p = utf8) nativeApi.LogError(p);
            }
        }

        private static void CallWithUtf8(string text, Action<IntPtr> action)
        {
            byte[] bytes = Encoding.UTF8.GetBytes((text ?? string.Empty) + "\0");
            fixed (byte* p = bytes) action((IntPtr)p);
        }

        private static string CallReadString(Func<IntPtr, int, int> reader)
        {
            byte[] buf = new byte[512];
            fixed (byte* p = buf)
            {
                int n = reader((IntPtr)p, buf.Length);
                return n > 0 ? Encoding.UTF8.GetString(buf, 0, Math.Min(n, buf.Length)) : string.Empty;
            }
        }

        private static EngineBridge BuildBridge()
        {
            return new EngineBridge
            {
                LogInfo = msg => { if (nativeApi.LogInfo != null) CallWithUtf8(msg, p => nativeApi.LogInfo((byte*)p)); },
                LogWarning = msg => { if (nativeApi.LogWarning != null) CallWithUtf8(msg, p => nativeApi.LogWarning((byte*)p)); },
                LogError = msg => { if (nativeApi.LogError != null) CallWithUtf8(msg, p => nativeApi.LogError((byte*)p)); },

                EntityExists = id => nativeApi.EntityExists != null && nativeApi.EntityExists(id) != 0,
                FindEntityByName = name =>
                {
                    ulong found = 0;
                    if (nativeApi.FindEntityByName != null)
                        CallWithUtf8(name, p => found = nativeApi.FindEntityByName((byte*)p));
                    return found;
                },
                FindEntityByTag = tag =>
                {
                    ulong found = 0;
                    if (nativeApi.FindEntityByTag != null)
                        CallWithUtf8(tag, p => found = nativeApi.FindEntityByTag((byte*)p));
                    return found;
                },
                FindEntitiesByTag = tag =>
                {
                    if (nativeApi.FindEntitiesByTag == null) return Array.Empty<ulong>();
                    byte[] tagBytes = Encoding.UTF8.GetBytes((tag ?? string.Empty) + "\0");
                    ulong[] buffer = new ulong[256];
                    int count = 0;
                    fixed (byte* tp = tagBytes)
                    fixed (ulong* bp = buffer)
                    {
                        count = nativeApi.FindEntitiesByTag(tp, bp, buffer.Length);
                    }
                    if (count <= 0) return Array.Empty<ulong>();
                    return buffer.Take(Math.Min(count, buffer.Length)).ToArray();
                },
                CreateEntity = name =>
                {
                    ulong id = 0;
                    if (nativeApi.CreateEntity != null)
                        CallWithUtf8(name, p => id = nativeApi.CreateEntity((byte*)p));
                    return id;
                },
                DestroyEntity = id => nativeApi.DestroyEntity != null && nativeApi.DestroyEntity(id) != 0,
                GetEntityCount = () => nativeApi.GetEntityCount != null ? nativeApi.GetEntityCount() : 0,

                GetEntityName = id => nativeApi.GetEntityName != null ? CallReadString((p, s) => nativeApi.GetEntityName(id, (byte*)p, s)) : string.Empty,
                SetEntityName = (id, name) => { if (nativeApi.SetEntityName != null) CallWithUtf8(name, p => nativeApi.SetEntityName(id, (byte*)p)); },
                GetEntityTag = id => nativeApi.GetEntityTag != null ? CallReadString((p, s) => nativeApi.GetEntityTag(id, (byte*)p, s)) : string.Empty,
                SetEntityTag = (id, tag) => { if (nativeApi.SetEntityTag != null) CallWithUtf8(tag, p => nativeApi.SetEntityTag(id, (byte*)p)); },
                GetEntityVisible = id => nativeApi.GetEntityVisible != null && nativeApi.GetEntityVisible(id) != 0,
                SetEntityVisible = (id, vis) => { if (nativeApi.SetEntityVisible != null) nativeApi.SetEntityVisible(id, vis ? (byte)1 : (byte)0); },

                GetPosition = id =>
                {
                    NativeVec3 v = default;
                    if (nativeApi.GetPosition != null && nativeApi.GetPosition(id, &v) != 0) return v.ToVec3();
                    return Vec3.Zero;
                },
                SetPosition = (id, v) => { if (nativeApi.SetPosition != null) nativeApi.SetPosition(id, NativeVec3.FromVec3(v)); },
                GetRotation = id =>
                {
                    NativeVec3 v = default;
                    if (nativeApi.GetRotation != null && nativeApi.GetRotation(id, &v) != 0) return v.ToVec3();
                    return Vec3.Zero;
                },
                SetRotation = (id, v) => { if (nativeApi.SetRotation != null) nativeApi.SetRotation(id, NativeVec3.FromVec3(v)); },
                GetScale = id =>
                {
                    NativeVec3 v = default;
                    if (nativeApi.GetScale != null && nativeApi.GetScale(id, &v) != 0) return v.ToVec3();
                    return Vec3.One;
                },
                SetScale = (id, v) => { if (nativeApi.SetScale != null) nativeApi.SetScale(id, NativeVec3.FromVec3(v)); },

                GetMaterialColor = id =>
                {
                    NativeVec3 v = default;
                    if (nativeApi.GetMaterialColor != null && nativeApi.GetMaterialColor(id, &v) != 0) return v.ToVec3();
                    return Vec3.One;
                },
                SetMaterialColor = (id, v) => { if (nativeApi.SetMaterialColor != null) nativeApi.SetMaterialColor(id, NativeVec3.FromVec3(v)); },

                GetVelocity = id =>
                {
                    NativeVec3 v = default;
                    if (nativeApi.GetVelocity != null && nativeApi.GetVelocity(id, &v) != 0) return v.ToVec3();
                    return Vec3.Zero;
                },
                SetVelocity = (id, v) => { if (nativeApi.SetVelocity != null) nativeApi.SetVelocity(id, NativeVec3.FromVec3(v)); },
                IsGrounded = id => nativeApi.IsGrounded != null && nativeApi.IsGrounded(id) != 0,

                GetKey = code => nativeApi.GetKey != null && nativeApi.GetKey(code) != 0,
                GetKeyDown = code => nativeApi.GetKeyDown != null && nativeApi.GetKeyDown(code) != 0,
                GetKeyUp = code => nativeApi.GetKeyUp != null && nativeApi.GetKeyUp(code) != 0,

                GetDeltaTime = () => nativeApi.GetDeltaTime != null ? nativeApi.GetDeltaTime() : 0f,
                GetFixedDeltaTime = () => nativeApi.GetFixedDeltaTime != null ? nativeApi.GetFixedDeltaTime() : (1f / 60f),
                GetElapsedTime = () => nativeApi.GetElapsedTime != null ? nativeApi.GetElapsedTime() : 0f,
                GetFrameCount = () => nativeApi.GetFrameCount != null ? nativeApi.GetFrameCount() : 0,

                PlayAudio = (clip, vol) =>
                {
                    bool ok = false;
                    if (nativeApi.PlayAudio != null)
                        CallWithUtf8(clip, p => ok = nativeApi.PlayAudio((byte*)p, vol) != 0);
                    return ok;
                },
                PlayAudioChannel = (clip, vol, ch) =>
                {
                    bool ok = false;
                    if (nativeApi.PlayAudioChannel != null)
                        CallWithUtf8(clip, p => ok = nativeApi.PlayAudioChannel((byte*)p, vol, ch) != 0);
                    return ok;
                },
                GetMaterialMetallic = id =>
                {
                    float v = 0f;
                    return (nativeApi.GetMaterialMetallic != null && nativeApi.GetMaterialMetallic(id, &v) != 0) ? v : 0f;
                },
                SetMaterialMetallic = (id, v) => { if (nativeApi.SetMaterialMetallic != null) nativeApi.SetMaterialMetallic(id, v); },
                GetMaterialRoughness = id =>
                {
                    float v = 0.5f;
                    return (nativeApi.GetMaterialRoughness != null && nativeApi.GetMaterialRoughness(id, &v) != 0) ? v : 0.5f;
                },
                SetMaterialRoughness = (id, v) => { if (nativeApi.SetMaterialRoughness != null) nativeApi.SetMaterialRoughness(id, v); },
                Raycast = (Vec3 origin, Vec3 dir, float maxDist, ulong ignoreId, uint mask, out HitResult hit) =>
                {
                    hit = default;
                    if (nativeApi.Raycast == null) return false;
                    ulong ent = 0; float d = 0f; NativeVec3 pt = default;
                    bool ok = nativeApi.Raycast(
                        NativeVec3.FromVec3(origin), NativeVec3.FromVec3(dir),
                        maxDist, ignoreId, mask, &ent, &d, &pt) != 0;
                    if (ok)
                    {
                        hit = new HitResult { Entity = new Entity(ent), Distance = d, Point = pt.ToVec3() };
                    }
                    return ok;
                },

                GetComponent = (entityId, type) =>
                {
                    if (!entityInstances.TryGetValue(entityId, out var ids)) return null;
                    foreach (ulong instId in ids)
                    {
                        if (instances.TryGetValue(instId, out var rec) &&
                            rec.Behaviour != null &&
                            type.IsAssignableFrom(rec.Behaviour.GetType()))
                        {
                            return rec.Behaviour;
                        }
                    }
                    return null;
                },

                GetComponents = (entityId, type) =>
                {
                    if (!entityInstances.TryGetValue(entityId, out var ids)) return Array.Empty<GameBehaviour>();
                    var list = new List<GameBehaviour>();
                    foreach (ulong instId in ids)
                    {
                        if (instances.TryGetValue(instId, out var rec) &&
                            rec.Behaviour != null &&
                            type.IsAssignableFrom(rec.Behaviour.GetType()))
                        {
                            list.Add(rec.Behaviour);
                        }
                    }
                    return list.ToArray();
                }
            };
        }

        private static List<FieldEntry> CollectEditableFields(Type type)
        {
            var fields = new List<FieldEntry>();
            const BindingFlags flags = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
            foreach (var f in type.GetFields(flags))
            {
                if (f.IsInitOnly || f.IsLiteral) continue;
                bool hasAttr = f.GetCustomAttribute<SerializeFieldAttribute>() != null;
                if (!f.IsPublic && !hasAttr) continue;

                int mapped = -1;
                if (f.FieldType == typeof(float)) mapped = FieldFloat;
                else if (f.FieldType == typeof(int)) mapped = FieldInt;
                else if (f.FieldType == typeof(bool)) mapped = FieldBool;
                else if (f.FieldType == typeof(string)) mapped = FieldString;
                else if (f.FieldType == typeof(Vec3)) mapped = FieldVec3;

                if (mapped >= 0)
                {
                    fields.Add(new FieldEntry { Info = f, FieldType = mapped });
                }
            }
            return fields;
        }

        private static EngineBridge activeBridge;

        [UnmanagedCallersOnly]
        public static int Initialize(HorizonNativeApi* api)
        {
            if (api == null || api->AbiVersion != 2)
            {
                return 0;
            }
            nativeApi = *api;
            apiReady = true;
            // Pin bridge in a static field so CoreCLR GC never collects delegate targets while native calls occur.
            activeBridge = BuildBridge();
            EngineBridge.Current = activeBridge;
            lastError = string.Empty;
            exceptionCount = 0;
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int LoadScriptAssembly(byte* utf8DllPath)
        {
            CollectibleScriptLoadContext candidateAlc = null;
            var candidateTypes = new List<Type>();
            var candidateMap = new Dictionary<string, Type>(StringComparer.Ordinal);
            try
            {
                string path = ReadUtf8(utf8DllPath);
                if (string.IsNullOrEmpty(path) || !File.Exists(path))
                {
                    lastError = $"Script assembly not found: {path}";
                    return 0;
                }

                // Load and validate the NEW assembly from bytes BEFORE tearing down the working one!
                // If the new DLL is corrupt or fails type loading, active scripts stay intact.
                byte[] bytes = File.ReadAllBytes(path);
                candidateAlc = new CollectibleScriptLoadContext();
                using var ms = new MemoryStream(bytes);
                Assembly asm = candidateAlc.LoadFromStream(ms);

                foreach (Type t in asm.GetTypes())
                {
                    if (!t.IsAbstract && t.IsClass && typeof(GameBehaviour).IsAssignableFrom(t) &&
                        t.GetConstructor(Type.EmptyTypes) != null)
                    {
                        candidateTypes.Add(t);
                        candidateMap[t.FullName ?? t.Name] = t;
                    }
                }

                // Validation passed — safely swap out the previous collectible ALC.
                UnloadInternal();
                activeAlc = candidateAlc;
                candidateAlc = null;
                scriptTypes.AddRange(candidateTypes);
                foreach (var kv in candidateMap) scriptTypeMap[kv.Key] = kv.Value;

                lastError = string.Empty;
                return 1;
            }
            catch (Exception ex)
            {
                if (candidateAlc != null)
                {
                    candidateAlc.Unload();
                }
                RecordException("LoadScriptAssembly", ex);
                return 0;
            }
        }

        private static void SafeDestroyBehaviour(ScriptInstanceRecord rec)
        {
            if (rec == null || rec.Destroyed) return;
            rec.Destroyed = true;
            try { rec.Behaviour?.OnDestroy(); }
            catch (Exception ex) { RecordException($"{rec.Behaviour?.GetType().Name ?? "Script"}.OnDestroy", ex); }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        private static void UnloadInternal()
        {
            foreach (var rec in instances.Values.ToList())
            {
                SafeDestroyBehaviour(rec);
            }
            instances.Clear();
            entityInstances.Clear();
            scriptTypes.Clear();
            scriptTypeMap.Clear();

            if (activeAlc != null)
            {
                var weakRef = new WeakReference(activeAlc);
                activeAlc.Unload();
                activeAlc = null;

                for (int i = 0; i < 6 && weakRef.IsAlive; i++)
                {
                    GC.Collect();
                    GC.WaitForPendingFinalizers();
                }
            }
        }

        [UnmanagedCallersOnly]
        public static void UnloadScriptAssembly()
        {
            UnloadInternal();
        }

        [UnmanagedCallersOnly]
        public static int GetScriptTypeCount() => scriptTypes.Count;

        [UnmanagedCallersOnly]
        public static int GetScriptTypeName(int index, byte* buf, int bufSize)
        {
            if (index < 0 || index >= scriptTypes.Count) return 0;
            return WriteUtf8(scriptTypes[index].FullName ?? scriptTypes[index].Name, buf, bufSize);
        }

        [UnmanagedCallersOnly]
        public static ulong CreateInstance(ulong entityId, byte* utf8TypeName)
        {
            try
            {
                string typeName = ReadUtf8(utf8TypeName);
                if (!scriptTypeMap.TryGetValue(typeName, out Type type))
                {
                    // Fallback: match simple class name.
                    type = scriptTypes.FirstOrDefault(t => t.Name == typeName);
                    if (type == null)
                    {
                        lastError = $"Script type not found: {typeName}";
                        return 0;
                    }
                }

                var behaviour = (GameBehaviour)Activator.CreateInstance(type);
                behaviour.AttachEntity(entityId);

                ulong id = nextInstanceId++;
                var rec = new ScriptInstanceRecord
                {
                    InstanceId = id,
                    EntityId = entityId,
                    Behaviour = behaviour,
                    EditableFields = CollectEditableFields(type)
                };

                instances[id] = rec;
                if (!entityInstances.TryGetValue(entityId, out var list))
                {
                    list = new List<ulong>();
                    entityInstances[entityId] = list;
                }
                list.Add(id);
                return id;
            }
            catch (Exception ex)
            {
                RecordException("CreateInstance", ex);
                return 0;
            }
        }

        [UnmanagedCallersOnly]
        public static void DestroyInstance(ulong instanceId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            SafeDestroyBehaviour(rec);

            instances.Remove(instanceId);
            if (entityInstances.TryGetValue(rec.EntityId, out var list))
            {
                list.Remove(instanceId);
                if (list.Count == 0) entityInstances.Remove(rec.EntityId);
            }
        }

        [UnmanagedCallersOnly]
        public static void InvokeAwake(ulong instanceId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.Awake(); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.Awake", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeStart(ulong instanceId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.Start(); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.Start", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeUpdate(ulong instanceId, float deltaTime)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.Update(deltaTime); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.Update", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeFixedUpdate(ulong instanceId, float fixedDt)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.FixedUpdate(fixedDt); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.FixedUpdate", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeOnCollision(ulong instanceId, ulong otherEntityId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.OnCollisionEnter(new Entity(otherEntityId)); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.OnCollisionEnter", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeOnTrigger(ulong instanceId, ulong otherEntityId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            try { rec.Behaviour.OnTriggerEnter(new Entity(otherEntityId)); }
            catch (Exception ex) { RecordException($"{rec.Behaviour.GetType().Name}.OnTriggerEnter", ex); }
        }

        [UnmanagedCallersOnly]
        public static void InvokeOnDestroy(ulong instanceId)
        {
            if (!instances.TryGetValue(instanceId, out var rec)) return;
            SafeDestroyBehaviour(rec);
        }

        [UnmanagedCallersOnly]
        public static int GetFieldCount(ulong instanceId) =>
            instances.TryGetValue(instanceId, out var rec) ? rec.EditableFields.Count : 0;

        [UnmanagedCallersOnly]
        public static int GetFieldInfo(ulong instanceId, int index, ScriptFieldInfo* outInfo)
        {
            if (outInfo == null || !instances.TryGetValue(instanceId, out var rec)) return 0;
            if (index < 0 || index >= rec.EditableFields.Count) return 0;
            var entry = rec.EditableFields[index];
            outInfo->Type = entry.FieldType;
            WriteUtf8(entry.Info.Name, outInfo->Name, 64);
            return 1;
        }

        private static FieldEntry FindField(ulong instanceId, byte* namePtr, int expectedType, out ScriptInstanceRecord rec)
        {
            rec = null;
            if (!instances.TryGetValue(instanceId, out rec)) return null;
            string name = ReadUtf8(namePtr);
            return rec.EditableFields.FirstOrDefault(f => f.Info.Name == name && f.FieldType == expectedType);
        }

        [UnmanagedCallersOnly]
        public static int GetFieldFloat(ulong id, byte* name, float* outVal)
        {
            var f = FindField(id, name, FieldFloat, out var rec);
            if (f == null || outVal == null) return 0;
            *outVal = (float)f.Info.GetValue(rec.Behaviour);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int SetFieldFloat(ulong id, byte* name, float val)
        {
            var f = FindField(id, name, FieldFloat, out var rec);
            if (f == null) return 0;
            f.Info.SetValue(rec.Behaviour, val);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int GetFieldInt(ulong id, byte* name, int* outVal)
        {
            var f = FindField(id, name, FieldInt, out var rec);
            if (f == null || outVal == null) return 0;
            *outVal = (int)f.Info.GetValue(rec.Behaviour);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int SetFieldInt(ulong id, byte* name, int val)
        {
            var f = FindField(id, name, FieldInt, out var rec);
            if (f == null) return 0;
            f.Info.SetValue(rec.Behaviour, val);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int GetFieldBool(ulong id, byte* name, byte* outVal)
        {
            var f = FindField(id, name, FieldBool, out var rec);
            if (f == null || outVal == null) return 0;
            *outVal = (bool)f.Info.GetValue(rec.Behaviour) ? (byte)1 : (byte)0;
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int SetFieldBool(ulong id, byte* name, byte val)
        {
            var f = FindField(id, name, FieldBool, out var rec);
            if (f == null) return 0;
            f.Info.SetValue(rec.Behaviour, val != 0);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int GetFieldString(ulong id, byte* name, byte* buf, int bufSize)
        {
            var f = FindField(id, name, FieldString, out var rec);
            if (f == null) return 0;
            string s = (string)f.Info.GetValue(rec.Behaviour) ?? string.Empty;
            WriteUtf8(s, buf, bufSize);
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int SetFieldString(ulong id, byte* name, byte* val)
        {
            var f = FindField(id, name, FieldString, out var rec);
            if (f == null) return 0;
            f.Info.SetValue(rec.Behaviour, ReadUtf8(val));
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int GetFieldVec3(ulong id, byte* name, NativeVec3* outVal)
        {
            var f = FindField(id, name, FieldVec3, out var rec);
            if (f == null || outVal == null) return 0;
            *outVal = NativeVec3.FromVec3((Vec3)f.Info.GetValue(rec.Behaviour));
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int SetFieldVec3(ulong id, byte* name, NativeVec3 val)
        {
            var f = FindField(id, name, FieldVec3, out var rec);
            if (f == null) return 0;
            f.Info.SetValue(rec.Behaviour, val.ToVec3());
            return 1;
        }

        [UnmanagedCallersOnly]
        public static int GetLastError(byte* buf, int bufSize) => WriteUtf8(lastError, buf, bufSize);

        [UnmanagedCallersOnly]
        public static int GetExceptionCount() => exceptionCount;

        [UnmanagedCallersOnly]
        public static void ClearLastError() => lastError = string.Empty;

        [UnmanagedCallersOnly]
        public static int GetRuntimeVersion(byte* buf, int bufSize) =>
            WriteUtf8(Environment.Version.ToString(), buf, bufSize);
    }
}
