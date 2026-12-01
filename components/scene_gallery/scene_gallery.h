// The plugin behind the manifest: a room's scenes (Scene Studio) as keys on a tile, and the same
// scenes on a card when a finger taps beside the keys. See README.md for the whole picture.
#pragma once

#include "esphome/core/component.h"
#include "esphome/components/smart_display/plugin_api.h"

namespace esphome::scene_gallery {

// One scene, in fixed fields: the gallery keeps its scenes in one tessera::List, which is one
// block in PSRAM, never many small strings in the memory inside the chip that Wi-Fi and a
// picture's download need (docs/PLUGINS.md, "Memory", as the official plugins keep theirs).
// The sizes follow the app: a name is cut at 48 bytes, a picture's path at 72, a state at 32.
struct Scene {
  char key[10];      // the option the scene came from ("" for the tile's own entity)
  char entity[48];   // scene.living_room_relax, what a tap turns on
  char name[48];     // the scene's friendly name, or "" to fall back to the entity's own part
  char picture[72];  // /local/<folder>/<object id>.jpeg, by the sync script's naming
  char state[32];    // the moment the scene last ran (an ISO time), or unknown/unavailable
};

// How the scene that ran last is marked ("Mark of the last scene"): a bar across the top of its
// key, a bar across its bottom (under the name, or under the picture when the names are off), or
// a small frame around it.
enum MarkStyle {
  MARK_BAR = 0,
  MARK_BOTTOM = 1,
  MARK_FRAME = 2,
};

// The plugin: one tile (a room's scene gallery) and one card (the same scenes large).
class SceneGalleryPlugin : public Component, public tessera::Plugin {
 public:
  void setup() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  // The card cannot read the options of the tile it was opened from, so the tile hands its scenes
  // over on the way, and the card reads them in open(). It hands its two keys settings the same
  // way: what the last scene's mark looks like, and whether a stop key belongs at the end. They
  // travel with the call, for they are the tile's own: two gallery tiles on one screen may want
  // them differently, and settings kept here would be the last tile's for every card.
  void open(const tessera::List<Scene> &scenes, const char *entity, int tile, MarkStyle mark, bool stop) {
    opened_ = scenes;
    mark_style = mark;
    stop_key = stop;
    tessera::open_card(plugin_id(), "scenes", entity, tile);
  }
  const tessera::List<Scene> &opened() const { return opened_; }

  // Set by the tile that opens the card (a card cannot read the options).
  MarkStyle mark_style = MARK_FRAME;  // the mark of the scene that ran last
  bool stop_key = false;              // a last key that stops Scene Studio's dynamic lights

 private:
  tessera::List<Scene> opened_;  // what the tile handed over, until the card closes
};

}  // namespace esphome::scene_gallery
