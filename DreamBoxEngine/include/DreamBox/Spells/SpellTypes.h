#pragma once

#include <cstdint>

namespace DreamBox
{
    // Persisted numeric IDs: never reorder existing entries.
    // Firebolt remains a legacy alias for the working Fireball spell.
    enum class SpellId : std::uint8_t
    {
        Fireball = 0,
        Firebolt = Fireball,
        HealingLight = 1,
        IceShard = 2,
        LightningBolt = 3,
        // Append new IDs; never renumber the original four.
        FlameWave = 4,
        FrostNova = 5,
        ArcLash = 6,
        // Phase 17F: append only; never renumber persisted IDs.
        Cinderfall = 7,
        IceBarrage = 8,
        Thunderburst = 9,
        // Phase 17G: preserve all earlier IDs; append the next three.
        InfernoWall = 10,
        CrystalPrison = 11,
        ChainSurge = 12,
        Count = 13
    };

    // Element and delivery are independent axes. A new element can reuse an
    // existing projectile/beam/area controller without inheriting fire logic.
    enum class SpellElement : std::uint8_t
    {
        None, Fire, Frost, Lightning
    };

    enum class SpellForm : std::uint8_t
    {
        Projectile, Nova, Beam, GroundArea, Barrier, Self, Summon, Cone
    };

    // Declarative intent only; no enemy status logic is applied in Phase 16A.
    enum class SpellStatus : std::uint8_t
    {
        None, Burning, Chilled, Shocked
    };
}
