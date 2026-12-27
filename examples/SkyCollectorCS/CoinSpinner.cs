using Horizon.Core;

namespace SkyCollectorCS
{
    public class CoinSpinner : GameBehaviour
    {
        [SerializeField] public float SpinSpeed = 115.0f;
        [SerializeField] public int ScoreValue = 100;

        private bool collected;
        private GameManager gameManager;

        public override void Start()
        {
            var managerEntity = Scene.FindByName("GameManager");
            if (managerEntity.IsValid)
            {
                gameManager = managerEntity.GetComponent<GameManager>();
            }
        }

        public override void Update(float deltaTime)
        {
            if (collected) return;
            Transform.Rotate(new Vec3(0f, SpinSpeed * deltaTime, 0f));
        }

        public override void OnTriggerEnter(Entity other)
        {
            if (collected || other.Tag != "player") return;
            collected = true;
            Entity self = Entity;
            self.IsVisible = false;
            gameManager?.AddCoinScore(ScoreValue);
        }
    }
}
