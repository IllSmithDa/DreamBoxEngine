#pragma once

#include "DreamBox/Items/EquipmentLoadout.h"
#include "DreamBox/MeleeAttackController.h"

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

#include <algorithm>

namespace DreamBox
{
    // Phase 15I.1: small pixel-art accessories drawn relative to the existing
    // 16x16 character frame, which GameScene renders at 48x48. This is a
    // visual-only layer: it never creates world objects or changes hitboxes.
    //
    // RenderBehind -> player sprite -> RenderFront -> melee swing effect.
    // The EquipmentLoadout is the ONLY source of the equipped item state.
    class PlayerEquipmentRenderer final
    {
    public:
        using Facing = MeleeAttackController::Facing;

        static bool HasSword(const EquipmentLoadout& equipped)
        {
            return equipped.Equipped(EquipmentSlot::MainHand) == CatalogItemId::IronSword;
        }

        static bool HasShield(const EquipmentLoadout& equipped)
        {
            return equipped.Equipped(EquipmentSlot::OffHand) == CatalogItemId::WoodenShield;
        }

        static bool HasCap(const EquipmentLoadout& equipped)
        {
            return equipped.Equipped(EquipmentSlot::Head) == CatalogItemId::LeatherCap;
        }

        static bool HasVest(const EquipmentLoadout& equipped)
        {
            return equipped.Equipped(EquipmentSlot::Chest) == CatalogItemId::LeatherVest;
        }

        // For the back-facing player, the hand-held items sit BEHIND the sprite.
        // For left-facing player, the shield sits behind the character's torso.
        static void RenderBehind(SDL_Renderer* renderer, const SDL_FRect& player,
            const EquipmentLoadout& equipped, Facing facing, int walkFrame)
        {
            if (!renderer || player.w <= 0.0f || player.h <= 0.0f) return;
            if (facing == Facing::Up)
            {
                if (HasShield(equipped)) DrawShield(renderer, player, facing, walkFrame);
                if (HasSword(equipped) && !MeleeAttackController::IsSwinging())
                    DrawSword(renderer, player, facing, walkFrame);
            }
            else if (facing == Facing::Right && HasShield(equipped))
            {
                DrawShield(renderer, player, facing, walkFrame);
            }
        }

        // Wearable clothing covers the character's torso/head. Held items
        // stay in front unless they were already drawn on the behind layer.
        static void RenderFront(SDL_Renderer* renderer, const SDL_FRect& player,
            const EquipmentLoadout& equipped, Facing facing, int walkFrame)
        {
            if (!renderer || player.w <= 0.0f || player.h <= 0.0f) return;
            if (HasVest(equipped)) DrawVest(renderer, player, facing);
            if (HasCap(equipped)) DrawCap(renderer, player, facing);
            if (facing != Facing::Up)
            {
                if (facing != Facing::Right && HasShield(equipped))
                    DrawShield(renderer, player, facing, walkFrame);
                // The existing MeleeAttackController draws the moving blade
                // during a swing. Do not also draw a stationary blade.
                if (HasSword(equipped) && !MeleeAttackController::IsSwinging())
                    DrawSword(renderer, player, facing, walkFrame);
            }
        }

        // Maps one 16px-source-frame rectangle to the world-sized player.
        // Exposed for geometry regression tests, and useful for future overlays.
        static SDL_FRect PixelRect(const SDL_FRect& player,
            float x, float y, float w, float h)
        {
            const float sx = player.w / 16.0f;
            const float sy = player.h / 16.0f;
            return SDL_FRect{player.x + x * sx, player.y + y * sy,
                w * sx, h * sy};
        }

    private:
        static void Px(SDL_Renderer* renderer, const SDL_FRect& player,
            float x, float y, float w, float h,
            Uint8 r, Uint8 g, Uint8 b)
        {
            const SDL_FRect dest = PixelRect(player, x, y, w, h);
            SDL_SetRenderDrawColor(renderer, r, g, b, 255);
            SDL_RenderFillRect(renderer, &dest);
        }

        static void DrawCap(SDL_Renderer* renderer, const SDL_FRect& player, Facing facing)
        {
            // Small crown + brim, aligned to top 5 pixels of the 16px body.
            Px(renderer, player, 5, 1, 6, 3, 60, 39, 28);
            Px(renderer, player, 6, 1, 4, 2, 138, 88, 50);
            Px(renderer, player, 6, 2, 1, 1, 180, 119, 65);
            Px(renderer, player, 5, 3, 6, 1, 115, 73, 42);
            if (facing == Facing::Left)
            {
                Px(renderer, player, 3, 4, 8, 1, 75, 48, 29);
                Px(renderer, player, 4, 4, 6, 1, 171, 111, 61);
            }
            else if (facing == Facing::Right)
            {
                Px(renderer, player, 5, 4, 8, 1, 75, 48, 29);
                Px(renderer, player, 6, 4, 6, 1, 171, 111, 61);
            }
            else if (facing == Facing::Up)
            {
                Px(renderer, player, 4, 4, 8, 1, 80, 52, 32);
                Px(renderer, player, 5, 4, 6, 1, 128, 83, 46);
            }
            else
            {
                Px(renderer, player, 4, 4, 8, 1, 63, 43, 27);
                Px(renderer, player, 5, 4, 6, 1, 175, 120, 66);
            }
        }

        static void DrawVest(SDL_Renderer* renderer, const SDL_FRect& player, Facing facing)
        {
            // Outline and panels leave arms, neck, hands, and legs visible.
            Px(renderer, player, 5, 7, 6, 5, 65, 44, 31);
            Px(renderer, player, 6, 8, 4, 3, 155, 101, 57);
            Px(renderer, player, 5, 8, 1, 3, 105, 67, 39);
            Px(renderer, player, 10, 8, 1, 3, 105, 67, 39);
            Px(renderer, player, 5, 11, 6, 1, 80, 51, 35);
            if (facing == Facing::Up)
            {
                Px(renderer, player, 6, 8, 1, 3, 187, 130, 77);
                Px(renderer, player, 9, 8, 1, 3, 125, 79, 45);
                Px(renderer, player, 7, 9, 2, 1, 120, 74, 41);
            }
            else if (facing == Facing::Left || facing == Facing::Right)
            {
                const float center = facing == Facing::Left ? 6.0f : 9.0f;
                Px(renderer, player, center, 8, 1, 3, 195, 139, 82);
            }
            else
            {
                Px(renderer, player, 7, 7, 2, 1, 224, 175, 123); // collar
                Px(renderer, player, 7, 9, 1, 1, 73, 48, 31);      // seam
                Px(renderer, player, 7, 11, 2, 1, 196, 140, 78);   // belt clasp
            }
        }

        static void DrawShield(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, int walkFrame)
        {
            const float bob = (walkFrame & 1) ? 0.5f : 0.0f;
            float x = 0.0f, y = 7.0f + bob;
            if (facing == Facing::Right) x = 1.0f;
            else if (facing == Facing::Up) x = -1.0f;
            else if (facing == Facing::Left) x = 12.0f;
            else x = 0.0f;
            // Wood shield with brass rim and metal boss.
            Px(renderer, player, x, y, 4, 6, 54, 42, 34);
            Px(renderer, player, x + 0.5f, y + 0.5f, 3, 4.5f, 190, 151, 86);
            Px(renderer, player, x + 1, y + 1, 2, 4, 115, 74, 43);
            Px(renderer, player, x + 1, y + 2, 2, 1, 159, 112, 61);
            Px(renderer, player, x + 1.5f, y + 2.5f, 1, 1, 207, 217, 214);
            Px(renderer, player, x + 1, y + 5, 2, 0.5f, 217, 170, 92);
        }

        static void DrawSword(SDL_Renderer* renderer, const SDL_FRect& player,
            Facing facing, int walkFrame)
        {
            const float bob = (walkFrame & 1) ? 0.5f : 0.0f;
            if (facing == Facing::Left || facing == Facing::Right)
            {
                const bool left = facing == Facing::Left;
                const float hx = left ? 2.0f : 12.0f;
                const float hy = 9.0f + bob;
                // Grip, crossguard, blade oriented toward the walking side.
                Px(renderer, player, hx, hy, 2, 1, 92, 61, 38);
                Px(renderer, player, left ? hx - 1 : hx + 1, hy - 1, 1, 3, 217, 170, 75);
                Px(renderer, player, left ? hx - 4 : hx + 2, hy, 4, 1, 173, 190, 203);
                Px(renderer, player, left ? hx - 4 : hx + 2, hy + 0.25f, 4, 0.5f, 235, 240, 241);
                Px(renderer, player, left ? hx - 4 : hx + 5, hy, 1, 1, 247, 248, 249);
            }
            else
            {
                // Vertical resting blade at the player's right hip.
                const float x = 13.5f;
                const float y = 8.0f + bob;
                Px(renderer, player, x, y, 1, 3, 92, 61, 38); // grip
                Px(renderer, player, x - 1, y + 2, 3, 1, 220, 170, 78);
                Px(renderer, player, x, y + 3, 1, 5, 152, 174, 192);
                Px(renderer, player, x + 0.25f, y + 3, 0.5f, 5, 227, 235, 242);
                Px(renderer, player, x + 0.25f, y + 8, 0.5f, 1, 247, 249, 249);
            }
        }
    };
}
