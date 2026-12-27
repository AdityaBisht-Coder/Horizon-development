using Horizon.Core;

namespace SkyCollectorCS
{
    public class GameManager : GameBehaviour
    {
        [SerializeField] public int Score = 0;
        [SerializeField] public int CoinsRemaining = 0;
        [SerializeField] public int Lives = 3;
        [SerializeField] public bool HasWon = false;
        [SerializeField] public bool IsGameOver = false;

        public override void Start()
        {
            Score = 0;
            Lives = 3;
            HasWon = false;
            IsGameOver = false;
            CoinsRemaining = Scene.FindAllByTag("coin").Length;
            Debug.Log($"SkyCollectorCS GameManager started! Coins to collect: {CoinsRemaining}");
        }

        public void AddCoinScore(int points)
        {
            if (HasWon || IsGameOver) return;
            Score += points;
            if (CoinsRemaining > 0) CoinsRemaining--;
            Audio.Play("coin", 0.75f);
            Debug.Log($"Collected coin! Score: {Score} | Remaining: {CoinsRemaining}");

            if (CoinsRemaining <= 0)
            {
                HasWon = true;
                Audio.Play("win", 0.85f);
                Debug.Log("VICTORY (C#)! All coins collected!");
            }
        }

        public void DamagePlayer()
        {
            if (HasWon || IsGameOver) return;
            Lives--;
            Audio.Play("hit", 0.8f);
            if (Lives <= 0)
            {
                IsGameOver = true;
                Audio.Play("lose", 0.85f);
                Debug.LogWarning("GAME OVER (C#)!");
            }
            else
            {
                Debug.LogWarning($"Player hit! Lives remaining: {Lives}");
            }
        }
    }
}
