#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace DreamBox
{
    // Phase 17A: runtime-only enemies. No SDL dependency, making movement,
    // health, and attack rules independently testable in CTest.
    struct EnemyRect
    {
        float x = 0, y = 0, w = 0, h = 0;
    };

    enum class EnemyFacing { Down, Up, Left, Right };

    struct SlimeEnemy
    {
        std::uint64_t sourceObjectId = 0;
        float x = 0.0f; // center in world pixels
        float y = 0.0f;
        float size = 27.0f;
        int health = 60;
        float attackCooldown = 0.0f;
        float hurtFlash = 0.0f;
        float deathTime = 0.0f;
        float animationTime = 0.0f;
        float rootRemaining = 0.0f; // Phase 17G: temporary crystal immobilization
        std::array<std::uint64_t, 3> spellHitTokens{};

        bool Alive() const noexcept { return health > 0; }
        EnemyRect Bounds() const noexcept
        {
            return {x - size * 0.5f, y - size * 0.5f, size, size};
        }
    };

    class EnemySystem final
    {
    public:
        static constexpr int SlimeMaxHealth = 60;
        static constexpr int SwordDamage = 25;
        static constexpr int FireDamage = 23;
        static constexpr int FrostDamage = 17;
        static constexpr int LightningDamage = 21;
        static constexpr int ContactDamage = 8;
        static constexpr float SlimeSpeed = 67.0f;
        static constexpr float SightRange = 224.0f;
        static constexpr float AttackRange = 34.0f;
        static constexpr float ContactCooldown = 1.25f;

        static EnemySystem& Session()
        {
            static EnemySystem instance;
            return instance;
        }

        void Reset()
        {
            m_enemies.clear();
            m_spellToken = 0;
        }

        bool SpawnSlime(std::uint64_t sourceId, int cellX, int cellY,
                        float cellSize)
        {
            if (sourceId == 0 || cellSize <= 0.0f) return false;
            for (const auto& e : m_enemies)
                if (e.sourceObjectId == sourceId) return false;
            SlimeEnemy enemy;
            enemy.sourceObjectId = sourceId;
            enemy.x = (static_cast<float>(cellX) + 0.5f) * cellSize;
            enemy.y = (static_cast<float>(cellY) + 0.5f) * cellSize;
            enemy.size = cellSize * 0.78f;
            m_enemies.push_back(enemy);
            return true;
        }

        const std::vector<SlimeEnemy>& Enemies() const noexcept { return m_enemies; }
        std::size_t AliveCount() const noexcept
        {
            return static_cast<std::size_t>(std::count_if(
                m_enemies.begin(), m_enemies.end(),
                [](const SlimeEnemy& enemy){ return enemy.Alive(); }));
        }

        // A successful spell cast gets its own attack identity. Each projectile
        // may damage an enemy only once, even across multiple blast frames.
        void BeginSpellCast()
        {
            ++m_spellToken;
            if (m_spellToken == 0) ++m_spellToken;
        }

        // Ignore defeated slimes for projectile collision. A projectile that
        // touches a living slime transitions to its existing impact animation.
        bool BlocksProjectile(const EnemyRect& rect) const
        {
            for (const auto& enemy : m_enemies)
                if (enemy.Alive() && Overlaps(rect, enemy.Bounds())) return true;
            return false;
        }

        // Enemy contact and pursuit. 'blocked' must check walls and solid props;
        // 'damagePlayer' uses the existing PlayerVitals system.
        template <class Blocked, class DamagePlayer>
        void Update(float deltaTime, const EnemyRect& player,
                    Blocked&& blocked, DamagePlayer&& damagePlayer)
        {
            if (deltaTime <= 0.0f) return;
            const float dt = std::min(deltaTime, 0.10f);
            const float px = player.x + player.w * 0.5f;
            const float py = player.y + player.h * 0.5f;
            for (auto& enemy : m_enemies)
            {
                enemy.hurtFlash = std::max(0.0f, enemy.hurtFlash - dt);
                enemy.animationTime += dt;
                if (!enemy.Alive())
                {
                    enemy.deathTime += dt;
                    continue;
                }
                enemy.attackCooldown = std::max(0.0f, enemy.attackCooldown - dt);
                const bool rooted = enemy.rootRemaining > 0.0f;
                enemy.rootRemaining = std::max(0.0f, enemy.rootRemaining - dt);
                const float dx = px - enemy.x, dy = py - enemy.y;
                const float distance = std::sqrt(dx * dx + dy * dy);
                if (distance > SightRange || distance < 0.001f) continue;

                if (distance > AttackRange && !rooted)
                {
                    const float step = std::min(SlimeSpeed * dt,
                        std::max(0.0f, distance - AttackRange + 1.0f));
                    const float moveX = dx / distance * step;
                    const float moveY = dy / distance * step;
                    const float oldX = enemy.x;
                    enemy.x += moveX;
                    if (blocked(enemy.Bounds())) enemy.x = oldX;
                    const float oldY = enemy.y;
                    enemy.y += moveY;
                    if (blocked(enemy.Bounds())) enemy.y = oldY;
                }

                const float afterX = px - enemy.x, afterY = py - enemy.y;
                if (afterX * afterX + afterY * afterY <= AttackRange * AttackRange &&
                    enemy.attackCooldown <= 0.0f)
                {
                    if (damagePlayer(ContactDamage))
                        enemy.attackCooldown = ContactCooldown;
                }
            }
        }

        // Freeze only living enemies already inside the target field.
        // Rooting stops pursuit, not their existing contact-attack logic.
        int RootInArea(float x, float y, float radius, float seconds)
        {
            if (radius <= 0.0f || seconds <= 0.0f) return 0;
            int affected = 0;
            for (auto& enemy : m_enemies)
            {
                const float dx = enemy.x-x, dy = enemy.y-y;
                const float reach = radius + enemy.size * 0.35f;
                if (enemy.Alive() && dx*dx + dy*dy <= reach*reach)
                {
                    enemy.rootRemaining = std::max(enemy.rootRemaining, seconds);
                    ++affected;
                }
            }
            return affected;
        }

        struct ChainPoint { float x = 0, y = 0; };
        struct ChainResult
        {
            std::array<ChainPoint, 5> points{};
            int count = 0;
        };

        // Acquire the closest Slime to the cursor, then jump to each nearest
        // NEW living Slime in range. Each enemy is damaged at most once per
        // cast, and the returned points drive the visible lightning arcs.
        ChainResult ChainDamage(float x, float y, float acquireRadius,
                                float jumpRange, int maxTargets, int baseDamage)
        {
            ChainResult result{};
            if (acquireRadius <= 0 || jumpRange <= 0 || baseDamage <= 0 ||
                maxTargets <= 0) return result;
            const int limit = std::min(maxTargets,
                static_cast<int>(result.points.size()));
            std::vector<bool> struck(m_enemies.size(), false);
            float px = x, py = y;
            float maxDistance = acquireRadius;
            for (int hop = 0; hop < limit; ++hop)
            {
                std::size_t nearest = m_enemies.size();
                float closestSq = maxDistance * maxDistance;
                for (std::size_t i = 0; i < m_enemies.size(); ++i)
                {
                    const auto& e = m_enemies[i];
                    if (!e.Alive() || struck[i]) continue;
                    const float dx = e.x-px, dy = e.y-py;
                    const float sq = dx*dx + dy*dy;
                    if (sq <= closestSq)
                    {
                        nearest = i;
                        closestSq = sq;
                    }
                }
                if (nearest == m_enemies.size()) break;
                auto& enemy = m_enemies[nearest];
                struck[nearest] = true;
                px = enemy.x;
                py = enemy.y;
                result.points[result.count++] = {px,py};
                // Damage decreases slightly with distance through the chain.
                const int damage = std::max(1,
                    baseDamage * (100 - 15 * hop) / 100);
                Hurt(enemy, damage);
                maxDistance = jumpRange;
            }
            return result;
        }

        // One sword hit per successful swing, using a short forward arc.
        // The character's current facing is the authoritative orientation.
        int SwordStrike(const EnemyRect& player, EnemyFacing facing)
        {
            const float cx = player.x + player.w * 0.5f;
            const float cy = player.y + player.h * 0.5f;
            int hits = 0;
            for (auto& enemy : m_enemies)
            {
                if (!enemy.Alive()) continue;
                const float dx = enemy.x - cx, dy = enemy.y - cy;
                const float forward = facing == EnemyFacing::Right ? dx :
                    facing == EnemyFacing::Left ? -dx :
                    facing == EnemyFacing::Down ? dy : -dy;
                const float sideways = facing == EnemyFacing::Left ||
                    facing == EnemyFacing::Right ? std::abs(dy) : std::abs(dx);
                if (forward >= -4.0f && forward <= 67.0f && sideways <= 32.0f)
                {
                    Hurt(enemy, SwordDamage);
                    ++hits;
                }
            }
            return hits;
        }

        // Hit a novel shape (cone/nova/arc) with the same once-per-cast token
        // already used for projectile explosion area checks. The predicate
        // receives the Slime's center and approximate hit radius.
        template<class Contains>
        int SpellShapeDamage(int damage, Contains&& contains)
        {
            if (m_spellToken == 0 || damage <= 0) return 0;
            int hits = 0;
            for (auto& enemy : m_enemies)
            {
                if (!enemy.Alive() || enemy.spellHitTokens[0] == m_spellToken)
                    continue;
                if (!contains(enemy.x, enemy.y, enemy.size * 0.35f))
                    continue;
                enemy.spellHitTokens[0] = m_spellToken;
                Hurt(enemy, damage);
                ++hits;
            }
            return hits;
        }

        // Every area check may be repeated each frame as an explosion expands.
        // Hit tokens prevent a single projectile from damaging an enemy twice.
        int SpellAreaDamage(float x, float y, float radius,
                            int damage, int projectileIndex)
        {
            if (m_spellToken == 0 || damage <= 0 || radius <= 0.0f ||
                projectileIndex < 0 || projectileIndex >= 3) return 0;
            int hits = 0;
            for (auto& enemy : m_enemies)
            {
                if (!enemy.Alive() ||
                    enemy.spellHitTokens[projectileIndex] == m_spellToken) continue;
                const float dx = enemy.x - x, dy = enemy.y - y;
                const float reach = radius + enemy.size * 0.35f;
                if (dx * dx + dy * dy <= reach * reach)
                {
                    enemy.spellHitTokens[projectileIndex] = m_spellToken;
                    Hurt(enemy, damage);
                    ++hits;
                }
            }
            return hits;
        }

    private:
        static bool Overlaps(const EnemyRect& a, const EnemyRect& b)
        {
            return a.x < b.x + b.w && a.x + a.w > b.x &&
                a.y < b.y + b.h && a.y + a.h > b.y;
        }
        static void Hurt(SlimeEnemy& enemy, int damage)
        {
            enemy.health = std::max(0, enemy.health - damage);
            enemy.hurtFlash = 0.20f;
            if (enemy.health == 0) enemy.deathTime = 0.0f;
        }
        std::vector<SlimeEnemy> m_enemies;
        std::uint64_t m_spellToken = 0;
    };
}
