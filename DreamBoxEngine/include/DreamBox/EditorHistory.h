#pragma once

#include "DreamBox/EditorMapIO.h"

#include <cstddef>
#include <utility>
#include <vector>

namespace DreamBox
{
    // Pure C++ editor history: independent from SDL and gameplay state.
    // A complete mouse drag is recorded as one step, even if it paints
    // many cells. Up to MaxSteps edits are retained in each direction.
    class EditorHistory
    {
    public:
        using Grid = EditorMapIO::Grid;
        static constexpr std::size_t MaxSteps = 100;

        void Reset(const Grid& current)
        {
            m_undo.clear();
            m_redo.clear();
            m_strokeActive = false;
            m_savedGrid = current;
        }

        // Saving updates the clean baseline but keeps Undo/Redo history.
        void MarkSaved(const Grid& current)
        {
            m_savedGrid = current;
        }

        bool IsDirty(const Grid& current) const
        {
            return current != m_savedGrid;
        }

        bool IsStrokeActive() const
        {
            return m_strokeActive;
        }

        void BeginStroke(const Grid& current)
        {
            if (m_strokeActive)
            {
                return;
            }
            m_before = current;
            m_strokeActive = true;
        }

        // Returns false for a stroke that made no effective changes.
        bool EndStroke(const Grid& current)
        {
            if (!m_strokeActive)
            {
                return false;
            }
            m_strokeActive = false;
            if (m_before == current)
            {
                return false;
            }
            PushUndo(Step{m_before, current});
            m_redo.clear();
            return true;
        }

        bool Undo(Grid& current)
        {
            EndStroke(current);
            if (m_undo.empty())
            {
                return false;
            }
            Step step = std::move(m_undo.back());
            m_undo.pop_back();
            current = step.before;
            m_redo.push_back(std::move(step));
            return true;
        }

        bool Redo(Grid& current)
        {
            EndStroke(current);
            if (m_redo.empty())
            {
                return false;
            }
            Step step = std::move(m_redo.back());
            m_redo.pop_back();
            current = step.after;
            PushUndo(std::move(step));
            return true;
        }

        std::size_t UndoCount() const { return m_undo.size(); }
        std::size_t RedoCount() const { return m_redo.size(); }

    private:
        struct Step
        {
            Grid before;
            Grid after;
        };

        void PushUndo(Step step)
        {
            if (m_undo.size() == MaxSteps)
            {
                m_undo.erase(m_undo.begin());
            }
            m_undo.push_back(std::move(step));
        }

        Grid m_savedGrid{};
        Grid m_before{};
        bool m_strokeActive = false;
        std::vector<Step> m_undo;
        std::vector<Step> m_redo;
    };
}
