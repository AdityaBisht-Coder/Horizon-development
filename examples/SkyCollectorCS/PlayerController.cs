using Horizon.Core;

namespace SkyCollectorCS
{
    public class PlayerController : GameBehaviour
    {
        [SerializeField] public float MoveSpeed = 7.0f;
        [SerializeField] public float JumpForce = 8.4f;
        [SerializeField] public Vec3 SpawnPoint = new Vec3(0f, 1.4f, 5.5f);

        private GameManager gameManager;
        private float hitCooldown;

        public override void Start()
        {
            var managerEntity = Scene.FindByName("GameManager");
            if (managerEntity.IsValid)
            {
                gameManager = managerEntity.GetComponent<GameManager>();
            }
            Debug.Log($"PlayerController ready on {Entity.Name} (Speed={MoveSpeed})");
        }

        public override void Update(float deltaTime)
        {
            if (hitCooldown > 0f)
            {
                hitCooldown -= deltaTime;
            }

            Vec3 dir = Vec3.Zero;
            if (Input.GetKey(KeyCode.W) || Input.GetKey(KeyCode.Up)) dir.Z -= 1f;
            if (Input.GetKey(KeyCode.S) || Input.GetKey(KeyCode.Down)) dir.Z += 1f;
            if (Input.GetKey(KeyCode.A) || Input.GetKey(KeyCode.Left)) dir.X -= 1f;
            if (Input.GetKey(KeyCode.D) || Input.GetKey(KeyCode.Right)) dir.X += 1f;

            Vec3 vel = Entity.Physics.Velocity;
            if (dir.LengthSquared > 0f)
            {
                dir = dir.Normalized;
                vel.X = dir.X * MoveSpeed;
                vel.Z = dir.Z * MoveSpeed;
            }
            else
            {
                vel.X *= 0.85f;
                vel.Z *= 0.85f;
            }

            if (Input.GetKeyDown(KeyCode.Space) && Entity.Physics.IsGrounded)
            {
                vel.Y = JumpForce;
                Audio.Play("jump", 0.65f);
            }

            Entity.Physics.Velocity = vel;

            if (Transform.Position.Y < -6.0f)
            {
                RespawnAndDamage();
            }
        }

        public override void OnTriggerEnter(Entity other)
        {
            if (other.Tag == "hazard" && hitCooldown <= 0f)
            {
                RespawnAndDamage();
            }
        }

        private void RespawnAndDamage()
        {
            hitCooldown = 1.0f;
            Transform.Position = SpawnPoint;
            Entity.Physics.Velocity = Vec3.Zero;
            gameManager?.DamagePlayer();
        }
    }
}
