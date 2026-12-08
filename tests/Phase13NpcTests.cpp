#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/WorldObjectPhysics.h"
#include "DreamBox/NpcDialogueController.h"
#include <cassert>
#include <filesystem>

int main()
{
    using namespace DreamBox;
    WorldObjectLayer layer;
    assert(layer.Place("villager", 5, 6));
    assert(layer.Place("shopkeeper", 8, 6));
    assert(layer.At(5, 6)->type == "villager");
    assert(layer.At(8, 6)->type == "shopkeeper");
    assert(NpcDialogueController::IsNpc("villager"));
    assert(NpcDialogueController::IsNpc("shopkeeper"));
    assert(!NpcDialogueController::IsNpc("barrel"));
    assert(WorldObjectPhysics::IsSolid("villager"));
    assert(WorldObjectPhysics::IsSolid("shopkeeper"));
    assert(!WorldObjectPhysics::IsSolid("bush"));
    assert(!WorldObjectPhysics::IsSolid("campfire"));
    const auto folder = std::filesystem::temp_directory_path() /
        "dreambox_phase13_npc_test";
    std::filesystem::create_directories(folder);
    const auto map = folder / "npc_level.txt";
    std::string error;
    assert(layer.Write(map, error));
    WorldObjectLayer loaded;
    assert(loaded.Read(map, error));
    assert(loaded.Objects() == layer.Objects());
    std::filesystem::remove_all(folder);
}
