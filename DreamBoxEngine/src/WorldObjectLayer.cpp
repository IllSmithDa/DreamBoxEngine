#include "DreamBox/WorldObjectLayer.h"

#include <SDL3/SDL_blendmode.h>
#include <SDL3/SDL_timer.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <system_error>
#include <unordered_set>
#include <utility>

namespace DreamBox
{
    namespace
    {
        constexpr std::array<std::string_view, 20> Types{{
            "tree", "boulder", "barrel", "crate", "bush", "campfire",
            "villager", "shopkeeper", "slime",
            "health_potion_pickup", "mana_potion_pickup", "torch_pickup",
            "standing_torch", "iron_sword_pickup",
            "wooden_shield_pickup", "leather_cap_pickup", "leather_vest_pickup",
            "traveler_boots_pickup", "copper_ring_pickup", "iron_ore_pickup"
        }};
        constexpr std::string_view Magic = "DREAMBOX_OBJECTS_V1";
        bool Inside(int x, int y, int left, int top, int width, int height)
        {
            return x >= left && x < left + width &&
                   y >= top && y < top + height;
        }
        struct Sprite
        {
            std::array<std::string_view, 12> rows;
        };
        // Tiny original pixel-art placeholders. Spaces are transparent.
        const Sprite& Art(std::string_view type, int frame)
        {
            static const Sprite tree{{
                "    GGGG    ","  GGGGGGGG  "," GGGgGGGgGG "," GGGGGGGGGG ",
                "GGGGgGGGGGGG","GGGGGGGGGGGG"," GGGGGGGGGG ","  GGGgGGGG  ",
                "    WWWW    ","    WWWW    ","   WWwwWW   ","            "
            }};
            static const Sprite boulder{{
                "            ","    bbbbb   ","  bBBBBBBB  "," bBBLLLLBBb ",
                "bBBLLLLLBBBb","bBBLBBBBBBBb","bBBBBBBBBBBb","bBBBBBBBBBBb",
                " bBBBBBBBBb ","  bbbbbbbb  ","            ","            "
            }};
            static const Sprite barrel{{
                "            ","   YYYYYY   ","  YYWWWWYY  ","  YWWWWWWY  ",
                "  YWwWWwWY  ","  YYYYYYYY  ","  YWWWWWWY  ","  YWwWWwWY  ",
                "  YWWWWWWY  ","  YYWWWWYY  ","   YYYYYY   ","            "
            }};
            static const Sprite crate{{
                "            "," YYYYYYYYYY "," YWWWWWWWWY "," YWwWWWWwWY ",
                " YWWwWWwWWY "," YWWWwwWWWY "," YWWWwwWWWY "," YWWwWWwWWY ",
                " YWwWWWWwWY "," YWWWWWWWWY "," YYYYYYYYYY ","            "
            }};
            static const Sprite bush{{
                "            ","  GGG  GGG  "," GGGGGGGGGG ","GGGGgGGgGGGG",
                "GGGGGGGGGGGG","GGgGGGGGGgGG","GGGGGGGGGGGG"," GGGGGGGGGG ",
                "  GGGGGGGG  ","    GGGG    ","            ","            "
            }};
            static const Sprite campfire{{
                "            ","     O      ","    OOO     ","    OOoo    ",
                "   OOOOoo   ","   OOOOoo   ","    oooo    ","  WWYYYYWW  ",
                " WWWYYYYWWW ","  Ww    wW  ","            ","            "
            }};
            // Three lightweight flame frames for campsite fires. The logs
            // remain stationary while flames dance; no new PNG is required.
            static const Sprite campfireFrame1{{
                "      O     ","     OOO    ","    oOOOO   ","    OOooO   ",
                "   OOOOO    ","    OOOo    ","    oooo    ","  WWYYYYWW  ",
                " WWWYYYYWWW ","  Ww    wW  ","            ","            "
            }};
            static const Sprite campfireFrame2{{
                "   O        ","   OOO      ","    OOOo    ","   oOOOO    ",
                "    OOOO    ","    oOoo    ","    oooo    ","  WWYYYYWW  ",
                " WWWYYYYWWW ","  Ww    wW  ","            ","            "
            }};
            static const Sprite ironSwordPickup{{
                "            ","        LL  ","       LBL  ","      LBL   ",
                "     LBL    ","    LBL     ","   LBL      ","  YYY       ",
                "  WYW       ","   W        ","   W        ","            "
            }};
            // Additional equipment pickups reuse the same independent object layer.
            static const Sprite woodenShield{{
                "            ", "   YYYYYY   ", "  YWWWWWWY  ", "  YWBBBBWY  ",
                "  YWBBBBWY  ", "  YWBYBBWY  ", "  YWBYBBWY  ", "   YWBBWY   ",
                "   YWWWWY   ", "    YYYY    ", "     YY     ", "            "
            }};
            static const Sprite leatherCap{{
                "            ", "   NNNNNN   ", "  NNNNNNNN  ", " NNNNnnNNNN ",
                " NNNNNNNNNN ", " NNnnNNnnNN ", " NNNNNNNNNN ", "  NNNNNNNN  ",
                "  nNNNNNNn  ", "    nNNn    ", "            ", "            "
            }};
            static const Sprite leatherVest{{
                "            ", "  NN    NN  ", " NNNN  NNNN ", " NNNNNNNNNN ",
                " NNNNnnNNNN ", " NNNNnnNNNN ", "  NNNNNNNN  ", "  NNNNNNNN  ",
                "  NNNNNNNN  ", "  NNNNNNNN  ", "   nNNNNn   ", "            "
            }};
            static const Sprite boots{{
                "            ", "  NNN  NNN  ", "  NnN  NnN  ", "  NnN  NnN  ",
                "  NNN  NNN  ", "  NNN  NNN  ", "  NNN  NNN  ", " NNNN  NNNN ",
                " NnnN  NnnN ", " NNNN  NNNN ", " NNNN  NNNN ", "            "
            }};
            static const Sprite copperRing{{
                "            ", "    VVVV    ", "   VIIIVV   ", "   VIIIVV   ",
                "   IIIIII   ", "  III  III  ", "  II    II  ", "  II    II  ",
                "  III  III  ", "   IIIIII   ", "            ", "            "
            }};
            static const Sprite ironOrePickup{{
                "            ", "    LLLL    ", "   LBLLBB   ", "  bBBLLBBb  ",
                " bBBLLLBBBb ", " bBBBLLBBBb ", " bBBBBBBBBb ", "  bBBBBBBb  ",
                "   bBBBBb   ", "    bbbb    ", "            ", "            "
            }};
            // Friendly NPCs are original 12x12 placeholders. Future sprite
            // sheets can replace these without changing serialized IDs.
            static const Sprite villager{{
                "    HHHH    ", "   HHHHHH   ", "   HKKKKH   ", "   HkKKkH   ",
                "    KKKK    ", "    KKKK    ", "   tTTTTt   ", "  tTTTTTTt  ",
                "  tTTTTTTt  ", "   tTTTTt   ", "   CC  CC   ", "   CC  CC   "
            }};
            static const Sprite shopkeeper{{
                "    HHHH    ", "   HHHHHH   ", "   HKKKKH   ", "   HkKKkH   ",
                "    KKKK    ", "   MMMMMM   ", "  MMmmmmMM  ", "  MMSSSSMM  ",
                "  MMSSSSMM  ", "   MMMMMM   ", "   CC  CC   ", "   CC  CC   "
            }};
            // Hostile Slime: a 12x12 original icon. In the editor it is a
            // placed object; gameplay extracts it into the runtime AI model.
            static const Sprite slime{{
                "            ", "            ", "    ZZZZ    ", "  ZZZZZZZZ  ",
                " ZZZZZZZZZZ ", " ZZZZZZZZZZ ", "ZZZZDzZZDzZZ", "ZZZZDzZZDzZZ",
                "ZZZZZZZZZZZZ", "ZzzZZZZZZzzZ", " ZzzzzzzzzZ ", "  zzzzzzzz  "
            }};
            // Original 12x12 world pickups. Their asset IDs persist in
            // .objects files even after these placeholders are replaced.
            static const Sprite healthPotion{{
                "            ", "    YYYY    ", "    YYYy    ", "    LLLL    ",
                "   LLLLLL   ", "  LRRRRRRL  ", "  LRrRRrRL  ", "  LRRRRRRL  ",
                "  LRRRRRRL  ", "   LLLLLL   ", "            ", "            "
            }};
            static const Sprite manaPotion{{
                "            ", "    YYYY    ", "    YYYy    ", "    LLLL    ",
                "   LLLLLL   ", "  LUUUUUUL  ", "  LUuUUuUL  ", "  LUUUUUUL  ",
                "  LUUUUUUL  ", "   LLLLLL   ", "            ", "            "
            }};
            static const Sprite torchPickup{{
                "            ", "     O      ", "    OOO     ", "    OOoO    ",
                "     OOO    ", "     YY     ", "     WW     ", "     WW     ",
                "     Ww     ", "     WW     ", "     WW     ", "            "
            }};
            // Alternate flame frames for torches. Visual-only: no object
            // coordinates, inventory state, or save data change over time.
            static const Sprite torchPickupFlicker{{
                "            ", "      O     ", "     OO     ", "    OOoo    ",
                "    OOO     ", "     YY     ", "     WW     ", "     WW     ",
                "     Ww     ", "     WW     ", "     WW     ", "            "
            }};
            // The decorative torch is anchored in a stone stand. Unlike the
            // pickup, it cannot be added to the inventory by walking over it.
            static const Sprite standingTorch{{
                "     O      ", "    OOO     ", "    OOoO    ", "     OOO    ",
                "     YY     ", "     WW     ", "     WW     ", "     WW     ",
                "     WW     ", "    bBBb    ", "    BBBB    ", "   bBBBBb   "
            }};
            static const Sprite standingTorchFlicker{{
                "      O     ", "     OO     ", "    OOoo    ", "    OOO     ",
                "     YY     ", "     WW     ", "     WW     ", "     WW     ",
                "     WW     ", "    bBBb    ", "    BBBB    ", "   bBBBBb   "
            }};
            if (type == "health_potion_pickup") return healthPotion;
            if (type == "mana_potion_pickup") return manaPotion;
            if (type == "torch_pickup")
                return (frame % 2) ? torchPickupFlicker : torchPickup;
            if (type == "standing_torch")
                return (frame % 2) ? standingTorchFlicker : standingTorch;
            if (type == "campfire")
                return frame == 1 ? campfireFrame1 : (frame == 2 ? campfireFrame2 : campfire);
            if (type == "iron_sword_pickup") return ironSwordPickup;
            if (type == "wooden_shield_pickup") return woodenShield;
            if (type == "leather_cap_pickup") return leatherCap;
            if (type == "leather_vest_pickup") return leatherVest;
            if (type == "traveler_boots_pickup") return boots;
            if (type == "copper_ring_pickup") return copperRing;
            if (type == "iron_ore_pickup") return ironOrePickup;
            if (type == "tree") return tree;
            if (type == "boulder") return boulder;
            if (type == "barrel") return barrel;
            if (type == "crate") return crate;
            if (type == "bush") return bush;
            if (type == "slime") return slime;
            if (type == "villager") return villager;
            if (type == "shopkeeper") return shopkeeper;
            return campfire;
        }
        SDL_Color PixelColor(char c)
        {
            switch (c)
            {
            case 'G': return {55, 146, 80, 255};
            case 'g': return {31, 92, 60, 255};
            case 'W': return {125, 75, 44, 255};
            case 'w': return {80, 46, 32, 255};
            case 'Y': return {179, 116, 55, 255};
            case 'B': return {112, 127, 143, 255};
            case 'b': return {60, 77, 94, 255};
            case 'L': return {158, 172, 181, 255};
            case 'O': return {255, 180, 44, 255};
            case 'o': return {244, 84, 38, 255};
            case 'H': return {75, 49, 36, 255};  // dark hair
            case 'K': return {232, 178, 126, 255}; // skin
            case 'k': return {199, 134, 95, 255}; // skin shade
            case 'T': return {60, 150, 170, 255}; // villager tunic
            case 't': return {38, 91, 113, 255};
            case 'M': return {121, 81, 158, 255}; // merchant coat
            case 'm': return {85, 53, 126, 255};
            case 'S': return {222, 197, 142, 255}; // merchant apron
            case 'C': return {74, 54, 41, 255}; // boots
            case 'R': return {216, 67, 81, 255}; // health potion liquid
            case 'r': return {255, 151, 155, 255};
            case 'U': return {44, 105, 239, 255}; // mana potion liquid: blue
            case 'u': return {120, 185, 255, 255}; // mana liquid highlights
            case 'y': return {135, 95, 51, 255};
            case 'N': return {148, 96, 58, 255}; // brown leather
            case 'n': return {91, 54, 35, 255}; // leather shadow
            case 'I': return {215, 126, 67, 255}; // copper
            case 'i': return {154, 75, 37, 255}; // copper shadow
            case 'V': return {97, 184, 183, 255}; // ring stone
            case 'Z': return {109, 223, 92, 255}; // slime bright green
            case 'z': return {48, 147, 74, 255}; // slime dark green
            case 'D': return {29, 46, 43, 255}; // slime eyes
            default: return {0, 0, 0, 0};
            }
        }
    }

    bool WorldObjectLayer::InBounds(int x, int y)
    {
        return x >= 0 && y >= 0 && x < Columns && y < Rows;
    }
    bool WorldObjectLayer::Supports(std::string_view type)
    {
        return std::find(Types.begin(), Types.end(), type) != Types.end();
    }
    void WorldObjectLayer::Clear()
    {
        m_objects.clear();
        m_nextId = 1;
    }
    void WorldObjectLayer::Restore(const Snapshot& objects)
    {
        m_objects = objects;
        m_nextId = 1;
        for (const WorldObject& object : m_objects)
            m_nextId = std::max(m_nextId, object.id + 1);
    }
    const WorldObject* WorldObjectLayer::At(int x, int y) const
    {
        auto it = std::find_if(m_objects.begin(), m_objects.end(),
            [=](const WorldObject& o){ return o.x == x && o.y == y; });
        return it == m_objects.end() ? nullptr : &*it;
    }
    bool WorldObjectLayer::Place(std::string_view type, int x, int y)
    {
        if (!Supports(type) || !InBounds(x, y)) return false;
        if (const WorldObject* old = At(x, y); old && old->type == type) return false;
        Erase(x, y);
        m_objects.push_back({m_nextId++, std::string(type), x, y, 0});
        return true;
    }
    bool WorldObjectLayer::Erase(int x, int y)
    {
        const auto old = m_objects.size();
        std::erase_if(m_objects, [=](const WorldObject& o){
            return o.x == x && o.y == y;
        });
        return old != m_objects.size();
    }
    bool WorldObjectLayer::ClearRect(int x, int y, int width, int height)
    {
        const auto old = m_objects.size();
        std::erase_if(m_objects, [=](const WorldObject& o){
            return Inside(o.x, o.y, x, y, width, height);
        });
        return old != m_objects.size();
    }
    WorldObjectLayer::Clipboard WorldObjectLayer::CopyRect(
        int x, int y, int width, int height) const
    {
        Clipboard out;
        for (WorldObject o : m_objects)
            if (Inside(o.x, o.y, x, y, width, height))
            {
                o.id = 0;
                o.x -= x;
                o.y -= y;
                out.push_back(std::move(o));
            }
        return out;
    }
    bool WorldObjectLayer::PasteRect(const Clipboard& clipboard,
        int x, int y, int width, int height)
    {
        const Snapshot before = m_objects;
        ClearRect(x, y, width, height);
        for (const WorldObject& o : clipboard)
        {
            const int destX = x + o.x, destY = y + o.y;
            if (o.x >= 0 && o.y >= 0 && o.x < width && o.y < height &&
                InBounds(destX, destY) && Supports(o.type))
            {
                Erase(destX, destY);
                m_objects.push_back({m_nextId++, o.type, destX, destY, o.quarterTurns % 4});
            }
        }
        return before != m_objects;
    }
    bool WorldObjectLayer::MoveRect(int x, int y, int width, int height,
        int targetX, int targetY)
    {
        if (x == targetX && y == targetY) return false;
        if (!InBounds(targetX, targetY) ||
            !InBounds(targetX + width - 1, targetY + height - 1)) return false;
        const Snapshot before = m_objects;
        Snapshot moving;
        for (const auto& object : m_objects)
            if (Inside(object.x, object.y, x, y, width, height))
                moving.push_back(object);
        ClearRect(x, y, width, height);
        ClearRect(targetX, targetY, width, height);
        for (auto& object : moving)
        {
            object.x += targetX - x;
            object.y += targetY - y;
            m_objects.push_back(std::move(object)); // ID remains stable
        }
        return before != m_objects;
    }
    bool WorldObjectLayer::RotateRect(int x, int y, int width, int height,
        bool clockwise)
    {
        if (!InBounds(x, y) || !InBounds(x + height - 1, y + width - 1))
            return false;
        const Snapshot before = m_objects;
        Snapshot rotating;
        for (const auto& object : m_objects)
            if (Inside(object.x, object.y, x, y, width, height))
                rotating.push_back(object);
        ClearRect(x, y, width, height);
        ClearRect(x, y, height, width);
        for (auto& object : rotating)
        {
            const int oldX = object.x - x, oldY = object.y - y;
            const int nx = clockwise ? height - 1 - oldY : oldY;
            const int ny = clockwise ? oldX : width - 1 - oldX;
            object.x = x + nx;
            object.y = y + ny;
            object.quarterTurns = (object.quarterTurns + (clockwise ? 1 : 3)) % 4;
            m_objects.push_back(std::move(object)); // preserve stable ID
        }
        return before != m_objects;
    }

    std::filesystem::path WorldObjectLayer::SidecarPath(const std::filesystem::path& mapPath)
    {
        auto result = mapPath;
        result.replace_extension(".objects");
        return result;
    }
    bool WorldObjectLayer::MoveSidecar(const std::filesystem::path& oldMap,
        const std::filesystem::path& newMap, std::string& error)
    {
        error.clear();
        const auto source = SidecarPath(oldMap);
        const auto destination = SidecarPath(newMap);
        if (source == destination) return true;
        std::error_code ec;
        if (!std::filesystem::exists(source, ec))
        {
            if (ec) error = "Unable to inspect object metadata: " + ec.message();
            return !ec;
        }
        if (std::filesystem::exists(destination, ec))
        {
            error = "Destination object metadata already exists: " + destination.string();
            return false;
        }
        std::filesystem::rename(source, destination, ec);
        if (ec)
        {
            error = "Unable to move object metadata: " + ec.message();
            return false;
        }
        return true;
    }
    bool WorldObjectLayer::Read(const std::filesystem::path& mapPath,
        std::string& error)
    {
        error.clear();
        const auto path = SidecarPath(mapPath);
        std::error_code ec;
        if (!std::filesystem::exists(path, ec))
        {
            if (ec) { error = "Unable to inspect object file: " + ec.message(); return false; }
            Clear();
            return true; // old maps without .objects remain valid
        }
        std::ifstream file(path);
        if (!file)
        {
            error = "Unable to open object metadata: " + path.string();
            return false;
        }
        std::string magic;
        std::getline(file, magic);
        if (!magic.empty() && magic.back() == '\r') magic.pop_back();
        if (magic != Magic)
        {
            error = "Unsupported object metadata version: " + path.string();
            return false;
        }
        Snapshot loaded;
        std::unordered_set<std::uint64_t> ids;
        std::unordered_set<int> occupied;
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty()) continue;
            WorldObject o;
            std::istringstream stream(line);
            std::string extra;
            if (!(stream >> o.id >> o.type >> o.x >> o.y >> o.quarterTurns) ||
                (stream >> extra) || o.id == 0 ||
                o.id == std::numeric_limits<std::uint64_t>::max() ||
                !Supports(o.type) ||
                !InBounds(o.x, o.y) || o.quarterTurns < 0 || o.quarterTurns > 3 ||
                !ids.insert(o.id).second ||
                !occupied.insert(o.y * Columns + o.x).second ||
                loaded.size() >= 100000)
            {
                error = "Invalid object entry in " + path.string();
                return false;
            }
            loaded.push_back(std::move(o));
        }
        if (!file.eof() && file.fail())
        {
            error = "Error reading object metadata: " + path.string();
            return false;
        }
        Restore(loaded);
        return true;
    }
    bool WorldObjectLayer::Write(const std::filesystem::path& mapPath,
        std::string& error) const
    {
        error.clear();
        const auto path = SidecarPath(mapPath);
        const auto temp = std::filesystem::path(path.string() + ".tmp");
        {
            std::ofstream out(temp, std::ios::trunc);
            if (!out)
            {
                error = "Unable to write object metadata: " + temp.string();
                return false;
            }
            out << Magic << '\n';
            for (const WorldObject& object : m_objects)
                out << object.id << ' ' << object.type << ' '
                    << object.x << ' ' << object.y << ' '
                    << object.quarterTurns << '\n';
            out.flush();
            if (!out)
            {
                error = "Error flushing object metadata";
                return false;
            }
        }
        std::error_code ec;
        if (std::filesystem::exists(path, ec))
        {
            auto backup = std::filesystem::path(path.string() + ".bak");
            std::filesystem::copy_file(path, backup,
                std::filesystem::copy_options::overwrite_existing, ec);
            if (ec)
            {
                error = "Unable to back up object metadata: " + ec.message();
                return false;
            }
        }
        else if (ec)
        {
            error = "Unable to inspect object metadata: " + ec.message();
            return false;
        }
        std::filesystem::copy_file(temp, path,
            std::filesystem::copy_options::overwrite_existing, ec);
        if (ec)
        {
            error = "Unable to replace object metadata: " + ec.message();
            return false;
        }
        std::filesystem::remove(temp, ec);
        return true;
    }
    void WorldObjectLayer::DrawIcon(SDL_Renderer* renderer,
        std::string_view type, const SDL_FRect& rect,
        int quarterTurns, Uint8 opacity)
    {
        if (!renderer || !Supports(type)) return;
        SDL_BlendMode previous = SDL_BLENDMODE_NONE;
        SDL_GetRenderDrawBlendMode(renderer, &previous);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        // Time-based animation is independent of rendering FPS / VSync.
        // Existing torches keep their two frames; campfires cycle three.
        // Pickup art, props, and NPCs remain stationary.
        const int frame = type == "campfire"
            ? static_cast<int>((SDL_GetTicks() / 185u) % 3u)
            : (type == "torch_pickup" || type == "standing_torch")
                ? static_cast<int>((SDL_GetTicks() / 320u) % 2u)
                : 0;
        const auto& art = Art(type, frame);
        for (int y = 0; y < 12; ++y)
            for (int x = 0; x < 12; ++x)
            {
                SDL_Color color = PixelColor(art.rows[y][x]);
                if (!color.a) continue;
                int px = x, py = y;
                switch ((quarterTurns % 4 + 4) % 4)
                {
                case 1: px = 11 - y; py = x; break;
                case 2: px = 11 - x; py = 11 - y; break;
                case 3: px = y; py = 11 - x; break;
                default: break;
                }
                const SDL_FRect pixel{
                    rect.x + rect.w * static_cast<float>(px) / 12.0f,
                    rect.y + rect.h * static_cast<float>(py) / 12.0f,
                    rect.w / 12.0f + 0.12f, rect.h / 12.0f + 0.12f
                };
                SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, opacity);
                SDL_RenderFillRect(renderer, &pixel);
            }
        SDL_SetRenderDrawBlendMode(renderer, previous);
    }
    void WorldObjectLayer::Render(SDL_Renderer* renderer,
        float originX, float originY, float cellSize) const
    {
        for (const auto& object : m_objects)
        {
            const SDL_FRect rect{originX + object.x * cellSize + 1.0f,
                originY + object.y * cellSize + 1.0f,
                cellSize - 2.0f, cellSize - 2.0f};
            DrawIcon(renderer, object.type, rect, object.quarterTurns);
        }
    }
}
