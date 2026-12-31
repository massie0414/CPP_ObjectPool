#pragma once

// 弾のオブジェクトプール
//
// 128発分の領域を最初に用意し、使い終わった弾を回収して再利用します。
// 弾の発射と消滅で、new / delete は一度も呼びません。

#include <array>
#include <cstddef>
#include <functional>

namespace Game
{
    struct Bullet
    {
        bool active = false; // 使用中ならtrue
        float x = 0.0f;
        float y = 0.0f;
        float vx = 0.0f;
        float vy = 0.0f;
        float life = 0.0f; // 残りの寿命 (秒)
    };

    // 弾を回収した理由
    enum class RecycleReason
    {
        Hit,       // 命中
        OutOfArea, // 画面外
        LifeOver,  // 寿命切れ
    };

    class BulletPool
    {
    public:
        static constexpr std::size_t kCapacity = 128;
        static constexpr float kLifeTime = 2.0f;

        // 画面に表示するための通知。プールの動作には必要ありません。
        std::function<void(std::size_t index)> onSpawn;
        std::function<void(std::size_t index, RecycleReason reason)> onRecycle;

        // 空いている弾を先頭から探して発射する。全弾が使用中ならfalseを返す。
        bool SpawnBullet(float x, float y, float vx, float vy)
        {
            const std::size_t index = FindFree();
            if (index == kCapacity)
            {
                return false; // 全弾が使用中なので、今回は発射しない
            }

            // 全体を代入して、前回の発射で変わった値を残さない
            m_bullets[index] = Bullet{ true, x, y, vx, vy, kLifeTime };
            if (onSpawn)
            {
                onSpawn(index);
            }
            return true;
        }

        // 使用中の弾だけを動かし、寿命が切れた弾を回収する
        void UpdateBullets(float deltaTime)
        {
            for (std::size_t i = 0; i < kCapacity; ++i)
            {
                Bullet& bullet = m_bullets[i];
                if (!bullet.active)
                {
                    continue;
                }

                bullet.x += bullet.vx * deltaTime;
                bullet.y += bullet.vy * deltaTime;
                bullet.life -= deltaTime;

                if (bullet.life <= 0.0f)
                {
                    Recycle(i, RecycleReason::LifeOver);
                }
            }
        }

        // 弾を空きに戻す。領域は解放せず、次の発射で使う。
        void Recycle(std::size_t index, RecycleReason reason)
        {
            if (!m_bullets[index].active)
            {
                return; // 同じ弾を二重に回収しない
            }

            m_bullets[index].active = false;
            if (onRecycle)
            {
                onRecycle(index, reason);
            }
        }

        // 先頭から探して最初に見つかる空きの番号。空きがなければkCapacityを返す。
        std::size_t FindFree() const
        {
            for (std::size_t i = 0; i < kCapacity; ++i)
            {
                if (!m_bullets[i].active)
                {
                    return i;
                }
            }
            return kCapacity;
        }

        std::size_t CountActive() const
        {
            std::size_t count = 0;
            for (const Bullet& bullet : m_bullets)
            {
                count += bullet.active ? 1 : 0;
            }
            return count;
        }

        const std::array<Bullet, kCapacity>& GetBullets() const { return m_bullets; }

        void Reset() { m_bullets.fill(Bullet{}); }

    private:
        std::array<Bullet, kCapacity> m_bullets{};
    };
}
