#pragma once

#include "DreamBox/EditorMapIO.h"
#include "DreamBox/WorldObjectLayer.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

namespace DreamBox
{
    // Combined snapshots keep tile and object edits in ONE chronological undo stack.
    // API intentionally matches EditorHistory's call sites in EditorScene.
    class EditorCombinedHistory
    {
    public:
        using Map = EditorMapIO::Grid;
        explicit EditorCombinedHistory(WorldObjectLayer& objects,
                                       Map* ground = nullptr)
            : m_objects(objects), m_ground(ground) {}

        void Reset(const Map& map)
        {
            m_saved = Capture(map);
            m_pending.reset();
            m_undo.clear();
            m_redo.clear();
        }
        void MarkSaved(const Map& map) { m_saved = Capture(map); }
        bool IsDirty(const Map& map) const { return Capture(map) != m_saved; }
        void BeginStroke(const Map& map)
        {
            if (!m_pending) m_pending = Capture(map);
        }
        bool EndStroke(const Map& map)
        {
            if (!m_pending) return false;
            const Snapshot before = std::move(*m_pending);
            m_pending.reset();
            if (before == Capture(map)) return false;
            m_undo.push_back(before);
            if (m_undo.size() > 96) m_undo.erase(m_undo.begin());
            m_redo.clear();
            return true;
        }
        bool Undo(Map& map)
        {
            EndStroke(map);
            if (m_undo.empty()) return false;
            m_redo.push_back(Capture(map));
            Apply(map, m_undo.back());
            m_undo.pop_back();
            return true;
        }
        bool Redo(Map& map)
        {
            EndStroke(map);
            if (m_redo.empty()) return false;
            m_undo.push_back(Capture(map));
            Apply(map, m_redo.back());
            m_redo.pop_back();
            return true;
        }
        std::size_t UndoCount() const { return m_undo.size(); }
        std::size_t RedoCount() const { return m_redo.size(); }

    private:
        struct Snapshot
        {
            Map tiles;
            WorldObjectLayer::Snapshot objects;
            std::optional<Map> ground;
            bool operator==(const Snapshot&) const = default;
        };
        Snapshot Capture(const Map& map) const
        {
            return {map, m_objects.Objects(),
                    m_ground ? std::optional<Map>(*m_ground) : std::nullopt};
        }
        void Apply(Map& map, const Snapshot& snapshot)
        {
            map = snapshot.tiles;
            m_objects.Restore(snapshot.objects);
            if (m_ground && snapshot.ground) *m_ground = *snapshot.ground;
        }
        WorldObjectLayer& m_objects;
        Map* m_ground = nullptr;
        Snapshot m_saved{};
        std::optional<Snapshot> m_pending;
        std::vector<Snapshot> m_undo;
        std::vector<Snapshot> m_redo;
    };
}
