using System;

namespace Horizon.Core
{
    public enum VehicleIndicatorMode
    {
        Off = 0,
        Left = 1,
        Right = 2,
        Hazard = 3
    }

    public enum VehiclePartMotion
    {
        Rotate = 0,
        Translate = 1
    }

    /// <summary>
    /// Cached, rest-pose-anchored animated vehicle node binding.
    /// Zero heap allocations and zero hierarchy searches during Update().
    /// Safe when optional nodes are missing or destroyed.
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

        public bool IsValid => valid && entityId != 0;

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

        public void Unbind()
        {
            entityId = 0;
            valid = false;
        }

        public void ResetToRest()
        {
            if (!IsValid) return;
            var e = new Entity(entityId);
            if (!e.IsValid) { valid = false; return; }
            e.Transform.Position = restPosition;
            e.Transform.Rotation = restRotationDeg;
            currentValue = Math.Clamp(0f, minValue, maxValue);
        }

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
    /// Reusable, zero-ABI-break C# vehicle animation controller built on Horizon ABI v3/v4.
    /// Consumes telemetry from Vehicle.GetTelemetry() (never computes physics itself).
    /// Subclass or attach directly and configure node names matching any GLB asset.
    /// </summary>
    public class VehicleVisualController : GameBehaviour
    {
        [SerializeField] public string SteeringWheelNode = "SteeringWheel_Pivot";
        [SerializeField] public string WheelFLSteerNode = "FrontLeft_SteeringPivot";
        [SerializeField] public string WheelFRSteerNode = "FrontRight_SteeringPivot";
        [SerializeField] public string WheelFLSpinNode = "FrontLeft_WheelSpin";
        [SerializeField] public string WheelFRSpinNode = "FrontRight_WheelSpin";
        [SerializeField] public string WheelRLSpinNode = "RearLeft_WheelSpin";
        [SerializeField] public string WheelRRSpinNode = "RearRight_WheelSpin";
        [SerializeField] public string SuspensionFLNode = "Suspension_FL_Pivot";
        [SerializeField] public string SuspensionFRNode = "Suspension_FR_Pivot";
        [SerializeField] public string SuspensionRLNode = "Suspension_RL_Pivot";
        [SerializeField] public string SuspensionRRNode = "Suspension_RR_Pivot";
        [SerializeField] public string LeftDoorNode = "Door_Left_Pivot";
        [SerializeField] public string RightDoorNode = "Door_Right_Pivot";
        [SerializeField] public string BonnetNode = "Bonnet_Pivot";
        [SerializeField] public string BootNode = "Boot_Pivot";
        [SerializeField] public string AcceleratorPedalNode = "Pedal_Accelerator_Pivot";
        [SerializeField] public string BrakePedalNode = "Pedal_Brake_Pivot";
        [SerializeField] public string GearLeverNode = "GearSelector_Pivot";
        [SerializeField] public string SpeedometerNeedleNode = "Speedometer_Needle";
        [SerializeField] public string TachometerNeedleNode = "Tachometer_Needle";

        [SerializeField] public float MaxSpeedKmh = 240f;
        [SerializeField] public float MaxEngineRpm = 8000f;
        [SerializeField] public float SteeringWheelMaxDeg = 360f;
        [SerializeField] public float DoorOpenDeg = 68f;
        [SerializeField] public float BonnetOpenDeg = 60f;
        [SerializeField] public float BootOpenDeg = 58f;
        [SerializeField] public bool AutoReadVehicleTelemetry = true;

        // Public animation targets (drivable directly from gameplay scripts or AI)
        public float SteeringInput;
        public float ThrottleInput;
        public float BrakeInput;
        public float VehicleSpeedKmh;
        public float EngineRpm;
        public int Gear = 1;
        public float LeftDoorTarget;
        public float RightDoorTarget;
        public float BonnetTarget;
        public float BootTarget;
        public bool HeadlightState;
        public VehicleIndicatorMode IndicatorState;

        private VehiclePartRig steeringWheel;
        private VehiclePartRig steerFL, steerFR;
        private VehiclePartRig spinFL, spinFR, spinRL, spinRR;
        private VehiclePartRig suspFL, suspFR, suspRL, suspRR;
        private VehiclePartRig leftDoor, rightDoor, bonnet, boot;
        private VehiclePartRig accelPedal, brakePedal, gearLever;
        private VehiclePartRig speedNeedle, tachNeedle;
        private bool bound;

        public void OpenLeftDoor() => LeftDoorTarget = 1f;
        public void CloseLeftDoor() => LeftDoorTarget = 0f;
        public void OpenRightDoor() => RightDoorTarget = 1f;
        public void CloseRightDoor() => RightDoorTarget = 0f;
        public void OpenBonnet() => BonnetTarget = 1f;
        public void CloseBonnet() => BonnetTarget = 0f;
        public void OpenBoot() => BootTarget = 1f;
        public void CloseBoot() => BootTarget = 0f;
        public void SetHeadlights(bool on) => HeadlightState = on;
        public void SetIndicators(VehicleIndicatorMode mode) => IndicatorState = mode;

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

        public override void Start()
        {
            BindParts();
        }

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
