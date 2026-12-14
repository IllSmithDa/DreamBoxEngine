#include "DreamBox/WorldObjectLayer.h"
#include "DreamBox/Items/WorldItemPickupData.h"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>
using namespace DreamBox;
int main(){
  WorldObjectLayer layer; std::string err;
  assert(WorldObjectLayer::Supports("health_potion_pickup"));
  assert(WorldObjectLayer::Supports("mana_potion_pickup"));
  assert(WorldObjectLayer::Supports("torch_pickup"));
  assert(!WorldObjectLayer::Supports("fake_pickup"));
  assert(WorldObjectLayer::Supports("standing_torch"));
  // Internal IDs remain stable for old map files. Decorations cannot be picked up.
  assert(WorldItemPickupData::Find("torch_pickup") != nullptr);
  assert(WorldItemPickupData::Find("standing_torch") == nullptr);
  assert(layer.Place("health_potion_pickup",5,6));
  assert(layer.Place("mana_potion_pickup",7,6));
  assert(layer.Place("torch_pickup",8,6));
  assert(layer.Place("standing_torch",9,6));
  auto map=std::filesystem::temp_directory_path()/"dreambox-worldpickup-test.txt";
  assert(layer.Write(map,err));
  WorldObjectLayer restored; assert(restored.Read(map,err));
  assert(restored.Objects()==layer.Objects());
  const auto icon=restored.At(5,6);
  assert(icon && icon->type=="health_potion_pickup");
  std::filesystem::remove(WorldObjectLayer::SidecarPath(map));
  std::filesystem::remove(std::filesystem::path(WorldObjectLayer::SidecarPath(map).string()+".bak"));
  std::cout<<"World pickups round-trip test passed\n";
}
