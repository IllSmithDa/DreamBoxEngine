#pragma once

#include "DreamBox/Spells/SpellTypes.h"
#include "DreamBox/Spells/SpellTags.h"

#include <string_view>

namespace DreamBox
{
    struct SpellStats
    {
        int manaCost = 0;
        float cooldownSeconds = 0.0f;
        float travelSpeed = 0.0f;
        float maxRange = 0.0f;
        float projectileRadius = 0.0f;
        float blastRadius = 0.0f;
        float blastDuration = 0.0f;
        // Damage is deliberately deferred until hostile combat exists.
        // A nonzero value here must not be mistaken for applied damage.
        float baseDamage = 0.0f;
    };

    struct SpellDefinition
    {
        SpellId id{};
        std::string_view key;         // stable save/network key
        std::string_view name;        // inventory text
        std::string_view description;
        SpellElement element = SpellElement::None;
        SpellForm form = SpellForm::Self;
        SpellTagMask tags = 0;
        SpellStatus intendedStatus = SpellStatus::None;
        SpellStats stats{};
        bool castImplemented = false; // false = prototype/registry only
    };
}
