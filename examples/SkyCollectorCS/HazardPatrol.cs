using System;
using Horizon.Core;

namespace SkyCollectorCS
{
    public class HazardPatrol : GameBehaviour
    {
        [SerializeField] public float Amplitude = 4.2f;
        [SerializeField] public float Speed = 1.8f;
        [SerializeField] public float PhaseOffset = 0.0f;

        private Vec3 origin;

        public override void Awake()
        {
            origin = Transform.Position;
        }

        public override void Update(float deltaTime)
        {
            float offset = MathF.Sin(Time.ElapsedTime * Speed + PhaseOffset) * Amplitude;
            Transform.Position = new Vec3(origin.X + offset, origin.Y, origin.Z);
        }
    }
}
