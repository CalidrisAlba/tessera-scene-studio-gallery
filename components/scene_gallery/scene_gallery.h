#pragma once
#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"

#include <string>
#include <vector>

namespace esphome::scene_gallery {

// One scene of the gallery, as the add-on sends it and the sync script's naming fills it in.
struct Scene {
  std::string key;      // the option it came from ("" for the tile's own entity)
  std::string entity;   // scene.living_room_relax, what a tap turns on
  std::string name;     // the scene's friendly name
  std::string picture;  // /local/<folder>/<scene>.jpeg, by the sync script's naming
  std::string state;    // the moment the scene last ran, an ISO time, or unknown/unavailable
};

// The plugin: one tile (a room's scene gallery) and one card (the same scenes large).
class SceneGalleryPlugin : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // The card cannot read the options of the tile it was opened from, so the tile hands its scenes
  // over on the way, and the card reads them in open().
  void open(const std::vector<Scene> &scenes, const std::string &entity, int tile) {
    opened_ = scenes;
    tessera::open_card(plugin_id(), "scenes", entity, tile);
  }
  const std::vector<Scene> &opened() const { return opened_; }

 private:
  std::vector<Scene> opened_;
};

}  // namespace esphome::scene_gallery
