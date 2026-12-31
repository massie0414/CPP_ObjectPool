#pragma once

// 弾を撃つ側の処理 (自機、敵、当たり判定)
//
// 座標はステージの左上が (0, 0) で、Xが右、Yが下に向かって増えます。

#include "BulletPool.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace Game
{
    constexpr float kStageWidth = 520.0f;
    constexpr float kStageHeight = 512.0f;
    constexpr float kPlayerY = 460.0f;
    constexpr float kPlayerSpeed = 280.0f;
    constexpr float kBulletRadius = 10.0f;
    constexpr float kEnemyRadius = 20.0f;
    constexpr float kEnemyRespawnTime = 1.2f;
    constexpr float kPi = 3.14159265f;

    enum class ShotType
    {
        Single,   // 通常弾
        ThreeWay, // 3方向弾
        Ring,     // 全方位弾。遅い弾を大量に撃つので、プールが満杯になる
    };

    struct Input
    {
        bool left = false;
        bool right = false;
        bool fire = false;
    };

    struct Enemy
    {
        float x = 0.0f;
        float y = 0.0f;
        float respawnTime = 0.0f; // 0より大きい間は倒れている

        bool IsAlive() const { return respawnTime <= 0.0f; }
    };

    class World
    {
    public:
        BulletPool pool;

        void Reset()
        {
            pool.Reset();
            m_playerX = kStageWidth * 0.5f;
            m_fireWait = 0.0f;
            m_ringAngle = 0.0f;
            m_time = 0.0f;
            m_spawnCount = 0;
            m_failCount = 0;
            m_enemies = {};
            MoveEnemies(0.0f);
        }

        void Update(const Input& input, ShotType shotType, float deltaTime)
        {
            m_time += deltaTime;

            const float direction = (input.right ? 1.0f : 0.0f) - (input.left ? 1.0f : 0.0f);
            m_playerX = std::clamp(m_playerX + direction * kPlayerSpeed * deltaTime, 24.0f, kStageWidth - 24.0f);

            MoveEnemies(deltaTime);
            pool.UpdateBullets(deltaTime);
            RecycleFinishedBullets();

            m_fireWait = std::max(m_fireWait - deltaTime, 0.0f);
            if (input.fire && m_fireWait <= 0.0f)
            {
                Fire(shotType);
            }
        }

        float GetPlayerX() const { return m_playerX; }
        const std::array<Enemy, 6>& GetEnemies() const { return m_enemies; }
        unsigned GetSpawnCount() const { return m_spawnCount; }
        unsigned GetFailCount() const { return m_failCount; }

    private:
        void MoveEnemies(float deltaTime)
        {
            for (std::size_t i = 0; i < m_enemies.size(); ++i)
            {
                Enemy& enemy = m_enemies[i];
                enemy.respawnTime = std::max(enemy.respawnTime - deltaTime, 0.0f);

                const std::size_t row = i / 3;
                const float swing = std::sin(m_time * 0.9f + static_cast<float>(row) * 2.0f) * 60.0f;
                enemy.x = 110.0f + static_cast<float>(i % 3) * 150.0f + swing;
                enemy.y = 80.0f + static_cast<float>(row) * 90.0f;
            }
        }

        // 敵に当たった弾と、画面外に出た弾を回収する
        void RecycleFinishedBullets()
        {
            const auto& bullets = pool.GetBullets();
            for (std::size_t i = 0; i < bullets.size(); ++i)
            {
                const Bullet& bullet = bullets[i];
                if (!bullet.active)
                {
                    continue;
                }

                if (HitEnemy(bullet))
                {
                    pool.Recycle(i, RecycleReason::Hit);
                }
                else if (bullet.x < -kBulletRadius || bullet.x > kStageWidth + kBulletRadius
                    || bullet.y < -kBulletRadius || bullet.y > kStageHeight + kBulletRadius)
                {
                    pool.Recycle(i, RecycleReason::OutOfArea);
                }
            }
        }

        bool HitEnemy(const Bullet& bullet)
        {
            constexpr float kHitDistance = kBulletRadius + kEnemyRadius;
            for (Enemy& enemy : m_enemies)
            {
                const float dx = bullet.x - enemy.x;
                const float dy = bullet.y - enemy.y;
                if (enemy.IsAlive() && dx * dx + dy * dy < kHitDistance * kHitDistance)
                {
                    enemy.respawnTime = kEnemyRespawnTime;
                    return true;
                }
            }
            return false;
        }

        void Fire(ShotType shotType)
        {
            switch (shotType)
            {
            case ShotType::Single:
                Shoot(-kPi * 0.5f, 460.0f);
                m_fireWait = 0.12f;
                break;

            case ShotType::ThreeWay:
                for (int i = -1; i <= 1; ++i)
                {
                    Shoot(-kPi * 0.5f + static_cast<float>(i) * 0.3f, 400.0f);
                }
                m_fireWait = 0.12f;
                break;

            case ShotType::Ring:
                constexpr int kRingCount = 24;
                for (int i = 0; i < kRingCount; ++i)
                {
                    Shoot(m_ringAngle + kPi * 2.0f * static_cast<float>(i) / kRingCount, 130.0f);
                }
                m_ringAngle += 0.11f;
                m_fireWait = 0.2f;
                break;
            }
        }

        void Shoot(float angle, float speed)
        {
            if (pool.SpawnBullet(m_playerX, kPlayerY - 24.0f, std::cos(angle) * speed, std::sin(angle) * speed))
            {
                ++m_spawnCount;
            }
            else
            {
                ++m_failCount; // 満杯。このサンプルでは、発射をあきらめて数だけ記録する
            }
        }

        std::array<Enemy, 6> m_enemies{};
        float m_playerX = 0.0f;
        float m_fireWait = 0.0f;
        float m_ringAngle = 0.0f;
        float m_time = 0.0f;
        unsigned m_spawnCount = 0;
        unsigned m_failCount = 0;
    };
}
