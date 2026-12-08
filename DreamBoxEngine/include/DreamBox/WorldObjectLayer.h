#pragma once

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_render.h>

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace DreamBox
{
    // Objects are stored independently from the legacy 32x18 character grid.
    // An object occupies one anchor cell; graphics are editor previews only.
    struct WorldObject
    {
        std::uint64_t id = 0;
        std::string type;
        int x = 0;
        int y = 0;
        int quarterTurns = 0; // clockwise 0..3

        bool operator==(const WorldObject&) const = default;
    };

    class WorldObjectLayer
    {
    public:
        using Snapshot = std::vector<WorldObject>;
        // Clipboard positions are relative to the selected area's upper-left.
        using Clipboard = std::vector<WorldObject>;

        const Snapshot& Objects() const { return m_objects; }
        void Restore(const Snapshot& objects);
        void Clear();
        static bool Supports(std::string_view type);

        const WorldObject* At(int x, int y) const;
        bool Place(std::string_view type, int x, int y);
        bool Erase(int x, int y);
        bool ClearRect(int x, int y, int width, int height);
        Clipboard CopyRect(int x, int y, int width, int height) const;
        bool PasteRect(const Clipboard& clipboard, int x, int y,
                       int width, int height);
        bool MoveRect(int srcX, int srcY, int width, int height,
                      int targetX, int targetY);
        bool RotateRect(int x, int y, int width, int height, bool clockwise);

        static std::filesystem::path SidecarPath(const std::filesystem::path& mapPath);
        static bool MoveSidecar(const std::filesystem::path& oldMap,
                                const std::filesystem::path& newMap,
                                std::string& error);
        bool Read(const std::filesystem::path& mapPath, std::string& error);
        bool Write(const std::filesystem::path& mapPath, std::string& error) const;

        void Render(SDL_Renderer* renderer, float originX, float originY,
                    float cellSize) const;
        static void DrawIcon(SDL_Renderer* renderer, std::string_view type,
                             const SDL_FRect& rect, int quarterTurns = 0,
                             Uint8 opacity = 255);

    private:
        static constexpr int Columns = 32;
        static constexpr int Rows = 18;
        static bool InBounds(int x, int y);
        std::uint64_t m_nextId = 1;
        Snapshot m_objects;
    };
}
