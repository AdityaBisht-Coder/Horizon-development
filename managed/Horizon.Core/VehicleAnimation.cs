using System;

namespace Horizon.Core
{
    /// <summary>
    /// Turn-signal and hazard indicator state for <see cref="VehicleVisualController"/>.
    /// </summary>
    public enum VehicleIndicatorMode
    {
        /// <summary>All indicators disabled.</summary>
        Off = 0,
        /// <summary>Left turn signal active.</summary>
        Left = 1,
        /// <summary>Right turn signal active.</summary>
        Right = 2,
        /// <summary>Both left and right hazard lights active.</summary>
        Hazard = 3
    }

    /// <summary>
    /// Transform motion mode applied by a <see cref="VehiclePartRig"/>.
    /// </summary>
    public enum VehiclePartMotion
    {
        /// <summary>Rotates the bound node around its local axis in degrees.</summary>
        Rotate = 0,
        /// <summary>Translates the bound node along its local axis in meters.</summary>
        Translate = 1
    }

    /// <summary>
    /// Cached, rest-pose-anchored animated vehicle node binding.
    /// Performs zero heap allocations and zero hierarchy searches during <c>Update()</c>,
    /// and safely no-ops when optional nodes are missing or destroyed.
    /// </summary>
    public struct VehiclePartRig
    {
        private ulong entityId;
        private Vec3 restPosition;
        private Vec3 restRotationDeg;
        private Vec3 localAxis;
        private VehiclePartMotion motion;
        private float minValue;
        private float maxValue;
        private float speed;
        private float currentValue;
        private bool expSmooth;
        private bool invert;
        private bool valid;

        /// <summary>Gets whether this rig currently references a valid bound node.</summary>
        public bool IsValid => valid && entityId != 0;

        /// <summary>
        /// Searches under <paramref name="root"/> for <paramref name="childName"/> and caches its rest pose and motion limits.
        /// </summary>
        /// <param name="root">Root vehicle entity.</param>
        /// <param name="childName">Exact child node name to bind.</param>
        /// <param name="axis">Local rotation or translation axis (normalized internally).</param>
        /// <param name="min">Minimum clamped value.</param>
        /// <param name="max">Maximum clamped value.</param>
        /// <param name="animSpeed">Smoothing speed (exponential rate or linear units/sec; <c>0</c> snaps immediately).</param>
        /// <param name="mode">Whether to rotate or translate the bound node.</param>
        /// <param name="exponentialSmooth"><c>true</c> for exponential smoothing; <c>false</c> for linear move-towards.</param>
        /// <param name="invertSign"><c>true</c> to negate the applied value relative to <paramref name="axis"/>.</param>
        /// <param name="neutralValue">Initial clamped value before updates begin.</param>
        public void Bind(
            Entity root,
            string childName,
            Vec3 axis,
            float min,
            float max,
            float animSpeed = 10f,
            VehiclePartMotion mode = VehiclePartMotion.Rotate,
            bool exponentialSmooth = true,
            bool invertSign = false,
            float neutralValue = 0f
        )
        {
            valid = false;
            entityId = 0;
            if (!root.IsValid || string.IsNullOrEmpty(childName)) return;

            Entity child = root.FindChildByName(childName);
            if (!child.IsValid) return;

            float len = axis.Length;
            localAxis = len > 1e-5f ? axis / len : Vec3.Up;
            entityId = child.Id;
            restPosition = child.Transform.Position;
            restRotationDeg = child.Transform.Rotation;
            motion = mode;
            minValue = min <= max ? min : max;
            maxValue = min <= max ? max : min;
            speed = Math.Max(0f, animSpeed);
            expSmooth = exponentialSmooth;
            invert = invertSign;
            currentValue = Math.Clamp(neutralValue, minValue, maxValue);
            valid = true;
        }

        /// <summary>Clears the cached node binding without modifying the scene entity.</summary>
        public void Unbind()
        {
            entityId = 0;
            valid = false;
        }

        /// <summary>Restores the bound node to its cached rest position and rotation.</summary>
        public void ResetToRest()
        {
            if (!IsValid) return;
            var e = new Entity(entityId);
            if (!e.IsValid) { valid = false; return; }
            e.Transform.Position = restPosition;
            e.Transform.Rotation = restRotationDeg;
            currentValue = Math.Clamp(0f, minValue, maxValue);
        }

        /// <summary>Advances the bound node smoothly toward <paramref name="rawTarget"/> clamped to configured limits.</summary>
        /// <param name="rawTarget">Unclamped desired angle (degrees) or offset (meters).</param>
        /// <param name="dt">Elapsed frame delta time in seconds.</param>
        public void UpdateTarget(float rawTarget, float dt)
        {
            if (!IsValid) return;
            var e = new Entity(entityId);
            if (!e.IsValid) { valid = false; return; }

            float target = Math.Clamp(rawTarget, minValue, maxValue);
            if (dt > 0f && speed > 0f)
            {
                if (expSmooth)
                {
                    float alpha = 1f - MathF.Exp(-speed * dt);
                    currentValue += (target - currentValue) * alpha;
                }
                else
                {
                    currentValue = ProceduralAnim.MoveTowards(currentValue, target, speed * dt);
                }
            }
            else
            {
                currentValue = target;
            }

            float v = invert ? -currentValue : currentValue;
            if (motion == VehiclePartMotion.Translate)
            {
                e.Transform.Position = restPosition + localAxis * v;
            }
            else
            {
                e.Transform.Rotation = restRotationDeg + localAxis * v;
            }
        }

        /// <summary>Sets a wrapped rotation angle in degrees (<c>[0, 360)</c>) directly around the cached local axis.</summary>
        /// <param name="angleDeg">Target rotation angle in degrees.</param>
        public void SetDirectAngle(float angleDeg)
        {
            if (!IsValid) return;
            var e = new Entity(entityId);
            if (!e.IsValid) { valid = false; return; }
            float wrapped = angleDeg % 360f;
            if (wrapped < 0f) wrapped += 360f;
            float v = invert ? -wrapped : wrapped;
            e.Transform.Rotation = restRotationDeg + localAxis * v;
        }
    }

    /// <summary>
    /// Reusable, vehicle-independent C# animation controller built on Horizon Engine C-ABI v3/v4.
    /// Consumes telemetry from <see cref="Vehicle.GetTelemetry"/> (never computes physics itself).
    /// Configure node-name fields to match any GLB vehicle hierarchy.
    /// </summary>
    public class VehicleVisualController : GameBehaviour
    {
        /// <summary>Child node name for the steering wheel pivot.</summary>
        [SerializeField] public string SteeringWheelNode = "SteeringWheel_Pivot";
        /// <summary>Child node name for the front-left steering pivot.</summary>
        [SerializeField] public string WheelFLSteerNode = "FrontLeft_SteeringPivot";
        /// <summary>Child node name for the front-right steering pivot.</summary>
        [SerializeField] public string WheelFRSteerNode = "FrontRight_SteeringPivot";
        /// <summary>Child node name for the front-left spinning wheel node.</summary>
        [SerializeField] public string WheelFLSpinNode = "FrontLeft_WheelSpin";
        /// <summary>Child node name for the front-right spinning wheel node.</summary>
        [SerializeField] public string WheelFRSpinNode = "FrontRight_WheelSpin";
        /// <summary>Child node name for the rear-left spinning wheel node.</summary>
        [SerializeField] public string WheelRLSpinNode = "RearLeft_WheelSpin";
        /// <summary>Child node name for the rear-right spinning wheel node.</summary>
        [SerializeField] public string WheelRRSpinNode = "RearRight_WheelSpin";
        /// <summary>Child node name for the front-left suspension pivot.</summary>
        [SerializeField] public string SuspensionFLNode = "Suspension_FL_Pivot";
        /// <summary>Child node name for the front-right suspension pivot.</summary>
        [SerializeField] public string SuspensionFRNode = "Suspension_FR_Pivot";
        /// <summary>Child node name for the rear-left suspension pivot.</summary>
        [SerializeField] public string SuspensionRLNode = "Suspension_RL_Pivot";
        /// <summary>Child node name for the rear-right suspension pivot.</summary>
        [SerializeField] public string SuspensionRRNode = "Suspension_RR_Pivot";
        /// <summary>Child node name for the left door hinge pivot.</summary>
        [SerializeField] public string LeftDoorNode = "Door_Left_Pivot";
        /// <summary>Child node name for the right door hinge pivot.</summary>
        [SerializeField] public string RightDoorNode = "Door_Right_Pivot";
        /// <summary>Child node name for the bonnet/hood hinge pivot.</summary>
        [SerializeField] public string BonnetNode = "Bonnet_Pivot";
        /// <summary>Child node name for the boot/trunk hinge pivot.</summary>
        [SerializeField] public string BootNode = "Boot_Pivot";
        /// <summary>Child node name for the accelerator pedal pivot.</summary>
        [SerializeField] public string AcceleratorPedalNode = "Pedal_Accelerator_Pivot";
        /// <summary>Child node name for the brake pedal pivot.</summary>
        [SerializeField] public string BrakePedalNode = "Pedal_Brake_Pivot";
        /// <summary>Child node name for the gear selector lever pivot.</summary>
        [SerializeField] public string GearLeverNode = "GearSelector_Pivot";
        /// <summary>Child node name for the speedometer needle pivot.</summary>
        [SerializeField] public string SpeedometerNeedleNode = "Speedometer_Needle";
        /// <summary>Child node name for the tachometer needle pivot.</summary>
        [SerializeField] public string TachometerNeedleNode = "Tachometer_Needle";

        /// <summary>Speed value in km/h mapped to full speedometer deflection.</summary>
        [SerializeField] public float MaxSpeedKmh = 240f;
        /// <summary>Engine RPM mapped to full tachometer deflection.</summary>
        [SerializeField] public float MaxEngineRpm = 8000f;
        /// <summary>Maximum steering wheel rotation angle in degrees each direction.</summary>
        [SerializeField] public float SteeringWheelMaxDeg = 360f;
        /// <summary>Maximum opening angle for doors in degrees.</summary>
        [SerializeField] public float DoorOpenDeg = 68f;
        /// <summary>Maximum opening angle for the bonnet in degrees.</summary>
        [SerializeField] public float BonnetOpenDeg = 60f;
        /// <summary>Maximum opening angle for the boot in degrees.</summary>
        [SerializeField] public float BootOpenDeg = 58f;
        /// <summary>When <c>true</c>, polls <see cref="Vehicle.GetTelemetry"/> automatically during <see cref="Update"/>.</summary>
        [SerializeField] public bool AutoReadVehicleTelemetry = true;

        /// <summary>Normalized steering input target (<c>-1..1</c>).</summary>
        public float SteeringInput;
        /// <summary>Normalized throttle input target (<c>0..1</c>).</summary>
        public float ThrottleInput;
        /// <summary>Normalized brake input target (<c>0..1</c>).</summary>
        public float BrakeInput;
        /// <summary>Displayed vehicle speed in km/h.</summary>
        public float VehicleSpeedKmh;
        /// <summary>Displayed engine speed in RPM.</summary>
        public float EngineRpm;
        /// <summary>Active gear index (default <c>1</c>).</summary>
        public int Gear = 1;
        /// <summary>Normalized left door opening target (<c>0..1</c>).</summary>
        public float LeftDoorTarget;
        /// <summary>Normalized right door opening target (<c>0..1</c>).</summary>
        public float RightDoorTarget;
        /// <summary>Normalized bonnet opening target (<c>0..1</c>).</summary>
        public float BonnetTarget;
        /// <summary>Normalized boot opening target (<c>0..1</c>).</summary>
        public float BootTarget;
        /// <summary>Headlight toggle state.</summary>
        public bool HeadlightState;
        /// <summary>Active turn-signal or hazard mode.</summary>
        public VehicleIndicatorMode IndicatorState;

        private VehiclePartRig steeringWheel;
        private VehiclePartRig steerFL, steerFR;
        private VehiclePartRig spinFL, spinFR, spinRL, spinRR;
        private VehiclePartRig suspFL, suspFR, suspRL, suspRR;
        private VehiclePartRig leftDoor, rightDoor, bonnet, boot;
        private VehiclePartRig accelPedal, brakePedal, gearLever;
        private VehiclePartRig speedNeedle, tachNeedle;
        private bool bound;

        /// <summary>Sets the left door target to open (<c>1.0</c>).</summary>
        public void OpenLeftDoor() => LeftDoorTarget = 1f;
        /// <summary>Sets the left door target to closed (<c>0.0</c>).</summary>
        public void CloseLeftDoor() => LeftDoorTarget = 0f;
        /// <summary>Sets the right door target to open (<c>1.0</c>).</summary>
        public void OpenRightDoor() => RightDoorTarget = 1f;
        /// <summary>Sets the right door target to closed (<c>0.0</c>).</summary>
        public void CloseRightDoor() => RightDoorTarget = 0f;
        /// <summary>Sets the bonnet target to open (<c>1.0</c>).</summary>
        public void OpenBonnet() => BonnetTarget = 1f;
        /// <summary>Sets the bonnet target to closed (<c>0.0</c>).</summary>
        public void CloseBonnet() => BonnetTarget = 0f;
        /// <summary>Sets the boot target to open (<c>1.0</c>).</summary>
        public void OpenBoot() => BootTarget = 1f;
        /// <summary>Sets the boot target to closed (<c>0.0</c>).</summary>
        public void CloseBoot() => BootTarget = 0f;

        /// <summary>Sets the headlight state.</summary>
        /// <param name="on"><c>true</c> to turn headlights on.</param>
        public void SetHeadlights(bool on) => HeadlightState = on;

        /// <summary>Sets the active indicator or hazard mode.</summary>
        /// <param name="mode">Desired indicator mode.</param>
        public void SetIndicators(VehicleIndicatorMode mode) => IndicatorState = mode;

        /// <summary>Binds all configured child node names under <see cref="GameBehaviour.Entity"/>.</summary>
        public void BindParts()
        {
            if (!Entity.IsValid) return;
            steeringWheel.Bind(Entity, SteeringWheelNode, new Vec3(0f, 0f, -1f), -SteeringWheelMaxDeg, SteeringWheelMaxDeg, 14f);
            steerFL.Bind(Entity, WheelFLSteerNode, Vec3.Up, -32f, 32f, 12f);
            steerFR.Bind(Entity, WheelFRSteerNode, Vec3.Up, -32f, 32f, 12f);
            spinFL.Bind(Entity, WheelFLSpinNode, Vec3.Right, 0f, 360f, 0f);
            spinFR.Bind(Entity, WheelFRSpinNode, Vec3.Right, 0f, 360f, 0f);
            spinRL.Bind(Entity, WheelRLSpinNode, Vec3.Right, 0f, 360f, 0f);
            spinRR.Bind(Entity, WheelRRSpinNode, Vec3.Right, 0f, 360f, 0f);
            suspFL.Bind(Entity, SuspensionFLNode, Vec3.Up, -0.14f, 0.16f, 16f, VehiclePartMotion.Translate);
            suspFR.Bind(Entity, SuspensionFRNode, Vec3.Up, -0.14f, 0.16f, 16f, VehiclePartMotion.Translate);
            suspRL.Bind(Entity, SuspensionRLNode, Vec3.Up, -0.14f, 0.16f, 16f, VehiclePartMotion.Translate);
            suspRR.Bind(Entity, SuspensionRRNode, Vec3.Up, -0.14f, 0.16f, 16f, VehiclePartMotion.Translate);
            leftDoor.Bind(Entity, LeftDoorNode, Vec3.Up, 0f, DoorOpenDeg, 95f, VehiclePartMotion.Rotate, false, true);
            rightDoor.Bind(Entity, RightDoorNode, Vec3.Up, 0f, DoorOpenDeg, 95f, VehiclePartMotion.Rotate, false, false);
            bonnet.Bind(Entity, BonnetNode, Vec3.Right, 0f, BonnetOpenDeg, 80f, VehiclePartMotion.Rotate, false, false);
            boot.Bind(Entity, BootNode, Vec3.Right, 0f, BootOpenDeg, 80f, VehiclePartMotion.Rotate, false, true);
            accelPedal.Bind(Entity, AcceleratorPedalNode, Vec3.Right, 0f, 22f, 18f);
            brakePedal.Bind(Entity, BrakePedalNode, Vec3.Right, 0f, 20f, 18f);
            gearLever.Bind(Entity, GearLeverNode, Vec3.Right, -18f, 18f, 16f);
            speedNeedle.Bind(Entity, SpeedometerNeedleNode, new Vec3(0f, 0f, -1f), -135f, 135f, 10f, VehiclePartMotion.Rotate, true, false, -135f);
            tachNeedle.Bind(Entity, TachometerNeedleNode, new Vec3(0f, 0f, -1f), -135f, 135f, 14f, VehiclePartMotion.Rotate, true, false, -135f);
            bound = true;
        }

        /// <inheritdoc/>
        public override void Start()
        {
            BindParts();
        }

        /// <inheritdoc/>
        public override void Update(float deltaTime)
        {
            if (!bound) BindParts();
            if (!bound) return;

            if (AutoReadVehicleTelemetry && Vehicle.GetTelemetry(Entity, out VehicleTelemetryData t))
            {
                VehicleSpeedKmh = MathF.Abs(t.SpeedKmh);
                EngineRpm = MathF.Max(0f, t.EngineRpm);
                Gear = t.CurrentGear;
                ThrottleInput = Math.Clamp(t.Throttle, 0f, 1f);
                BrakeInput = Math.Clamp(t.Brake, 0f, 1f);
                SteeringInput = Math.Clamp(t.SteerAngleDeg / 32f, -1f, 1f);

                steerFL.UpdateTarget(t.WheelFL.SteerAngleDeg, deltaTime);
                steerFR.UpdateTarget(t.WheelFR.SteerAngleDeg, deltaTime);
                spinFL.SetDirectAngle(t.WheelFL.SpinAngleDeg);
                spinFR.SetDirectAngle(t.WheelFR.SpinAngleDeg);
                spinRL.SetDirectAngle(t.WheelRL.SpinAngleDeg);
                spinRR.SetDirectAngle(t.WheelRR.SpinAngleDeg);
                suspFL.UpdateTarget(t.WheelFL.Compression, deltaTime);
                suspFR.UpdateTarget(t.WheelFR.Compression, deltaTime);
                suspRL.UpdateTarget(t.WheelRL.Compression, deltaTime);
                suspRR.UpdateTarget(t.WheelRR.Compression, deltaTime);
            }
            else
            {
                float steerDeg = Math.Clamp(SteeringInput, -1f, 1f) * 30f;
                steerFL.UpdateTarget(steerDeg, deltaTime);
                steerFR.UpdateTarget(steerDeg, deltaTime);
            }

            steeringWheel.UpdateTarget(Math.Clamp(SteeringInput, -1f, 1f) * SteeringWheelMaxDeg, deltaTime);
            leftDoor.UpdateTarget(Math.Clamp(LeftDoorTarget, 0f, 1f) * DoorOpenDeg, deltaTime);
            rightDoor.UpdateTarget(Math.Clamp(RightDoorTarget, 0f, 1f) * DoorOpenDeg, deltaTime);
            bonnet.UpdateTarget(Math.Clamp(BonnetTarget, 0f, 1f) * BonnetOpenDeg, deltaTime);
            boot.UpdateTarget(Math.Clamp(BootTarget, 0f, 1f) * BootOpenDeg, deltaTime);
            accelPedal.UpdateTarget(Math.Clamp(ThrottleInput, 0f, 1f) * 22f, deltaTime);
            brakePedal.UpdateTarget(Math.Clamp(BrakeInput, 0f, 1f) * 20f, deltaTime);
            gearLever.UpdateTarget(Gear == 0 ? -16f : (Gear == 1 ? 0f : ((Gear % 2 == 0) ? 12f : -12f)), deltaTime);

            float spdFrac = Math.Clamp(VehicleSpeedKmh / Math.Max(1f, MaxSpeedKmh), 0f, 1f);
            float rpmFrac = Math.Clamp(EngineRpm / Math.Max(100f, MaxEngineRpm), 0f, 1f);
            speedNeedle.UpdateTarget(-135f + 270f * spdFrac, deltaTime);
            tachNeedle.UpdateTarget(-135f + 270f * rpmFrac, deltaTime);
        }
    }
}
