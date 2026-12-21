cmake_minimum_required(VERSION 3.24)

project(
    DreamBoxEngine
    VERSION 0.1.0
    LANGUAGES C CXX
)

# Use modern C++
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Register the add_test(...) targets below with CTest.
enable_testing()

# Put executables and dynamic libraries in the same location.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")


# -------------------------
# Dependencies
# -------------------------

include(FetchContent)


# -------------------------
# SDL3
# -------------------------

# NEW:
# Explicitly keep SDL3 as a shared library.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.16
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(SDL3)


# -------------------------
# SDL3_ttf
# -------------------------

# Use SDL_ttf's included dependencies.
set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)

# Optional: don't build SDL_ttf sample applications.
set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)

# NEW:
# Build SDL3_ttf statically.
# This means DreamBoxEngine.exe will NOT require SDL3_ttf.dll.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
    SDL3_ttf
    GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf.git
    GIT_TAG release-3.2.2
    GIT_SUBMODULES_RECURSE TRUE
    GIT_PROGRESS TRUE
)

FetchContent_MakeAvailable(SDL3_ttf)

# NEW:
# Restore the normal shared-library setting for anything added later.
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)


# -------------------------
# DreamBox Engine
# -------------------------

add_executable(
    DreamBoxEngine

    # ---------------------------------
    # Engine / gameplay / shared systems
    # ---------------------------------
    src/DreamBoxEngine.cpp
    src/Engine.cpp
    src/Input.cpp
    src/Player.cpp
    src/GameObject.cpp
    src/Wall.cpp
    src/Collision.cpp
    src/EditorMapIO.cpp
    src/EditorObjectPalette.cpp
    src/WorldObjectLayer.cpp
    src/Text.cpp
    src/Button.cpp
    src/Texture.cpp
    src/SpriteAnimator.cpp
    src/Tilemap.cpp
    src/InteractionSystem.cpp
    src/Door.cpp
    src/Chest.cpp
    src/Pathfinder.cpp
    src/NavigationController.cpp
    src/Inventory.cpp
    src/InventoryPanel.cpp
    src/PauseMenu.cpp
    src/PickupSystem.cpp

    # ---------------------------------
    # Scenes (moved from src/)
    # ---------------------------------
    src/Scenes/GameScene.cpp
    src/Scenes/EditorScene.cpp
    src/Scenes/MainMenuScene.cpp
    src/Scenes/SettingsScene.cpp

    # ---------------------------------
    # Specialized renderers
    # ---------------------------------
    src/Renderers/GoldCoinRenderer.cpp
    src/Renderers/ChestRenderer.cpp
    src/Renderers/DoorRenderer.cpp

    # ---------------------------------
    # Shared headers
    # ---------------------------------
    include/DreamBox/Engine.h
    include/DreamBox/Input.h
    include/DreamBox/Player.h
    include/DreamBox/GameObject.h
    include/DreamBox/Wall.h
    include/DreamBox/Collision.h
    include/DreamBox/Scene.h
    include/DreamBox/EditorMapIO.h
    include/DreamBox/EditorObjectPalette.h
    include/DreamBox/TerrainMap.h
    include/DreamBox/WorldObjectLayer.h
    include/DreamBox/WorldObjectGameplayBridge.h
    include/DreamBox/WorldObjectPhysics.h
    include/DreamBox/NpcDialogueController.h
    include/DreamBox/NpcApproachController.h
    include/DreamBox/NpcConversationModel.h
    include/DreamBox/MeleeAttackController.h
    include/DreamBox/Combat/FireballSpellController.h
    include/DreamBox/Combat/FireballRenderer.h
    include/DreamBox/Combat/AimPreviewRenderer.h
    include/DreamBox/Combat/CombatFeedback.h
    include/DreamBox/Combat/CombatHudRenderer.h
    include/DreamBox/Combat/ConceptAreaSpellController.h
    include/DreamBox/Combat/ConceptAreaSpellRenderer.h
    include/DreamBox/Combat/AdvancedConceptSpellController.h
    include/DreamBox/Combat/AdvancedConceptSpellRenderer.h
    include/DreamBox/Combat/BattlefieldSpellController.h
    include/DreamBox/Combat/BattlefieldSpellRenderer.h
    include/DreamBox/Combat/ElementalProjectileController.h
    include/DreamBox/Combat/ElementalProjectileRenderer.h
    include/DreamBox/Input/AbilityAimController.h
    include/DreamBox/Skills/SkillRegistry.h
    include/DreamBox/Skills/SkillSelection.h
    include/DreamBox/Skills/SkillMenu.h
    # Phase 16A: elemental spell definitions, tags, and registry
    include/DreamBox/Spells/SpellTypes.h
    include/DreamBox/Spells/SpellTags.h
    include/DreamBox/Spells/SpellDefinition.h
    include/DreamBox/Spells/SpellRegistry.h
    # Phase 17A: hostile Slime gameplay, health and rendering
    include/DreamBox/Enemies/EnemySystem.h
    include/DreamBox/Enemies/EnemyRenderer.h
    # Phase 16C: 30 tiered elemental spell concepts
    include/DreamBox/Spells/SpellConceptCatalog.h
    # Phase 16D: spell-support definitions and loadout
    include/DreamBox/Spells/SpellSupports.h
    include/DreamBox/PlayerEquipmentRenderer.h
    include/DreamBox/PlayerVitals.h
    include/DreamBox/ShopInteractionUI.h

    # ---------------------------------
    # Items: canonical location
    # ---------------------------------
    include/DreamBox/Items/ItemCatalog.h
    include/DreamBox/Items/ItemBag.h
    include/DreamBox/Items/EquipmentLoadout.h
    include/DreamBox/Items/Spellbook.h
    include/DreamBox/Items/ShopInventoryModel.h
    include/DreamBox/Items/WorldItemPickupData.h
    include/DreamBox/Items/WorldItemPickupSystem.h

    # Backward-compatible forwarding headers. Existing code and tests can
    # continue including DreamBox/<Name>.h during incremental migration.
    include/DreamBox/EditorCombinedHistory.h
    include/DreamBox/Text.h
    include/DreamBox/Button.h
    include/DreamBox/Texture.h
    include/DreamBox/SpriteAnimator.h
    include/DreamBox/Tilemap.h
    include/DreamBox/InteractionSystem.h
    include/DreamBox/Chest.h
    include/DreamBox/Door.h
    include/DreamBox/Pathfinder.h
    include/DreamBox/NavigationController.h
    include/DreamBox/Inventory.h
    include/DreamBox/Item.h
    include/DreamBox/InventoryPanel.h
    include/DreamBox/PauseMenu.h
    include/DreamBox/PauseMenuModel.h
    include/DreamBox/WorldProgress.h
    include/DreamBox/GroundPickup.h
    include/DreamBox/PickupSystem.h

    # ---------------------------------
    # Scene headers (moved under Scenes/)
    # ---------------------------------
    include/DreamBox/Scenes/GameScene.h
    include/DreamBox/Scenes/EditorScene.h
    include/DreamBox/Scenes/MainMenuScene.h
    include/DreamBox/Scenes/SettingsScene.h

    # ---------------------------------
    # Renderer headers
    # ---------------------------------
    include/DreamBox/Renderers/GoldCoinRenderer.h
    include/DreamBox/Renderers/ChestRenderer.h
    include/DreamBox/Renderers/DoorRenderer.h
)

target_include_directories(
    DreamBoxEngine
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    DreamBoxEngine
    PRIVATE

    # SDL3 remains shared.
    SDL3::SDL3

    # SDL3_ttf::SDL3_ttf automatically points at
    # the static SDL_ttf target we created above.
    SDL3_ttf::SDL3_ttf
)


# -------------------------
# Windows Runtime DLLs
# -------------------------

if(WIN32)
    add_custom_command(
        TARGET DreamBoxEngine
        POST_BUILD

        # SDL3 is still shared, so copy SDL3.dll.
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL3::SDL3-shared>
            $<TARGET_FILE_DIR:DreamBoxEngine>

        VERBATIM
    )
endif()


# -------------------------
# Assets
# -------------------------

# Verify that the asset directory exists.
set(DREAMBOX_ASSETS_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

if(NOT EXISTS "${DREAMBOX_ASSETS_DIR}")
    message(FATAL_ERROR
        "DreamBox Engine assets directory was not found"
    )
endif()

# Verify the required Montserrat font.
if(NOT EXISTS
    "${DREAMBOX_ASSETS_DIR}/fonts/Montserrat/Montserrat-Regular.ttf"
)
    message(FATAL_ERROR
        "Montserrat-Regular.ttf was not found"
    )
endif()

# Synchronize the entire assets directory on every build.
add_custom_target(
    CopyDreamBoxAssets ALL

    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:DreamBoxEngine>/assets"

    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${DREAMBOX_ASSETS_DIR}"
        "$<TARGET_FILE_DIR:DreamBoxEngine>/assets"

    COMMENT "Synchronizing DreamBox Engine assets..."

    VERBATIM
)

# Also run asset copying when building only DreamBoxEngine.
add_dependencies(
    DreamBoxEngine
    CopyDreamBoxAssets
)


# -------------------------
# Collision Tests
# -------------------------

add_executable(
    CollisionTests
    ../tests/CollisionTests.cpp
    src/GameObject.cpp
    src/Collision.cpp
)

target_include_directories(
    CollisionTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    CollisionTests
    PRIVATE
    SDL3::SDL3
)

add_test(
    NAME CollisionTests
    COMMAND CollisionTests
)

# ==================================
# Button Tests
# ==================================

add_executable(
    ButtonTests
    ../tests/ButtonTests.cpp
)

target_include_directories(
    ButtonTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    ButtonTests
    PRIVATE
    SDL3::SDL3
    SDL3_ttf::SDL3_ttf
)

add_test(
    NAME ButtonTests
    COMMAND ButtonTests
)


# ==================================
# Interaction Tests
# ==================================
add_executable(
    InteractionTests

    ../tests/InteractionTests.cpp
    src/InteractionSystem.cpp
    src/Renderers/ChestRenderer.cpp
    src/Renderers/DoorRenderer.cpp
    src/Texture.cpp
    src/Chest.cpp
    src/Door.cpp
    src/Collision.cpp
    src/GameObject.cpp
    src/Inventory.cpp
)
target_include_directories(
    InteractionTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    InteractionTests
    PRIVATE
    SDL3::SDL3
)

add_test(
    NAME InteractionTests
    COMMAND InteractionTests
)



# ==================================
# Pathfinder Tests
# ==================================

add_executable(
    PathfinderTests

    ../tests/PathfinderTests.cpp
    src/Pathfinder.cpp
)

target_include_directories(
    PathfinderTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

add_test(
    NAME PathfinderTests
    COMMAND PathfinderTests
)

# ==================================
# NavigationController Tests
# ==================================

add_executable(
    NavigationControllerTests

    ../tests/NavigationControllerTests.cpp
    src/NavigationController.cpp
    src/Pathfinder.cpp
)

target_include_directories(
    NavigationControllerTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    NavigationControllerTests
    PRIVATE
    SDL3::SDL3
)

add_test(
    NAME NavigationControllerTests
    COMMAND NavigationControllerTests
)


# ==================================
# Inventory Tests
# ==================================

add_executable(
    InventoryTests

    ../tests/InventoryTests.cpp
    src/Inventory.cpp
)

target_include_directories(
    InventoryTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

add_test(
    NAME InventoryTests
    COMMAND InventoryTests
)


# ==================================
# Chest Loot Tests
# ==================================

add_executable(
    ChestLootTests

    ../tests/ChestLootTests.cpp

    src/InteractionSystem.cpp
    src/Renderers/ChestRenderer.cpp
    src/Renderers/DoorRenderer.cpp
    src/Texture.cpp
    src/Chest.cpp
    src/Door.cpp
    src/Inventory.cpp
    src/Collision.cpp
    src/GameObject.cpp
)

target_include_directories(
    ChestLootTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    ChestLootTests
    PRIVATE
    SDL3::SDL3
)

add_test(
    NAME ChestLootTests
    COMMAND ChestLootTests
)


# ==================================
# Pause Menu Tests
# ==================================

add_executable(
    PauseMenuTests

    ../tests/PauseMenuTests.cpp
)

target_include_directories(
    PauseMenuTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

add_test(
    NAME PauseMenuTests
    COMMAND PauseMenuTests
)



# ==================================
# World Progress Tests
# ==================================

add_executable(
    WorldProgressTests
    ../tests/WorldProgressTests.cpp
)

target_include_directories(
    WorldProgressTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

add_test(
    NAME WorldProgressTests
    COMMAND WorldProgressTests
)


# ==================================
# Ground Pickup Tests
# ==================================

add_executable(
    PickupTests

    ../tests/PickupTests.cpp
    src/PickupSystem.cpp
    src/Inventory.cpp
)

target_include_directories(
    PickupTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    PickupTests
    PRIVATE
    SDL3::SDL3
)

add_test(
    NAME PickupTests
    COMMAND PickupTests
)


# -------------------------
# Map Resources
# -------------------------

file(
    GLOB DREAMBOX_MAP_FILES
    CONFIGURE_DEPENDS
    "${DREAMBOX_ASSETS_DIR}/maps/*.txt"
)

target_sources(
    DreamBoxEngine
    PRIVATE
    ${DREAMBOX_MAP_FILES}
)

# ==================================
# Editor Map File I/O Tests (no SDL required)
# ==================================
add_executable(
    EditorMapIOTests
    ../tests/EditorMapIOTests.cpp
    src/EditorMapIO.cpp
)
target_include_directories(
    EditorMapIOTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
add_test(NAME EditorMapIOTests COMMAND EditorMapIOTests)

# Separate world props (independent from legacy text-map markers).
add_executable(WorldObjectLayerTests
    ../tests/WorldObjectLayerTests.cpp
    src/WorldObjectLayer.cpp
    src/EditorMapIO.cpp
)
target_include_directories(WorldObjectLayerTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(WorldObjectLayerTests PRIVATE SDL3::SDL3)
add_test(NAME WorldObjectLayerTests COMMAND WorldObjectLayerTests)

# ==================================
# Phase 13: Friendly NPCs and Dialogue Tests
# ==================================
# The NPC dialogue and world-object physics helpers are header-only;
# they do not need separate .cpp files in the main executable.
# Optional test: enable only if the test from the Phase 13A ZIP was copied.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase13NpcTests.cpp")
add_executable(
    Phase13NpcTests
    ../tests/Phase13NpcTests.cpp
    src/WorldObjectLayer.cpp
    src/EditorMapIO.cpp
)

target_include_directories(
    Phase13NpcTests
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(
    Phase13NpcTests
    PRIVATE
    SDL3::SDL3
    SDL3_ttf::SDL3_ttf
)

add_test(
    NAME Phase13NpcTests
    COMMAND Phase13NpcTests
)
endif()

# ==================================
# Phase 13C: Branching NPC Conversations
# ==================================
# The story model uses standard C++ only and can be tested without SDL.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase13ConversationTests.cpp")
    add_executable(
        Phase13ConversationTests
        ../tests/Phase13ConversationTests.cpp
    )
    target_include_directories(Phase13ConversationTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase13ConversationTests COMMAND Phase13ConversationTests)
endif()

# ==================================
# Phase 14: Terrain companion save/load tests
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/TerrainMapTests.cpp")
    add_executable(TerrainMapTests
        ../tests/TerrainMapTests.cpp
        src/EditorMapIO.cpp
    )
    target_include_directories(TerrainMapTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(TerrainMapTests PRIVATE SDL3::SDL3)
    add_test(NAME TerrainMapTests COMMAND TerrainMapTests)
endif()

# ==================================
# Phase 14B: Terrain beneath legacy sprite markers
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/TerrainLayeringTests.cpp")
    add_executable(TerrainLayeringTests
        ../tests/TerrainLayeringTests.cpp
        src/EditorMapIO.cpp
        src/WorldObjectLayer.cpp
    )
    target_include_directories(TerrainLayeringTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(TerrainLayeringTests PRIVATE SDL3::SDL3)
    add_test(NAME TerrainLayeringTests COMMAND TerrainLayeringTests)
endif()

# ==================================
# Phase 15A: inventory supply transaction model
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/ShopInventoryModelTests.cpp")
    add_executable(ShopInventoryModelTests
        ../tests/ShopInventoryModelTests.cpp)
    target_include_directories(ShopInventoryModelTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME ShopInventoryModelTests COMMAND ShopInventoryModelTests)
endif()

# ==================================
# Phase 15B: reusable item catalog, bag, and spellbook
# Standard C++20 only; no SDL dependency.
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/ItemArchitectureTests.cpp")
    add_executable(ItemArchitectureTests
        ../tests/ItemArchitectureTests.cpp)
    target_include_directories(ItemArchitectureTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME ItemArchitectureTests COMMAND ItemArchitectureTests)
endif()

# Phase 15C: pure C++ pickup mapping, backpack, and health tests.
add_executable(WorldPickupVitalsTests
    ../tests/WorldPickupVitalsTests.cpp
)
target_include_directories(WorldPickupVitalsTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
add_test(NAME WorldPickupVitalsTests COMMAND WorldPickupVitalsTests)

# Phase 15C: world-object pickup .objects persistence smoke test.
add_executable(WorldObjectPickupSaveTests
    ../tests/WorldObjectPickupSaveTests.cpp
    src/WorldObjectLayer.cpp
)
target_include_directories(WorldObjectPickupSaveTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(WorldObjectPickupSaveTests PRIVATE SDL3::SDL3)
add_test(NAME WorldObjectPickupSaveTests COMMAND WorldObjectPickupSaveTests)

# ----------------------------------
# Phase 15D: animated campfire + starter melee weapon
# ----------------------------------
# Header-only attack controller; SDL3 is needed for its render interface.
# The tests remain independent of the full gameplay scene.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15DTests.cpp")
    add_executable(Phase15DTests
        ../tests/Phase15DTests.cpp
        src/WorldObjectLayer.cpp
    )
    target_include_directories(Phase15DTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(Phase15DTests PRIVATE SDL3::SDL3)
    add_test(NAME Phase15DTests COMMAND Phase15DTests)
endif()

# ----------------------------------
# Phase 15E: equipment tab + reserved gear slots
# Pure C++20 equipment tests; UI uses existing linked SDL3/SDL3_ttf targets.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15EEquipmentTabTests.cpp")
    add_executable(Phase15EEquipmentTabTests
        ../tests/Phase15EEquipmentTabTests.cpp
    )
    target_include_directories(Phase15EEquipmentTabTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase15EEquipmentTabTests COMMAND Phase15EEquipmentTabTests)
endif()

# ----------------------------------
# Phase 15H: expanded world pickups, gear and material inventory
# ----------------------------------
# The test ships in DreamBox_Phase15H_World_Gear_and_Materials.zip.
# This condition preserves compatibility with checkouts that do not
# yet contain the Phase 15H test source.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15H_GearPickupTests.cpp")
    add_executable(Phase15HGearTests
        ../tests/Phase15H_GearPickupTests.cpp
        src/WorldObjectLayer.cpp
    )
    target_include_directories(Phase15HGearTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(Phase15HGearTests PRIVATE SDL3::SDL3)
    add_test(NAME Phase15HGearTests COMMAND Phase15HGearTests)
endif()

# ----------------------------------
# Phase 15I.1: layered player equipment visuals
# ----------------------------------
# Tests are optional for checkouts that do not include this update yet.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15IEquipmentVisualTests.cpp")
    add_executable(Phase15IEquipmentVisualTests
        ../tests/Phase15IEquipmentVisualTests.cpp
    )
    target_include_directories(Phase15IEquipmentVisualTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(Phase15IEquipmentVisualTests PRIVATE SDL3::SDL3)
    add_test(NAME Phase15IEquipmentVisualTests COMMAND Phase15IEquipmentVisualTests)
endif()

# ----------------------------------
# Maintenance: Items directory migration (after Phase 15I.1)
# Tests canonical and compatibility header paths in the same compilation.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/ItemModuleLayoutTests.cpp")
    add_executable(ItemModuleLayoutTests
        ../tests/ItemModuleLayoutTests.cpp
    )
    target_include_directories(ItemModuleLayoutTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME ItemModuleLayoutTests COMMAND ItemModuleLayoutTests)
endif()

# ----------------------------------
# Phase 15I.2: equipment walking and swing pose tests
# ----------------------------------
# Header-only render helpers; SDL3 is needed for the linked drawing calls.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15I2DirectionalEquipmentTests.cpp")
    add_executable(Phase15I2DirectionalEquipmentTests
        ../tests/Phase15I2DirectionalEquipmentTests.cpp
    )
    target_include_directories(Phase15I2DirectionalEquipmentTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(Phase15I2DirectionalEquipmentTests PRIVATE SDL3::SDL3)
    add_test(NAME Phase15I2DirectionalEquipmentTests
        COMMAND Phase15I2DirectionalEquipmentTests)
endif()

# ----------------------------------
# Phase 15J: fireball range, collision, blast, mana, learned spell tests
# No SDL dependency: projectile simulation uses pure C++20.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase15JFireballTests.cpp")
    add_executable(Phase15JFireballTests
        ../tests/Phase15JFireballTests.cpp
    )
    target_include_directories(Phase15JFireballTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase15JFireballTests COMMAND Phase15JFireballTests)
endif()

# ----------------------------------
# Phase 16A: elemental spell registry and old Fireball regression
# No SDL/SDL_ttf required for this new test target.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase16ASpellRegistryTests.cpp")
    add_executable(Phase16ASpellRegistryTests
        ../tests/Phase16ASpellRegistryTests.cpp
    )
    target_include_directories(Phase16ASpellRegistryTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase16ASpellRegistryTests
        COMMAND Phase16ASpellRegistryTests)
endif()

# ----------------------------------
# Phase 16B: selectable elemental casting and unified Skills menu model
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase16BSkillCastingTests.cpp")
    add_executable(Phase16BSkillCastingTests
        ../tests/Phase16BSkillCastingTests.cpp)
    target_include_directories(Phase16BSkillCastingTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase16BSkillCastingTests COMMAND Phase16BSkillCastingTests)
endif()


# ----------------------------------
# Phase 16C: 30 elemental spell concepts (Fire, Frost, Lightning)
# Catalog and selection tests use C++20 only; SDL is not required.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase16CSpellConceptTests.cpp")
    add_executable(Phase16CSpellConceptTests
        ../tests/Phase16CSpellConceptTests.cpp
    )
    target_include_directories(Phase16CSpellConceptTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase16CSpellConceptTests COMMAND Phase16CSpellConceptTests)
endif()

# ----------------------------------
# Phase 16D: spell support compatibility, loadout, resolved casting,
# multiple projectiles and independent impact tests.
# All implementation is header-only C++20; SDL is not required.
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase16DSupportTests.cpp")
    add_executable(Phase16DSupportTests
        ../tests/Phase16DSupportTests.cpp
    )
    target_include_directories(Phase16DSupportTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase16DSupportTests COMMAND Phase16DSupportTests)
endif()

# ==================================
# Phase 17A: Slime enemy combat simulation (pure C++20)
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17ASlimeCombatTests.cpp")
    add_executable(Phase17ASlimeCombatTests
        ../tests/Phase17ASlimeCombatTests.cpp)
    target_include_directories(Phase17ASlimeCombatTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17ASlimeCombatTests COMMAND Phase17ASlimeCombatTests)
endif()

# Phase 17A: editor Slime object serialization and copy/paste regression.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17AWorldObjectTests.cpp")
    add_executable(Phase17AWorldObjectTests
        ../tests/Phase17AWorldObjectTests.cpp
        src/WorldObjectLayer.cpp)
    target_include_directories(Phase17AWorldObjectTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(Phase17AWorldObjectTests PRIVATE SDL3::SDL3)
    add_test(NAME Phase17AWorldObjectTests COMMAND Phase17AWorldObjectTests)
endif()

# ==================================
# Phase 17B: universal directional input and projectile aiming
# ==================================
# Header-only C++20 tests; SDL is not needed for this target.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17BAbilityAimTests.cpp")
    add_executable(Phase17BAbilityAimTests
        ../tests/Phase17BAbilityAimTests.cpp)
    target_include_directories(Phase17BAbilityAimTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17BAbilityAimTests COMMAND Phase17BAbilityAimTests)
endif()

# ==================================
# Phase 17C: resource bar and feedback logic
# ==================================
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17CCombatHudTests.cpp")
    add_executable(Phase17CCombatHudTests
        ../tests/Phase17CCombatHudTests.cpp)
    target_include_directories(Phase17CCombatHudTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17CCombatHudTests COMMAND Phase17CCombatHudTests)
endif()

# Phase 17E: three experimental spell forms (pure C++20 controller tests).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17EConceptSpellsTests.cpp")
    add_executable(Phase17EConceptSpellsTests
        ../tests/Phase17EConceptSpellsTests.cpp)
    target_include_directories(Phase17EConceptSpellsTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17EConceptSpellsTests COMMAND Phase17EConceptSpellsTests)
endif()

# ----------------------------------
# Phase 17F: three timed, ground-targeted elemental spells
# ----------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17FAdvancedConceptSpellsTests.cpp")
    add_executable(Phase17FAdvancedConceptSpellsTests
        ../tests/Phase17FAdvancedConceptSpellsTests.cpp)
    target_include_directories(Phase17FAdvancedConceptSpellsTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17FAdvancedConceptSpellsTests
        COMMAND Phase17FAdvancedConceptSpellsTests)
endif()

# Phase 17G: persistent wall, temporary root, and deterministic chain spell.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../tests/Phase17GBattlefieldSpellTests.cpp")
    add_executable(Phase17GBattlefieldSpellTests
        ../tests/Phase17GBattlefieldSpellTests.cpp)
    target_include_directories(Phase17GBattlefieldSpellTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include")
    add_test(NAME Phase17GBattlefieldSpellTests
        COMMAND Phase17GBattlefieldSpellTests)
endif()
