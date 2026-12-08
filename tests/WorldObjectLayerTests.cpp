#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/EditorCombinedHistory.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <string>

int main()
{
    using DreamBox::WorldObjectLayer;
    WorldObjectLayer layer;
    assert(layer.Place("tree", 3, 4));
    assert(layer.Place("crate", 4, 4));
    assert(!layer.Place("crate", 4, 4));
    assert(!layer.Place("unknown_npc", 7, 7));
    assert(!layer.Place("tree", 32, 0));
    assert(layer.Objects().size() == 2);
    const auto originalTreeId = layer.At(3, 4)->id;
    const auto originalCrateId = layer.At(4, 4)->id;

    auto clip = layer.CopyRect(3, 4, 2, 1);
    assert(clip.size() == 2);
    assert(layer.RotateRect(3, 4, 2, 1, true));
    assert(layer.At(3, 4) && layer.At(3, 4)->type == "tree");
    assert(layer.At(3, 5) && layer.At(3, 5)->type == "crate");
    assert(layer.At(3, 5)->quarterTurns == 1);
    assert(layer.At(3, 4)->id == originalTreeId);
    assert(layer.At(3, 5)->id == originalCrateId);
    assert(layer.MoveRect(3, 4, 1, 2, 4, 4));
    assert(!layer.At(3, 4));
    assert(layer.At(4, 4));
    assert(layer.At(4, 5));
    assert(layer.At(4, 4)->id == originalTreeId);
    assert(layer.At(4, 5)->id == originalCrateId);
    assert(!layer.MoveRect(4, 4, 1, 2, 31, 17));
    assert(layer.PasteRect(clip, 6, 6, 2, 1));
    assert(layer.At(6, 6) && layer.At(7, 6));
    assert(layer.At(6, 6)->id != layer.At(4, 4)->id);

    DreamBox::EditorMapIO::Grid tiles = DreamBox::EditorMapIO::Blank();
    DreamBox::EditorCombinedHistory history(layer);
    history.Reset(tiles);
    history.BeginStroke(tiles);
    assert(layer.Place("boulder", 10, 8));
    tiles[2][2] = '#';
    assert(history.EndStroke(tiles));
    assert(history.UndoCount() == 1);
    assert(history.Undo(tiles));
    assert(!layer.At(10, 8) && tiles[2][2] == '.');
    assert(history.Redo(tiles));
    assert(layer.At(10, 8) && tiles[2][2] == '#');
    history.MarkSaved(tiles);
    assert(!history.IsDirty(tiles));
    assert(layer.Erase(10, 8));
    assert(history.IsDirty(tiles));

    const auto folder = std::filesystem::temp_directory_path() /
        "dreambox_world_object_test_data";
    std::filesystem::create_directories(folder);
    const auto map = folder / "test_level.txt";
    std::string error;
    assert(layer.Write(map, error));
    WorldObjectLayer restored;
    assert(restored.Read(map, error));
    assert(restored.Objects() == layer.Objects());
    assert(restored.At(6, 6));
    const auto renamedMap = folder / "renamed_level.txt";
    assert(WorldObjectLayer::MoveSidecar(map, renamedMap, error));
    assert(!std::filesystem::exists(WorldObjectLayer::SidecarPath(map)));
    WorldObjectLayer renamed;
    assert(renamed.Read(renamedMap, error));
    assert(renamed.Objects() == layer.Objects());

    const auto corruptPath = folder / "bad.txt";
    { std::ofstream out(WorldObjectLayer::SidecarPath(corruptPath));
      out << "BAD_FORMAT\n1 tree 4 2 0\n"; }
    assert(!restored.Read(corruptPath, error));
    assert(!error.empty());
    std::filesystem::remove_all(folder);
}
