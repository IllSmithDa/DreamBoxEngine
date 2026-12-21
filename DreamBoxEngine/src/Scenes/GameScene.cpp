#include "DreamBox/Scenes/GameScene.h"
#include "DreamBox/Collision.h"
#include "DreamBox/WorldObjectGameplayBridge.h"
#include "DreamBox/WorldObjectPhysics.h"
#include "DreamBox/NpcDialogueController.h"
#include "DreamBox/ShopInteractionUI.h"
#include "DreamBox/NpcApproachController.h"
#include "DreamBox/Items/WorldItemPickupSystem.h"
#include "DreamBox/PlayerVitals.h"
#include "DreamBox/MeleeAttackController.h"
#include "DreamBox/PlayerEquipmentRenderer.h"
#include "DreamBox/Combat/FireballSpellController.h"
#include "DreamBox/Combat/FireballRenderer.h"
#include "DreamBox/Combat/ElementalProjectileController.h"
#include "DreamBox/Combat/ElementalProjectileRenderer.h"
#include "DreamBox/Skills/SkillSelection.h"
#include "DreamBox/Skills/SkillMenu.h"
#include "DreamBox/Spells/SpellSupports.h"
#include "DreamBox/Enemies/EnemySystem.h"
#include "DreamBox/Enemies/EnemyRenderer.h"
#include "DreamBox/Input/AbilityAimController.h"
#include "DreamBox/Combat/AimPreviewRenderer.h"
#include "DreamBox/Combat/CombatFeedback.h"
#include "DreamBox/Combat/CombatHudRenderer.h"
#include "DreamBox/Combat/ConceptAreaSpellController.h"
#include "DreamBox/Combat/ConceptAreaSpellRenderer.h"
#include "DreamBox/Combat/AdvancedConceptSpellController.h"
#include "DreamBox/Combat/AdvancedConceptSpellRenderer.h"
#include "DreamBox/Combat/BattlefieldSpellController.h"
#include "DreamBox/Combat/BattlefieldSpellRenderer.h"
#include <SDL3/SDL_filesystem.h>
#include <string>
#include <cmath>
#include <algorithm>
#include <vector>
#include <utility>



namespace DreamBox
{
    GameScene::GameScene(
        SDL_Renderer* renderer,
        std::optional<Tilemap::Grid> playtestMap
    )
        : m_player{
            300.0f,
            200.0f,
            48.0f,   // Visual size: 3x the 16px sprite frame.
            48.0f,
            200.0f   // Movement speed unchanged.
        }
    {
        // The grid and world props are two halves of one editor playtest.
        // Consume the queued props only when launched from the editor.
        m_isPlaytest = playtestMap.has_value();
        WorldObjectGameplayBridge::BeginGameSession(m_isPlaytest);
        EnemySystem::Session().Reset();
        NpcApproachController::Cancel(); // new level/session, no stale target
        SDL_Log("GameScene: playtest=%d, world props=%zu",
                m_isPlaytest ? 1 : 0,
                WorldObjectGameplayBridge::ObjectCount());
        m_levelLoaded = m_isPlaytest
            ? (m_tilemap.LoadFromGrid(*playtestMap) && ApplyLoadedMap(0))
            : LoadLevel(1);
        if (!m_levelLoaded)
        {
            SDL_Log(m_isPlaytest
                ? "Unable to load play-test map."
                : "Unable to load Level 1; using the default tilemap.");
        }

        m_tilemap.LoadTileset(renderer);
        const char* basePath = SDL_GetBasePath( );
        if (!basePath)
        {
            SDL_Log(
                "Unable to get application path: %s",
                SDL_GetError()
            );
            return;
        }

        // Load the two-frame (64x32) chest sprite once per scene.
        m_interactions.LoadChestRenderer(
            renderer,
            std::string(basePath) +
                "assets/sprites/items/gold_chest.png"
        );

        // Load the two-frame (64x32) door sprite once per scene.
        m_interactions.LoadDoorRenderer(
            renderer,
            std::string(basePath) +
                "assets/sprites/items/wooden_door.png"
        );

        // ----------------------------------
        // Initialize inventory UI
        // ----------------------------------

        const std::string inventoryFontPath =
            std::string(basePath) +
            "assets/fonts/Montserrat/Montserrat-Regular.ttf";

        m_inventoryPanel = std::make_unique<InventoryPanel>(
            renderer,
            inventoryFontPath
        );

        
        m_pauseMenu = std::make_unique<PauseMenu>(
            renderer,
            inventoryFontPath
        );

        NpcDialogueController::BeginSession(renderer, inventoryFontPath);
        ShopInteractionUI::BeginSession(renderer, inventoryFontPath);
        PlayerVitals::Session().Reset();
        MeleeAttackController::BeginSession();
        FireballSpellController::Session().Reset();
        ElementalProjectileController::Session().Reset();
        ConceptAreaSpellController::Session().Reset();
        AdvancedConceptSpellController::Session().Reset();
        BattlefieldSpellController::Session().Reset();
        SkillSelection::Session().Reset();
        AbilityAimController::Session().Reset();
        SkillMenu::BeginSession(renderer, inventoryFontPath);
        CombatFeedback::Session().Reset();
        CombatHudRenderer::BeginSession(renderer, inventoryFontPath);
        SDL_Log("Phase16B Skills: initialized (K opens Skills & Abilities)");
        // The starter elemental trio is learned for this gameplay prototype.
        // Spellbook remains authoritative; skill selection only changes F.
        ShopInteractionUI::MutableSpells().Learn(SpellId::Fireball);
        ShopInteractionUI::MutableSpells().Learn(SpellId::IceShard);
        ShopInteractionUI::MutableSpells().Learn(SpellId::LightningBolt);
        // Three extra concepts unlocked solely for rapid gameplay testing.
        ShopInteractionUI::MutableSpells().Learn(SpellId::FlameWave);
        ShopInteractionUI::MutableSpells().Learn(SpellId::FrostNova);
        ShopInteractionUI::MutableSpells().Learn(SpellId::ArcLash);
        ShopInteractionUI::MutableSpells().Learn(SpellId::Cinderfall);
        ShopInteractionUI::MutableSpells().Learn(SpellId::IceBarrage);
        ShopInteractionUI::MutableSpells().Learn(SpellId::Thunderburst);
        ShopInteractionUI::MutableSpells().Learn(SpellId::InfernoWall);
        ShopInteractionUI::MutableSpells().Learn(SpellId::CrystalPrison);
        ShopInteractionUI::MutableSpells().Learn(SpellId::ChainSurge);


        std::string texturePath =
            std::string(basePath) +
            "assets/sprites/characters/player_sprites.png";
        
        m_playerTexture = std::make_unique<Texture>(
            renderer,
            texturePath
        );
    
        if (!m_playerTexture->IsLoaded())
        {
            SDL_Log("Failed to load player sprite sheet");
        }

        // Gold visuals are managed by their own renderer.
        m_goldRenderer = std::make_unique<GoldCoinRenderer>(
            renderer,
            std::string(basePath) +
                "assets/sprites/items/gold_pile_sparkle.png"
        );
    }


    void GameScene::CancelMovePath()
    {
        m_navigation.Cancel();
    }


    void GameScene::CancelAutomaticAction()
    {
        // Stop navigation.
        CancelMovePath();

        // Discard the requested action and any pending NPC conversation.
        m_pendingAction = PendingAction::None;
        NpcApproachController::Cancel();
    }

    SceneRequest GameScene::Update(
        const Input& input,
        float deltaTime
    )
    {
        // Read the authoritative game currency before processing any modal.
        ShopInteractionUI::SetGoldCount(m_inventory.Count(ItemId::GoldCoin));

        // F5 always returns to the preserved editor, even with an overlay up.
        if (m_isPlaytest && input.IsKeyPressed(SDL_SCANCODE_F5))
        {
            return SceneRequest::ReturnToEditor;
        }


        // ==================================
        // Overlay input handling
        // ==================================

        // The unified Skills menu is modal: while open, no player movement,
        // shop interactions or combat input leaks through to the world.
        if (SkillMenu::IsOpen())
        {
            SkillMenu::HandleInput(input, ShopInteractionUI::Spells());
            m_interactions.Update(false, m_player.GetCollisionBounds());
            return SceneRequest::None;
        }

        // 1. An open pause menu owns all input.
        if (m_overlayMode == OverlayMode::Pause)
        {
            m_interactions.Update(
                false,
                m_player.GetCollisionBounds()
            );

            if (m_pauseMenu)
            {
                const PauseMenuAction action =
                    m_pauseMenu->Update(input);

                switch (action)
                {
                case PauseMenuAction::Resume:
                    m_overlayMode = OverlayMode::None;
                    break;

                case PauseMenuAction::MainMenu:
                    return m_isPlaytest
                        ? SceneRequest::ReturnToEditor
                        : SceneRequest::MainMenu;

                case PauseMenuAction::None:
                default:
                    break;
                }
            }

            return SceneRequest::None;
        }

        // 2. An open inventory owns all input.
        if (m_overlayMode == OverlayMode::Inventory)
        {
            // Inventory > Spells and the Skills menu share the same Spellbook.
            if (input.IsKeyPressed(SDL_SCANCODE_K))
            {
                m_overlayMode = OverlayMode::None;
                SkillMenu::Open();
                SDL_Log("Phase16B Skills: K pressed in inventory - menu opened");
                return SceneRequest::None;
            }
            ShopInteractionUI::HandleInventoryItemUse(input);
            if (ShopInteractionUI::InventoryCloseRequested(input))
            {
                m_overlayMode = OverlayMode::None;
            }

            m_interactions.Update(
                false,
                m_player.GetCollisionBounds()
            );

            return SceneRequest::None;
        }

        // Keep quest progress and merchant information synchronized with the
        // existing inventory. No new currency ledger is introduced.
        NpcDialogueController::SetGoldCount(m_inventory.Count(ItemId::GoldCoin));

        // Shop dialog owns all input while open; purchases cannot move the
        // player or accidentally click another NPC behind the overlay.
        if (ShopInteractionUI::IsOpen())
        {
            ShopInteractionUI::HandleInput(input, m_inventory);
            m_interactions.Update(false, m_player.GetCollisionBounds());
            return SceneRequest::None;
        }

        // NPC conversation has priority over ordinary E interactions and
        // Escape/pause; while open, freeze movement/navigation safely.
        if (NpcDialogueController::HandleInput(
                input, m_player.GetCollisionBounds()))
        {
            if (NpcDialogueController::ConsumeShopRequest())
                ShopInteractionUI::Open();
            CancelAutomaticAction();
            m_interactions.ClearSelection();
            m_interactions.Update(false, m_player.GetCollisionBounds());
            return SceneRequest::None;
        }

        // 3. Open the pause menu from normal gameplay.
        if (input.IsKeyPressed(SDL_SCANCODE_ESCAPE))
        {
            if (m_pauseMenu)
            {
                m_pauseMenu->Reset();
                m_overlayMode = OverlayMode::Pause;
            }

            return SceneRequest::None;
        }

        // 4. Open the inventory from normal gameplay.
        if (input.IsKeyPressed(SDL_SCANCODE_I))
        {
            m_overlayMode = OverlayMode::Inventory;

            if (m_inventoryPanel)
            {
                m_inventoryPanel->Refresh(m_inventory);
            }

            return SceneRequest::None;
        }

        // K opens the common Skills & Abilities menu (Magic/Melee/Ranged).
        if (input.IsKeyPressed(SDL_SCANCODE_K))
        {
            SkillMenu::Open();
            SDL_Log("Phase16B Skills: K pressed in gameplay - menu opened");
            CancelAutomaticAction();
            m_interactions.ClearSelection();
            return SceneRequest::None;
        }

        // Temporary QA-only damage shortcut until enemies exist. This is
        // active exclusively in Play Test, not in the normal game mode.
        if (m_isPlaytest && input.IsKeyPressed(SDL_SCANCODE_F6))
        {
            const int priorHp = PlayerVitals::Session().Health();
            if (PlayerVitals::Session().Damage(25))
            {
                CombatFeedback::Session().Post(
                    "TEST HIT -" + std::to_string(priorHp - PlayerVitals::Session().Health()) + " HP",
                    CombatNoticeTone::Danger, 1.15f);
                SDL_Log("Play Test: F6 test damage, HP=%d/%d",
                    PlayerVitals::Session().Health(), PlayerVitals::MaxHealth);
            }
        }

        // Phase 17C: Quick-use potions use the SAME bag and resource pools as
        // the inventory (H/M match its existing shortcuts). These are only
        // processed during gameplay, never in a modal UI.
        auto& feedback = CombatFeedback::Session();
        auto& quickBag = ShopInteractionUI::Backpack();
        if (input.IsKeyPressed(SDL_SCANCODE_H))
        {
            if (PlayerVitals::Session().Health() >= PlayerVitals::MaxHealth)
                feedback.Post("HEALTH ALREADY FULL", CombatNoticeTone::Info);
            else if (quickBag.Count(CatalogItemId::HealthPotion) <= 0)
                feedback.Post("NO HEALTH POTIONS", CombatNoticeTone::Warning);
            else if (PlayerVitals::Session().UseHealthPotion(quickBag))
                feedback.Post("HEALTH +35 HP", CombatNoticeTone::Success);
        }
        if (input.IsKeyPressed(SDL_SCANCODE_M))
        {
            auto& mana = FireballSpellController::Session();
            if (mana.Mana() >= FireballSpellController::MaxMana)
                feedback.Post("MANA ALREADY FULL", CombatNoticeTone::Info);
            else if (quickBag.Count(CatalogItemId::ManaPotion) <= 0)
                feedback.Post("NO MANA POTIONS", CombatNoticeTone::Warning);
            else if (mana.UseManaPotion(quickBag))
                feedback.Post("MANA +45 MP", CombatNoticeTone::Success);
        }
        feedback.Update(deltaTime);

        // Advance visual effects only during normal gameplay.
        // Pause/inventory checks above return before this point.
        if (m_goldRenderer)
        {
            m_goldRenderer->Update(deltaTime);
        }

        // ----------------------------------
        // Mouse hover position
        // ----------------------------------
            
        // Phase 17B: cursor position updates a shared aim state without
        // consuming mouse clicks or replacing click-to-move interactions.
        if (input.WasMouseMoved() || input.WasPointPressed())
        {
            const float x = input.GetMouseX();
            const float y = input.GetMouseY();
            AbilityAimController::Session().SetTarget({x, y},
                static_cast<float>(Tilemap::Columns * Tilemap::TileSize),
                static_cast<float>(Tilemap::Rows * Tilemap::TileSize));
        }
        if (input.WasMouseMoved())
        {
            m_hoverPoint = SDL_FPoint{
                input.GetMouseX(),
                input.GetMouseY()
            };
        }

        // ----------------------------------
        // Pointer selection and navigation
        // ----------------------------------
        if (input.WasPointPressed())
        {
            HandlePointerNavigation(
                input.GetPointPosition()
            );
        }



        // ----------------------------------
        // 3. Calculate player movement
        // ----------------------------------

        const SDL_FRect previousBounds =
            m_player.GetBounds();

        // Start with normal keyboard movement.
        SDL_FPoint movement =
            m_player.GetMovement(input, deltaTime);

        const bool keyboardMoving =
            movement.x != 0.0f ||
            movement.y != 0.0f;

        
        if (keyboardMoving)
        {
            // Manual controls override automatic actions.
            CancelAutomaticAction();
        
            m_interactions.ClearSelection();
        }
        else if (m_navigation.HasPath())
        {
            movement = m_navigation.CalculateMovement(
                m_player.GetCollisionBounds(),
                deltaTime
            );
        }


        // ----------------------------------
        // 4. Player movement and collision
        // ----------------------------------

        // Horizontal movement.
        m_player.Move(movement.x, 0.0f);

        if (PlayerCollidesWithWall())
        {
            m_player.Move(-movement.x, 0.0f);
        }

        // Vertical movement.
        m_player.Move(0.0f, movement.y);

        if (PlayerCollidesWithWall())
        {
            m_player.Move(0.0f, -movement.y);
        }

        const SDL_FRect currentBounds =
            m_player.GetBounds();

        const float movementX =
            currentBounds.x - previousBounds.x;

        const float movementY =
            currentBounds.y - previousBounds.y;
        
        // ----------------------------------
        // 5. Check pathfinding progress
        // ----------------------------------

        m_navigation.UpdateAfterMovement(
            movement,
            SDL_FPoint{movementX, movementY},
            m_player.GetCollisionBounds()
        );


        // ----------------------------------
        // 6. Player animation
        // ----------------------------------

        m_playerAnimator.Update(
            movementX,
            movementY,
            deltaTime
        );

        // Move hostile slimes while leaving friendly NPCs untouched.
        auto& enemies = EnemySystem::Session();
        const auto enemySolid = [this](const EnemyRect& candidate)
        {
            const SDL_FRect hit{candidate.x, candidate.y,
                                candidate.w, candidate.h};
            const float maxX = static_cast<float>(Tilemap::Columns * Tilemap::TileSize);
            const float maxY = static_cast<float>(Tilemap::Rows * Tilemap::TileSize);
            return candidate.x < 0.0f || candidate.y < 0.0f ||
                candidate.x + candidate.w > maxX || candidate.y + candidate.h > maxY ||
                m_tilemap.CollidesWithWall(hit) ||
                m_interactions.CollidesWithSolid(hit) ||
                WorldObjectPhysics::CollidesWithSolid(hit);
        };
        const SDL_FRect playerHit = m_player.GetCollisionBounds();
        enemies.Update(deltaTime,
            EnemyRect{playerHit.x,playerHit.y,playerHit.w,playerHit.h},
            enemySolid,
            [](int amount)
            {
                const int prior = PlayerVitals::Session().Health();
                const bool damaged = PlayerVitals::Session().Damage(amount);
                if (damaged)
                    CombatFeedback::Session().Post(
                        "HIT -" + std::to_string(prior - PlayerVitals::Session().Health()) + " HP",
                        CombatNoticeTone::Danger, 1.15f);
                return damaged;
            });

        // The sword still uses the existing directional swing visual.
        // Damage is restricted to hostile enemies and occurs once per swing.
        MeleeAttackController::Update(deltaTime, movementX, movementY);
        if (input.IsKeyPressed(SDL_SCANCODE_SPACE))
        {
            const bool hasSword =
                ShopInteractionUI::Loadout().Equipped(EquipmentSlot::MainHand)
                == CatalogItemId::IronSword;
            if (MeleeAttackController::TrySwing(hasSword))
            {
                EnemyFacing strikeFacing = EnemyFacing::Down;
                switch (MeleeAttackController::CurrentFacing())
                {
                case MeleeAttackController::Facing::Up:
                    strikeFacing = EnemyFacing::Up; break;
                case MeleeAttackController::Facing::Left:
                    strikeFacing = EnemyFacing::Left; break;
                case MeleeAttackController::Facing::Right:
                    strikeFacing = EnemyFacing::Right; break;
                case MeleeAttackController::Facing::Down: default: break;
                }
                enemies.SwordStrike(EnemyRect{currentBounds.x,currentBounds.y,
                    currentBounds.w,currentBounds.h}, strikeFacing);
                CancelAutomaticAction();
                m_interactions.ClearSelection();
            }
        }


        // ----------------------------------
        // The selected Magic skill is bound to F. All three starter spells
        // share the original mana pool and world-solid collision rules.
        // The Space-key sword attack remains completely independent.
        // ----------------------------------
        auto& fireball = FireballSpellController::Session();
        auto& elemental = ElementalProjectileController::Session();
        auto& concepts = ConceptAreaSpellController::Session();
        auto& advanced = AdvancedConceptSpellController::Session();
        auto& battlefield = BattlefieldSpellController::Session();
        const auto projectileBlocked = [this, &enemies](
            const FireballSpellController::Rect& candidate)
        {
            const SDL_FRect bounds{candidate.x,candidate.y,
                                   candidate.w,candidate.h};
            const float worldW = static_cast<float>(
                Tilemap::Columns * Tilemap::TileSize);
            const float worldH = static_cast<float>(
                Tilemap::Rows * Tilemap::TileSize);
            return bounds.x < 0.0f || bounds.y < 0.0f ||
                bounds.x + bounds.w > worldW ||
                bounds.y + bounds.h > worldH ||
                m_tilemap.CollidesWithWall(bounds) ||
                m_interactions.CollidesWithSolid(bounds) ||
                WorldObjectPhysics::CollidesWithSolid(bounds) ||
                enemies.BlocksProjectile(EnemyRect{bounds.x,bounds.y,bounds.w,bounds.h});
        };
        fireball.Update(deltaTime, projectileBlocked);
        elemental.Update(deltaTime, projectileBlocked);
        concepts.Update(deltaTime);
        advanced.Update(deltaTime);
        battlefield.Update(deltaTime);
        BattlefieldSpellController::Pulse battlefieldPulse;
        while (battlefield.PopPulse(battlefieldPulse))
        {
            switch (battlefieldPulse.pattern)
            {
            case BattlefieldSpellController::Pattern::InfernoWall:
                enemies.BeginSpellCast();
                enemies.SpellShapeDamage(battlefieldPulse.damage,
                    [battlefieldPulse](float x,float y,float hitRadius)
                    {
                        return BattlefieldSpellController::WallHits(
                            battlefieldPulse,x,y,hitRadius);
                    });
                break;
            case BattlefieldSpellController::Pattern::CrystalPrison:
                // Temporary immobilization is gameplay state, not a visual
                // illusion: slimes cannot pursue until the root expires.
                enemies.RootInArea(battlefieldPulse.center.x,
                    battlefieldPulse.center.y,battlefieldPulse.radius,2.80f);
                enemies.BeginSpellCast();
                enemies.SpellShapeDamage(battlefieldPulse.damage,
                    [battlefieldPulse](float x,float y,float hitRadius)
                    {
                        return BattlefieldSpellController::PrisonHits(
                            battlefieldPulse,x,y,hitRadius);
                    });
                break;
            case BattlefieldSpellController::Pattern::ChainSurge:
            {
                const auto chain = enemies.ChainDamage(
                    battlefieldPulse.center.x,battlefieldPulse.center.y,
                    battlefieldPulse.radius,120.0f,4,battlefieldPulse.damage);
                battlefield.RecordChain(chain.points,chain.count);
                break;
            }
            default: break;
            }
        }
        // Each scheduled impact is its own attack token. Repeated pulses
        // can damage the same Slime again, but never more than once per pulse.
        AdvancedConceptSpellController::Pulse pulse;
        while (advanced.PopPulse(pulse))
        {
            enemies.BeginSpellCast();
            enemies.SpellShapeDamage(pulse.damage,
                [pulse](float x, float y, float hitRadius)
                {
                    return AdvancedConceptSpellController::PulseHits(
                        pulse, x, y, hitRadius);
                });
        }
        if (concepts.Active())
        {
            // Shape-aware area damage; one hit per Slime per cast, not frame.
            enemies.SpellShapeDamage(concepts.Damage(),
                [&concepts](float x, float y, float radius)
                {
                    return concepts.Contains(x, y, radius);
                });
        }
        // Explosions may expand over several frames. Per-projectile hit
        // tokens ensure a Slime takes only one hit from each projectile.
        for (int i = 0; i < fireball.ProjectileCount(); ++i)
        {
            if (fireball.CurrentPhase(i) != FireballSpellController::Phase::Exploding)
                continue;
            const auto position = fireball.Position(i);
            enemies.SpellAreaDamage(position.x,position.y,
                fireball.BlastRadius(i),EnemySystem::FireDamage,i);
        }
        for (int i = 0; i < elemental.ProjectileCount(); ++i)
        {
            if (elemental.CurrentPhase(i) != ElementalProjectileController::Phase::Impact)
                continue;
            const auto position = elemental.Position(i);
            const int damage = elemental.CurrentSpell() == SpellId::IceShard
                ? EnemySystem::FrostDamage : EnemySystem::LightningDamage;
            enemies.SpellAreaDamage(position.x,position.y,
                elemental.ImpactRadius(),damage,i);
        }

        if (input.IsKeyPressed(SDL_SCANCODE_F))
        {
            if (fireball.Active() || elemental.Active() || concepts.Active() ||
                advanced.Active() || battlefield.Active())
            {
                feedback.Post("SPELL STILL IN FLIGHT", CombatNoticeTone::Info, 0.9f);
            }
            else
            {
            const SDL_FRect player = m_player.GetBounds();
            const FireballSpellController::Point center{
                player.x + player.w * 0.5f,
                player.y + player.h * 0.5f
            };
            // Keyboard movement still controls sword facing and animations.
            // The selected spell independently aims at the mouse target.
            AbilityAimController::Point fallback{0.0f, 1.0f};
            switch (MeleeAttackController::CurrentFacing())
            {
            case MeleeAttackController::Facing::Up:
                fallback = {0.0f, -1.0f}; break;
            case MeleeAttackController::Facing::Left:
                fallback = {-1.0f, 0.0f}; break;
            case MeleeAttackController::Facing::Right:
                fallback = {1.0f, 0.0f}; break;
            case MeleeAttackController::Facing::Down: default: break;
            }
            const auto aim = AbilityAimController::Session().Resolve(
                {center.x, center.y}, fallback);
            const FireballSpellController::Point direction{
                aim.direction.x, aim.direction.y};
            const SpellId selected = SkillSelection::Session().SelectedMagic();
            const bool learned = ShopInteractionUI::Spells().CanCast(selected);
            // Resolve support modifiers at cast time so changes made through
            // K > Magic > Supports apply to the NEXT spell cast.
            const auto resolved = SpellSupportLoadout::Session().Resolve(selected);
            bool cast = false;
            if (AdvancedConceptSpellController::Supports(selected) ||
                BattlefieldSpellController::Supports(selected))
            {
                // Targeted area spells use the same pointer/fallback aim as
                // the existing projectiles, but can be placed at mouse range.
                // Probe along the ray, so ground-targeted effects do not land
                // behind walls or world props.
                float desiredDistance = aim.usesPointer
                    ? (aim.target.x - center.x) * direction.x +
                      (aim.target.y - center.y) * direction.y
                    : resolved.stats.maxRange * 0.60f;
                desiredDistance = std::clamp(desiredDistance, 0.0f,
                    resolved.stats.maxRange);
                float clearDistance = desiredDistance;
                const float worldW = static_cast<float>(
                    Tilemap::Columns * Tilemap::TileSize);
                const float worldH = static_cast<float>(
                    Tilemap::Rows * Tilemap::TileSize);
                for (float step = 8.0f; step <= desiredDistance; step += 8.0f)
                {
                    const SDL_FRect hit{
                        center.x + direction.x * step - 4.0f,
                        center.y + direction.y * step - 4.0f, 8.0f, 8.0f};
                    if (hit.x < 0.0f || hit.y < 0.0f ||
                        hit.x + hit.w > worldW || hit.y + hit.h > worldH ||
                        m_tilemap.CollidesWithWall(hit) ||
                        m_interactions.CollidesWithSolid(hit) ||
                        WorldObjectPhysics::CollidesWithSolid(hit))
                    {
                        clearDistance = std::max(0.0f, step - 8.0f);
                        break;
                    }
                }
                const FireballSpellController::Point target{
                    center.x + direction.x * clearDistance,
                    center.y + direction.y * clearDistance};
                if (BattlefieldSpellController::Supports(selected))
                    cast = battlefield.Cast(selected,center,direction,target,
                        learned,resolved,fireball,clearDistance);
                else
                    cast = advanced.Cast(selected,center,direction,target,
                        learned,resolved,fireball,clearDistance);
            }
            else if (ConceptAreaSpellController::Supports(selected))
            {
                // Clip forward-moving area effects against WORLD solids,
                // not enemies; Frost Nova is centered on the caster.
                float clearDistance = resolved.stats.maxRange;
                if (selected != SpellId::FrostNova)
                {
                    const float maxW = static_cast<float>(
                        Tilemap::Columns * Tilemap::TileSize);
                    const float maxH = static_cast<float>(
                        Tilemap::Rows * Tilemap::TileSize);
                    for (float step = 36.0f; step < clearDistance; step += 8.0f)
                    {
                        const SDL_FRect hit{
                            center.x + direction.x * step - 4.0f,
                            center.y + direction.y * step - 4.0f, 8.0f, 8.0f};
                        if (hit.x < 0.0f || hit.y < 0.0f ||
                            hit.x + hit.w > maxW || hit.y + hit.h > maxH ||
                            m_tilemap.CollidesWithWall(hit) ||
                            m_interactions.CollidesWithSolid(hit) ||
                            WorldObjectPhysics::CollidesWithSolid(hit))
                        {
                            clearDistance = step;
                            break;
                        }
                    }
                }
                cast = concepts.Cast(selected, center, direction, learned,
                                     resolved, fireball, clearDistance);
            }
            else if (selected == SpellId::Fireball)
                cast = fireball.Cast(center,direction,learned,resolved);
            else
                cast = elemental.Cast(selected,center,direction,learned,fireball,resolved);
            if (cast)
            {
                feedback.Post("SPELL CAST  -" +
                    std::to_string(resolved.stats.manaCost) + " MP",
                    CombatNoticeTone::Success, 0.75f);
                enemies.BeginSpellCast();
                if (const auto* spell = SpellRegistry::Find(selected))
                    SDL_Log("%s cast: MP=%d/%d", spell->name.data(),
                        fireball.Mana(), FireballSpellController::MaxMana);
            }
            else if (!learned)
                feedback.Post("SPELL NOT LEARNED", CombatNoticeTone::Warning);
            else if (CombatFeedback::CannotAffordSpell(
                         fireball.Mana(), resolved.stats.manaCost))
                feedback.Post("NOT ENOUGH MANA  NEED " +
                    std::to_string(resolved.stats.manaCost) + " MP",
                    CombatNoticeTone::Warning);
            else if (fireball.Cooldown() > 0.0f)
                feedback.Post("SPELL ON COOLDOWN", CombatNoticeTone::Info, 0.9f);
            else
                feedback.Post("CANNOT CAST NOW", CombatNoticeTone::Info, 0.9f);
            }
        }

        // ----------------------------------
        // Click-to-approach NPC conversation
        // ----------------------------------
        if (NpcApproachController::HasTarget())
        {
            const WorldObject* target = NpcApproachController::Selected();
            if (!target)
            {
                SDL_Log("NPC approach cancelled: target no longer exists");
                CancelAutomaticAction();
            }
            else if (NpcDialogueController::TryOpenForNpc(
                         *target, m_player.GetCollisionBounds()))
            {
                SDL_Log("NPC approach completed: talking to %s (id=%llu)",
                    target->type.c_str(),
                    static_cast<unsigned long long>(target->id));
                CancelAutomaticAction();
                m_interactions.ClearSelection();
                m_interactions.Update(false, m_player.GetCollisionBounds());
                return SceneRequest::None;
            }
            else if (!m_navigation.HasPath())
            {
                SDL_Log("NPC approach cancelled: route ended outside talking range");
                CancelAutomaticAction();
            }
        }

        // ----------------------------------
        // Level exit detection
        // ----------------------------------

        bool onExit = false;

        for (const SDL_FRect& exitBounds :
             m_tilemap.GetExitBoundsAll())
        {
            if (Collision::Intersects(
                    m_player.GetCollisionBounds(),
                    exitBounds))
            {
                onExit = true;
                break;
            }
        }

        // ----------------------------------
        // Activate explicitly requested exits
        // ----------------------------------

        const bool keyboardExitRequested =
            onExit &&
            input.IsKeyPressed(SDL_SCANCODE_E);

        const bool pendingExitRequested =
            m_pendingAction == PendingAction::LevelExit;

        if (onExit &&
            (pendingExitRequested || keyboardExitRequested))
        {
            if (m_isPlaytest)
            {
                SDL_Log("Playtest exit activated: returning to editor");
                return SceneRequest::ReturnToEditor;
            }

            const int nextLevel =
                (m_currentLevel == 1) ? 2 : 1;
        
            if (LoadLevel(nextLevel))
            {
                SDL_Log("Interactive exit activated");
                return SceneRequest::None;
            }
        
            // Transition failed.
            CancelAutomaticAction();
        }

        // The route ended before reaching the exit.
        if (m_pendingAction == PendingAction::LevelExit &&
            !m_navigation.HasPath())
        {
            SDL_Log("Pending exit navigation cancelled");
        
            CancelAutomaticAction();
        }

        // ----------------------------------
        // Keyboard interactions
        // ----------------------------------

        const bool interactPressed =
            input.IsKeyPressed(SDL_SCANCODE_E);

        if (interactPressed &&
            (m_pendingAction != PendingAction::None ||
             NpcApproachController::HasTarget()))
        {
            // Manual E takes priority over queued actions.
            if (m_pendingAction ==
                PendingAction::ObjectInteraction)
            {
                m_interactions.ClearSelection();
            }
        
            CancelAutomaticAction();
        }

        // Continue forwarding the keyboard state
        // every frame for correct edge detection.
        m_interactions.Update(
            interactPressed,
            m_player.GetCollisionBounds()
        );

        // ----------------------------------
        // Automatic object interaction
        // ----------------------------------

        if (m_pendingAction ==
            PendingAction::ObjectInteraction)
        {
            if (!m_interactions
                    .GetSelectedBounds()
                    .has_value())
            {
                CancelAutomaticAction();
            }
            else if (m_interactions.TryInteractSelected(
                         m_player.GetCollisionBounds()))
            {
                SDL_Log("Automatic interaction completed");
            
                CancelAutomaticAction();
            }
            else if (!m_navigation.HasPath())
            {
                SDL_Log(
                    "Automatic interaction cancelled: "
                    "destination not reached"
                );
            
                CancelAutomaticAction();
            }
        }


        // Pick up editor-placed potion and torch world objects only when
        // overlapping the player; collected objects vanish in this session.
        WorldItemPickupSystem::CollectNearby(
            m_player.GetCollisionBounds(), ShopInteractionUI::Backpack());

        // ----------------------------------
        // Collect rewards from opened chests
        // ----------------------------------

        m_interactions.CollectChestLoot(m_inventory);


        // ----------------------------------
        // Collect nearby ground pickups
        // ----------------------------------

        const auto collectedPickups =
            m_pickups.CollectNearby(
                m_player.GetCollisionBounds(),
                m_inventory
            );
        
        for (const ItemStack& loot : collectedPickups)
        {
            SDL_Log(
                "Ground pickup collected: %d %s",
                loot.quantity,
                GetItemName(loot.id)
            );
        
            SDL_Log(
                "Inventory total: %d %s",
                m_inventory.Count(loot.id),
                GetItemName(loot.id)
            );
        }


        return SceneRequest::None;


    }




    void GameScene::Render(
        SDL_Renderer* renderer
    ) const
    {
        
        // tile map rendering
        m_tilemap.Render(renderer);
        // Decorative walkable ground is an overlay on the legacy floor tiles.
        // It must render BEFORE props, NPCs, and dialogue.
        WorldObjectGameplayBridge::RenderTerrain(renderer);

        // Draw world props using game-space tile dimensions (40px), not the
        // level editor's preview size. Inventory and other overlays remain last.
        WorldObjectGameplayBridge::Render(renderer);
        // Enemies own their live positions; the static spawn prop was removed
        // from the gameplay copy when this level loaded.
        EnemyRenderer::Render(renderer, EnemySystem::Session());

        // Highlight a clicked friendly NPC while the player approaches.
        if (const WorldObject* selected = NpcApproachController::Selected())
        {
            const float size = static_cast<float>(Tilemap::TileSize);
            const SDL_FRect selectedBounds{
                selected->x * size - 3.0f, selected->y * size - 3.0f,
                size + 6.0f, size + 6.0f
            };
            SDL_SetRenderDrawColor(renderer, 91, 235, 191, 255);
            SDL_RenderRect(renderer, &selectedBounds);
        }


        // ----------------------------------
        // Render animated gold pickups
        // ----------------------------------
        // GoldCoinRenderer owns the visual animation. PickupSystem
        // continues to own collection and inventory updates.
        if (m_goldRenderer)
        {
            m_goldRenderer->Render(
                renderer,
                m_pickups.GetPickups()
            );
        }


        m_interactions.Render(
            renderer,
            m_player.GetCollisionBounds(),
            m_hoverPoint
        );


        // ----------------------------------
        // Interactive exit highlighting
        // ----------------------------------
        
        for (const SDL_FRect& exitBounds :
             m_tilemap.GetExitBoundsAll())
        {
            const bool hovered =
                m_hoverPoint.has_value() &&
                SDL_PointInRectFloat(
                    &m_hoverPoint.value(),
                    &exitBounds
                );

            if (hovered)
            {
                SDL_SetRenderDrawColor(
                    renderer,
                    50, 230, 150, 255
                );
            }
            else
            {
                SDL_SetRenderDrawColor(
                    renderer,
                    110, 145, 220, 255
                );
            }

            SDL_RenderRect(renderer, &exitBounds);
        }

        const SDL_FRect sourceFrame = m_playerAnimator.GetSourceRect();
        const SDL_FRect playerVisualBounds = m_player.GetBounds();
        const int equipmentWalkFrame = sourceFrame.w > 0.0f
            ? static_cast<int>(sourceFrame.x / sourceFrame.w) : 0;
        const auto equipmentFacing = MeleeAttackController::CurrentFacing();
        const auto& equippedGear = ShopInteractionUI::Loadout();

        // Layer 1: equipment behind the player for appropriate facings.
        PlayerEquipmentRenderer::RenderBehind(renderer, playerVisualBounds,
            equippedGear, equipmentFacing, equipmentWalkFrame);

        if (m_playerTexture &&
            m_playerTexture->IsLoaded())
        {
            m_playerTexture->Render(
                renderer,
                sourceFrame,
                m_player.GetBounds()
            );
        }
        else
        {
            m_player.Render(renderer);
        }


        // Layer 3: worn cap/vest and front-facing equipment. This reads the
        // loadout every frame, so equipping in the inventory is immediate.
        PlayerEquipmentRenderer::RenderFront(renderer, playerVisualBounds,
            equippedGear, equipmentFacing, equipmentWalkFrame);

        // Layer 4: retain the original sword swing effect on top of gear.
        // The idle sword is hidden during a swing to prevent duplicate blades.
        if (ShopInteractionUI::Loadout().Equipped(EquipmentSlot::MainHand)
            == CatalogItemId::IronSword)
            MeleeAttackController::Render(renderer, m_player.GetBounds());

        // Render the projectile and expanding blast on top of world sprites
        // and player equipment, but underneath inventory/dialogue overlays.
        FireballRenderer::Render(renderer, FireballSpellController::Session());
        ElementalProjectileRenderer::Render(renderer,
            ElementalProjectileController::Session());
        ConceptAreaSpellRenderer::Render(renderer,
            ConceptAreaSpellController::Session());
        AdvancedConceptSpellRenderer::Render(renderer,
            AdvancedConceptSpellController::Session());
        BattlefieldSpellRenderer::Render(renderer,
            BattlefieldSpellController::Session());

        if (m_showCollisionBounds)
        {
            // Outline the player's visual bounds.
            const SDL_FRect visualBounds =
                m_player.GetBounds();
        
            SDL_SetRenderDrawColor(
                renderer,
                255, 190, 50, 255
            );
        
            SDL_RenderRect(
                renderer,
                &visualBounds
            );
        
            // Outline the actual collision hitbox.
            const SDL_FRect collisionBounds =
                m_player.GetCollisionBounds();
        
            SDL_SetRenderDrawColor(
                renderer,
                50, 230, 150, 255
            );
        
            SDL_RenderRect(
                renderer,
                &collisionBounds
            );
        }
        
        // ----------------------------------
        // Click-to-move target marker
        // ----------------------------------

        const auto& moveTarget =
            m_navigation.GetDestination();

        if (moveTarget.has_value())
        {
            SDL_SetRenderDrawColor(
                renderer,
                50, 230, 150, 255
            );

            constexpr float markerSize = 6.0f;

            // Horizontal line.
            SDL_RenderLine(
                renderer,
                moveTarget->x - markerSize,
                moveTarget->y,
                moveTarget->x + markerSize,
                moveTarget->y
            );

            // Vertical line.
            SDL_RenderLine(
                renderer,
                moveTarget->x,
                moveTarget->y - markerSize,
                moveTarget->x,
                moveTarget->y + markerSize
            );
        }

        // Aim overlay is passive: no clicks are captured, and gameplay
        // overlays always render above it. Hide during other modal screens.
        if (m_overlayMode == OverlayMode::None && !SkillMenu::IsOpen() &&
            !ShopInteractionUI::IsOpen() && !NpcDialogueController::IsOpen())
        {
            const SDL_FRect player = m_player.GetBounds();
            const AbilityAimController::Point center{
                player.x + player.w * 0.5f,
                player.y + player.h * 0.5f};
            AbilityAimController::Point fallback{0.0f, 1.0f};
            switch (MeleeAttackController::CurrentFacing())
            {
            case MeleeAttackController::Facing::Up:
                fallback = {0.0f, -1.0f}; break;
            case MeleeAttackController::Facing::Left:
                fallback = {-1.0f, 0.0f}; break;
            case MeleeAttackController::Facing::Right:
                fallback = {1.0f, 0.0f}; break;
            case MeleeAttackController::Facing::Down: default: break;
            }
            const SpellId selected = SkillSelection::Session().SelectedMagic();
            const auto resolved = SpellSupportLoadout::Session().Resolve(selected);
            const auto target = AbilityAimController::Session().Resolve(center, fallback);
            if (BattlefieldSpellController::Supports(selected))
                BattlefieldSpellRenderer::RenderPreview(renderer,selected,
                    {center.x,center.y},
                    {target.direction.x,target.direction.y},
                    {target.target.x,target.target.y},target.usesPointer,
                    resolved);
            else if (AdvancedConceptSpellController::Supports(selected))
                AdvancedConceptSpellRenderer::RenderPreview(renderer,selected,
                    {center.x,center.y},
                    {target.direction.x,target.direction.y},
                    {target.target.x,target.target.y},target.usesPointer,
                    resolved);
            else if (ConceptAreaSpellController::Supports(selected))
                ConceptAreaSpellRenderer::RenderPreview(renderer, selected,
                    {center.x, center.y},
                    {target.direction.x, target.direction.y}, resolved);
            else
                AimPreviewRenderer::Render(renderer, center, target,
                    resolved.stats.maxRange, selected);
        }

        // Small selected-spell reminder; full skill selection is under K.
        // Keep the combat bars visible only during ordinary gameplay,
        // avoiding overlap with the existing inventory, shop and K menu.
        if (m_overlayMode == OverlayMode::None && !SkillMenu::IsOpen() &&
            !ShopInteractionUI::IsOpen() && !NpcDialogueController::IsOpen())
        {
            SkillMenu::RenderHud(renderer);
            const SpellId selected = SkillSelection::Session().SelectedMagic();
            const auto resolved = SpellSupportLoadout::Session().Resolve(selected);
            CombatHudRenderer::Render(renderer,
                PlayerVitals::Session().Health(), PlayerVitals::MaxHealth,
                FireballSpellController::Session().Mana(), FireballSpellController::MaxMana,
                ShopInteractionUI::Backpack().Count(CatalogItemId::HealthPotion),
                ShopInteractionUI::Backpack().Count(CatalogItemId::ManaPotion),
                resolved.stats.manaCost, CombatFeedback::Session());
        }

        // ----------------------------------
        // Render gameplay overlays last
        // ----------------------------------

        switch (m_overlayMode)
        {
        case OverlayMode::Inventory:
            ShopInteractionUI::RenderInventory(renderer);
            break;

        case OverlayMode::Pause:
            if (m_pauseMenu)
            {
                m_pauseMenu->Render(renderer);
            }
            break;

        case OverlayMode::None:
        default:
            break;
        }

        // Dialogue is always the final gameplay overlay.
        if (m_overlayMode == OverlayMode::None)
        {
            NpcDialogueController::Render(renderer,
                m_player.GetCollisionBounds());
            ShopInteractionUI::RenderShop(renderer);
        }
        // Skills menu is rendered last, above the world and other HUD.
        SkillMenu::Render(renderer, ShopInteractionUI::Spells());

    }
    
    bool GameScene::PlayerCollidesWithWall() const
    {
        const SDL_FRect hitbox =
            m_player.GetCollisionBounds();

        return m_tilemap.CollidesWithWall(hitbox) ||
               m_interactions.CollidesWithSolid(hitbox) ||
               WorldObjectPhysics::CollidesWithSolid(hitbox);
    }

    bool GameScene::LoadLevel(int level)
    {
        const char* basePath = SDL_GetBasePath();

        if (!basePath)
        {
            SDL_Log(
                "Cannot load level: application path unavailable."
            );
            return false;
        }

        // Supports level_01.txt through level_09.txt
        // for this first implementation.
        const std::string mapPath =
            std::string(basePath) +
            "assets/maps/level_0" +
            std::to_string(level) +
            ".txt";

        if (!m_tilemap.LoadFromFile(mapPath))
        {
            SDL_Log(
                "Failed to load level %d",
                level
            );
            return false;
        }

        // Load optional level_NN.objects metadata next to the .txt map.
        // Missing sidecars are supported for older levels. If a sidecar is
        // malformed, the map stays playable and an error is logged.
        std::string objectLoadError;
        if (!WorldObjectGameplayBridge::LoadForMap(mapPath, objectLoadError))
        {
            SDL_Log("GameScene: unable to load world objects for level %d: %s",
                level, objectLoadError.c_str());
        }

        return ApplyLoadedMap(level);
    }

    bool GameScene::ApplyLoadedMap(int level)
    {
        // use interactions tilemaps door and door rendering
        m_interactions.Initialize(
            m_tilemap.GetChestBounds(),
            m_tilemap.GetDoorBounds()
        );

        // Move the player to the new level's spawn.
        const auto spawn = m_tilemap.GetPlayerSpawn();

        if (spawn.has_value())
        {
            const SDL_FRect hitbox =
                m_player.GetCollisionBounds();

            const float currentCenterX =
                hitbox.x + hitbox.w / 2.0f;

            const float currentCenterY =
                hitbox.y + hitbox.h / 2.0f;

            m_player.Move(
                spawn->x - currentCenterX,
                spawn->y - currentCenterY
            );

            SDL_Log(
                "Player spawned at %.1f, %.1f",
                spawn->x,
                spawn->y
            );
        }
        else
        {
            SDL_Log(
                "Level %d has no spawn marker; "
                "keeping current player position.",
                level
            );
        }

        // ----------------------------------
        // Create ground pickups from map G markers
        // ----------------------------------
        std::vector<GroundPickup> levelPickups;

        for (const SDL_FRect& bounds : m_tilemap.GetGoldPickupBounds())
        {
            levelPickups.push_back(GroundPickup{
                {ItemId::GoldCoin, 5},
                bounds,
                false
            });
        }

        m_pickups.SetPickups(std::move(levelPickups));

        SDL_Log(
            "Level %d: %zu ground pickups loaded",
            level,
            m_pickups.GetPickups().size()
        );

        // Convert editor-placed "slime" objects into runtime actors.
        // Removing them from the active *gameplay* layer prevents static
        // copies from being rendered. It does not alter editor maps/saves.
        auto& enemies = EnemySystem::Session();
        enemies.Reset();
        std::vector<std::uint64_t> slimeSpawnIds;
        for (const WorldObject& object : WorldObjectGameplayBridge::Objects())
        {
            if (object.type != "slime") continue;
            if (enemies.SpawnSlime(object.id, object.x, object.y,
                    static_cast<float>(Tilemap::TileSize)))
                slimeSpawnIds.push_back(object.id);
        }
        for (const std::uint64_t id : slimeSpawnIds)
            WorldObjectGameplayBridge::RemoveActiveObject(id);
        SDL_Log("Enemies: spawned %zu slime(s) on level %d",
            enemies.AliveCount(), level);

        m_currentLevel = level;

        CancelAutomaticAction();
        m_hoverPoint.reset();

        SDL_Log(
            "Successfully loaded level %d",
            m_currentLevel
        );

        return true;
    }



    bool GameScene::TrySetMovePath(
        const SDL_FPoint& destination
    )
    {
        return m_navigation.TryNavigateNear(
            destination,
            m_player.GetCollisionBounds(),
        
            Tilemap::Columns,
            Tilemap::Rows,
            static_cast<float>(Tilemap::TileSize),
        
            [this](const SDL_FRect& candidate)
            {
                return
                    m_tilemap.CollidesWithWall(candidate) ||
                    m_interactions.CollidesWithSolid(candidate) ||
                    WorldObjectPhysics::CollidesWithSolid(candidate);
            },
        
            // Maximum distance from original click.
            32.0f
        );
    }


    bool GameScene::TryNavigateToSelectedObject()
    {
        const auto selectedBounds =
            m_interactions.GetSelectedBounds();

        if (!selectedBounds.has_value())
        {
            return false;
        }

        constexpr float interactionRange = 70.0f;

        return m_navigation.TryNavigateWithinRange(
            selectedBounds.value(),

            m_player.GetCollisionBounds(),

            interactionRange,

            Tilemap::Columns,
            Tilemap::Rows,
            static_cast<float>(Tilemap::TileSize),

            [this](const SDL_FRect& candidate)
            {
                return
                    m_tilemap.CollidesWithWall(candidate) ||
                    m_interactions.CollidesWithSolid(candidate) ||
                    WorldObjectPhysics::CollidesWithSolid(candidate);
            }
        );
    }

    void GameScene::HandlePointerNavigation(
        const SDL_FPoint& point
    )
    {
        // Every new click replaces the previous command.
        CancelAutomaticAction();

        const SDL_FRect playerHitbox =
            m_player.GetCollisionBounds();

        // NPC clicks take priority over ground pickup / exit / chest clicks.
        // Reuse the existing solid-aware pathfinder; never attempt to walk
        // into the NPC's occupied tile.
        if (const WorldObject* npc = NpcApproachController::Clicked(point))
        {
            m_interactions.ClearSelection();
            if (NpcDialogueController::TryOpenForNpc(*npc, playerHitbox))
            {
                SDL_Log("NPC click-to-talk: already within range");
                return;
            }

            const SDL_FRect npcBounds = WorldObjectPhysics::Bounds(*npc);
            const bool navigable = m_navigation.TryNavigateWithinRange(
                npcBounds,
                playerHitbox,
                NpcDialogueController::TalkingDistance - 4.0f,
                Tilemap::Columns,
                Tilemap::Rows,
                static_cast<float>(Tilemap::TileSize),
                [this](const SDL_FRect& candidate)
                {
                    return m_tilemap.CollidesWithWall(candidate) ||
                           m_interactions.CollidesWithSolid(candidate) ||
                           WorldObjectPhysics::CollidesWithSolid(candidate);
                });
            if (navigable)
            {
                NpcApproachController::Select(npc->id);
                SDL_Log("NPC approach started: %s (id=%llu)",
                    npc->type.c_str(),
                    static_cast<unsigned long long>(npc->id));
            }
            else
            {
                SDL_Log("NPC approach failed: no reachable talking position");
            }
            return;
        }

        // Click-to-collect for placed potion/torch world pickups.
        if (const auto worldPickup =
                WorldItemPickupSystem::ClickDestination(point))
        {
            m_interactions.ClearSelection();
            if (!TrySetMovePath(*worldPickup))
                SDL_Log("World pickup is unreachable");
            return;
        }

        // ----------------------------------
        // Check whether the player clicked a pickup
        // ----------------------------------

        const auto pickupDestination =
            m_pickups.GetClickedDestination(point);

        if (pickupDestination.has_value())
        {
            // Ground pickups use ordinary navigation,
            // rather than chest/door interactions.
            m_interactions.ClearSelection();
        
            if (!TrySetMovePath(pickupDestination.value()))
            {
                SDL_Log(
                    "Ground pickup is not reachable"
                );
            }
        
            return;
        }


        // ----------------------------------
        // 1. Check for a level exit
        // ----------------------------------

        for (const SDL_FRect& exitBounds :
             m_tilemap.GetExitBoundsAll())
        {
            if (!SDL_PointInRectFloat(&point, &exitBounds))
            {
                continue;
            }

            m_interactions.ClearSelection();

            // Clicking the exit already under the player activates it.
            if (Collision::Intersects(playerHitbox, exitBounds))
            {
                m_pendingAction = PendingAction::LevelExit;
                return;
            }

            // Otherwise navigate toward the clicked exit.
            const SDL_FPoint destination{
                exitBounds.x + exitBounds.w / 2.0f,
                exitBounds.y + exitBounds.h / 2.0f
            };

            if (TrySetMovePath(destination))
            {
                m_pendingAction = PendingAction::LevelExit;
                SDL_Log("Exit selected: navigating toward exit");
            }
            else
            {
                SDL_Log("Exit selected but no route available");
            }

            return;
        }

        // ----------------------------------
        // 2. Check for an interactable object
        // ----------------------------------

        const bool clickedObject =
            m_interactions.HandlePointerPress(
                point,
                playerHitbox
            );

        if (clickedObject)
        {
            // Opened chests may consume a click
            // without providing an active selection.
            if (!m_interactions
                    .GetSelectedBounds()
                    .has_value())
            {
                return;
            }

            // First attempt an immediate interaction.
            if (m_interactions.TryInteractSelected(
                    playerHitbox))
            {
                return;
            }

            // Otherwise approach the selected object.
            if (TryNavigateToSelectedObject())
            {
                m_pendingAction =
                    PendingAction::ObjectInteraction;
            }

            return;
        }

        // ----------------------------------
        // 3. Ordinary floor navigation
        // ----------------------------------

        TrySetMovePath(point);
    }


}