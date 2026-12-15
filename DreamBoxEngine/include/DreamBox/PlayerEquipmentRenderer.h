#pragma once

// Phase 15I.2: procedural 16x16 equipment overlays animated in sync with
// SpriteAnimator's source-frame index, and a moving sword sharing the pose
// used by MeleeAttackController's swing trail. No texture files are needed.
// The canonical Items/ include path is used (no legacy forwarding headers).
#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/MeleeAttackController.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

#include <algorithm>
#include <cmath>

namespace DreamBox
{
    class PlayerEquipmentRenderer final
    {
    public:
        using Facing = MeleeAttackController::Facing;

        struct WalkPose
        {
            float bodyBob = 0.0f;  // source pixel movement applied to cap/vest
            float handBob = 0.0f;  // source pixel movement applied to held objects
            float handSway = 0.0f; // small horizontal arm sway
            float bootStep = 0.0f; // alternates left/right boot visibility
        };

        static bool HasSword(const EquipmentLoadout& gear)
        {
            return gear.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword;
        }
        static bool HasShield(const EquipmentLoadout& gear)
        {
            return gear.Equipped(EquipmentSlot::OffHand) == CatalogItemId::WoodenShield;
        }
        static bool HasCap(const EquipmentLoadout& gear)
        {
            return gear.Equipped(EquipmentSlot::Head) == CatalogItemId::LeatherCap;
        }
        static bool HasVest(const EquipmentLoadout& gear)
        {
            return gear.Equipped(EquipmentSlot::Chest) == CatalogItemId::LeatherVest;
        }
        static bool HasBoots(const EquipmentLoadout& gear)
        {
            return gear.Equipped(EquipmentSlot::Feet) == CatalogItemId::TravelerBoots;
        }

        // The player's animator exposes its source frame, not velocity.
        // Frame 0 is neutral; the other frames give subtle, deterministic
        // movement. No elapsed-time global state or floating sprite jitter.
        static WalkPose PoseForWalkFrame(int walkFrame)
        {
            switch ((walkFrame % 4 + 4) % 4)
            {
            case 1: return {-0.35f, -0.35f, -0.30f, 1.0f};
            case 2: return {0.0f, 0.0f, 0.0f, 0.0f};
            case 3: return {0.35f, 0.35f, 0.30f, -1.0f};
            default: return {};
            }
        }

        // Up-facing held equipment and the right-facing shield stay behind
        // the base player. For an up-facing swing, the moving blade stays
        // behind the character as well (otherwise it covers their head).
        static void RenderBehind(SDL_Renderer* renderer, const SDL_FRect& player,
            const EquipmentLoadout& gear, Facing facing, int walkFrame)
        {
            if (!Valid(renderer, player)) return;
            const WalkPose walk = PoseForWalkFrame(walkFrame);
            if (facing == Facing::Up)
            {
                if (HasShield(gear)) DrawShield(renderer, player, facing, walk);
                if (HasSword(gear))
                {
                    if (MeleeAttackController::IsSwinging())
                        DrawSwingSword(renderer, player);
                    else DrawRestingSword(renderer, player, facing, walk);
                }
            }
            else if (facing == Facing::Right && HasShield(gear))
            {
                DrawShield(renderer, player, facing, walk);
            }
        }

        // Worn items move together while walking. Held items occupy direction-
        // aware hand positions; the sword travels through the actual swing
        // rather than disappearing while a separate weapon is animated.
        static void RenderFront(SDL_Renderer* renderer, const SDL_FRect& player,
            const EquipmentLoadout& gear, Facing facing, int walkFrame)
        {
            if (!Valid(renderer, player)) return;
            const WalkPose walk = PoseForWalkFrame(walkFrame);
            if (HasBoots(gear)) DrawBoots(renderer, player, facing, walk);
            if (HasVest(gear)) DrawVest(renderer, player, facing, walk);
            if (HasCap(gear)) DrawCap(renderer, player, facing, walk);
            if (facing != Facing::Up)
            {
                if (facing != Facing::Right && HasShield(gear))
                    DrawShield(renderer, player, facing, walk);
                if (HasSword(gear))
                {
                    if (MeleeAttackController::IsSwinging())
                        DrawSwingSword(renderer, player);
                    else DrawRestingSword(renderer, player, facing, walk);
                }
            }
        }

        static SDL_FRect PixelRect(const SDL_FRect& player,
            float x, float y, float w, float h)
        {
            return SDL_FRect{player.x + (x / 16.0f) * player.w,
                player.y + (y / 16.0f) * player.h,
                (w / 16.0f) * player.w, (h / 16.0f) * player.h};
        }

    private:
        static bool Valid(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            return renderer && player.w > 0.0f && player.h > 0.0f;
        }

        static void Px(SDL_Renderer* renderer, const SDL_FRect& player,
            float x, float y, float w, float h,
            Uint8 r, Uint8 g, Uint8 b)
        {
            const SDL_FRect dest = PixelRect(player, x, y, w, h);
            SDL_SetRenderDrawColor(renderer, r, g, b, 255);
            SDL_RenderFillRect(renderer, &dest);
        }

        static void DrawCap(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, const WalkPose& walk)
        {
            const float b = walk.bodyBob;
            Px(renderer, player, 5, 1 + b, 6, 3, 60, 39, 28);
            Px(renderer, player, 6, 1 + b, 4, 2, 138, 88, 50);
            Px(renderer, player, 6, 2 + b, 1, 1, 180, 119, 65);
            Px(renderer, player, 5, 3 + b, 6, 1, 115, 73, 42);
            if (facing == Facing::Left)
            {
                Px(renderer, player, 3, 4 + b, 8, 1, 75, 48, 29);
                Px(renderer, player, 4, 4 + b, 6, 1, 171, 111, 61);
            }
            else if (facing == Facing::Right)
            {
                Px(renderer, player, 5, 4 + b, 8, 1, 75, 48, 29);
                Px(renderer, player, 6, 4 + b, 6, 1, 171, 111, 61);
            }
            else if (facing == Facing::Up)
            {
                Px(renderer, player, 4, 4 + b, 8, 1, 80, 52, 32);
                Px(renderer, player, 5, 4 + b, 6, 1, 128, 83, 46);
            }
            else
            {
                Px(renderer, player, 4, 4 + b, 8, 1, 63, 43, 27);
                Px(renderer, player, 5, 4 + b, 6, 1, 175, 120, 66);
            }
        }

        static void DrawVest(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, const WalkPose& walk)
        {
            const float b = walk.bodyBob;
            Px(renderer, player, 5, 7 + b, 6, 5, 65, 44, 31);
            Px(renderer, player, 6, 8 + b, 4, 3, 155, 101, 57);
            Px(renderer, player, 5, 8 + b, 1, 3, 105, 67, 39);
            Px(renderer, player, 10, 8 + b, 1, 3, 105, 67, 39);
            Px(renderer, player, 5, 11 + b, 6, 1, 80, 51, 35);
            if (facing == Facing::Up)
            {
                Px(renderer, player, 6, 8 + b, 1, 3, 187, 130, 77);
                Px(renderer, player, 9, 8 + b, 1, 3, 125, 79, 45);
                Px(renderer, player, 7, 9 + b, 2, 1, 120, 74, 41);
            }
            else if (facing == Facing::Left || facing == Facing::Right)
            {
                const float center = facing == Facing::Left ? 6.0f : 9.0f;
                Px(renderer, player, center, 8 + b, 1, 3, 195, 139, 82);
            }
            else
            {
                Px(renderer, player, 7, 7 + b, 2, 1, 224, 175, 123);
                Px(renderer, player, 7, 9 + b, 1, 1, 73, 48, 31);
                Px(renderer, player, 7, 11 + b, 2, 1, 196, 140, 78);
            }
        }

        static void DrawBoots(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, const WalkPose& walk)
        {
            // Boots do not occupy the entire leg. Alternating half-step
            // highlights make them legible at a 48x48 displayed character.
            const float leftStep = walk.bootStep > 0.0f ? -0.4f : 0.0f;
            const float rightStep = walk.bootStep < 0.0f ? -0.4f : 0.0f;
            if (facing == Facing::Left || facing == Facing::Right)
            {
                const float bias = facing == Facing::Left ? 0.5f : -0.5f;
                Px(renderer, player, 5 + bias, 13 + leftStep, 3, 2, 56, 40, 32);
                Px(renderer, player, 8 + bias, 13 + rightStep, 3, 2, 93, 63, 44);
            }
            else
            {
                Px(renderer, player, 4.5f, 13 + leftStep, 3, 2, 66, 44, 30);
                Px(renderer, player, 8.5f, 13 + rightStep, 3, 2, 94, 61, 38);
            }
            Px(renderer, player, 5, 14.5f + leftStep, 2, 0.5f, 160, 119, 74);
            Px(renderer, player, 9, 14.5f + rightStep, 2, 0.5f, 160, 119, 74);
        }

        static void DrawShield(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, const WalkPose& walk)
        {
            const float b = walk.handBob;
            float x = 0.0f;
            if (facing == Facing::Right) x = 1.0f;
            else if (facing == Facing::Up) x = -1.0f;
            else if (facing == Facing::Left) x = 12.0f;
            // Slight arm sway has opposite polarity from the sword.
            x -= walk.handSway * 0.45f;
            const float y = 7.0f + b;
            Px(renderer, player, x, y, 4, 6, 54, 42, 34);
            Px(renderer, player, x + 0.5f, y + 0.5f, 3, 4.5f, 190, 151, 86);
            Px(renderer, player, x + 1, y + 1, 2, 4, 115, 74, 43);
            Px(renderer, player, x + 1, y + 2, 2, 1, 159, 112, 61);
            Px(renderer, player, x + 1.5f, y + 2.5f, 1, 1, 207, 217, 214);
            Px(renderer, player, x + 1, y + 5, 2, 0.5f, 217, 170, 92);
        }

        static void DrawRestingSword(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, const WalkPose& walk)
        {
            const float b = walk.handBob;
            const float sway = walk.handSway;
            if (facing == Facing::Left || facing == Facing::Right)
            {
                const bool left = facing == Facing::Left;
                const float hx = (left ? 2.0f : 12.0f) + sway * 0.3f;
                const float hy = 9.0f + b;
                Px(renderer, player, hx, hy, 2, 1, 92, 61, 38);
                Px(renderer, player, left ? hx - 1 : hx + 1, hy - 1, 1, 3, 217, 170, 75);
                Px(renderer, player, left ? hx - 4 : hx + 2, hy, 4, 1, 173, 190, 203);
                Px(renderer, player, left ? hx - 4 : hx + 2, hy + 0.25f, 4, 0.5f, 235, 240, 241);
                Px(renderer, player, left ? hx - 4 : hx + 5, hy, 1, 1, 247, 248, 249);
            }
            else
            {
                const float x = 13.5f + sway * 0.4f;
                const float y = 8.0f + b;
                Px(renderer, player, x, y, 1, 3, 92, 61, 38);
                Px(renderer, player, x - 1, y + 2, 3, 1, 220, 170, 78);
                Px(renderer, player, x, y + 3, 1, 5, 152, 174, 192);
                Px(renderer, player, x + 0.25f, y + 3, 0.5f, 5, 227, 235, 242);
                Px(renderer, player, x + 0.25f, y + 8, 0.5f, 1, 247, 249, 249);
            }
        }

        static void DrawSwingSword(SDL_Renderer* renderer, const SDL_FRect& player)
        {
            const MeleeAttackController::SwordPose pose =
                MeleeAttackController::CurrentSwordPose(player);
            // The weapon moves with the grip/guard/tip generated by the
            // attack controller, and the controller paints only a trailing arc.
            SDL_SetRenderDrawColor(renderer, 105, 70, 44, 255);
            SDL_RenderLine(renderer, pose.grip.x, pose.grip.y,
                pose.guard.x, pose.guard.y);
            const float guardHalf = std::min(player.w, player.h) * 0.12f;
            SDL_SetRenderDrawColor(renderer, 224, 172, 76, 255);
            SDL_RenderLine(renderer,
                pose.guard.x + pose.normal.x * guardHalf,
                pose.guard.y + pose.normal.y * guardHalf,
                pose.guard.x - pose.normal.x * guardHalf,
                pose.guard.y - pose.normal.y * guardHalf);
            SDL_SetRenderDrawColor(renderer, 78, 100, 124, 255);
            SDL_RenderLine(renderer,
                pose.guard.x + pose.normal.x * 1.5f,
                pose.guard.y + pose.normal.y * 1.5f,
                pose.tip.x + pose.normal.x * 1.5f,
                pose.tip.y + pose.normal.y * 1.5f);
            SDL_SetRenderDrawColor(renderer, 215, 233, 241, 255);
            SDL_RenderLine(renderer, pose.guard.x, pose.guard.y,
                pose.tip.x, pose.tip.y);
            SDL_SetRenderDrawColor(renderer, 253, 253, 250, 255);
            SDL_RenderLine(renderer,
                pose.guard.x - pose.normal.x * 0.7f,
                pose.guard.y - pose.normal.y * 0.7f,
                pose.tip.x - pose.normal.x * 0.7f,
                pose.tip.y - pose.normal.y * 0.7f);
        }
    };
}
