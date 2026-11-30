// Scene gallery: a room's scenes as keys with their pictures. The tile shows as many keys as fit
// (a small tile a few, a full page all eight), a tap on a key turns the scene on, a tap beside the
// keys opens the card that shows them large. The scene that ran last wears an accent bar: a scene's
// state is the moment it last ran, an ISO time that begins with the year ("2026-11-30 ..."), while
// unknown and unavailable begin with a letter.
#include "scene_gallery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace esphome::scene_gallery {

using tessera::Font;
namespace ui = tessera::ui;

static constexpr size_t SLOTS = 8;  // the tile's own scene and the seven options

// A scene's picture address. Under /local/, by the sync script's naming (the object id of its
// entity), or through the sync integration's image entity (image.<object id>), at the address that
// passes the add-on's Supervisor proxy: it forwards paths under /api/ alone, so a picture under
// /local/ never reaches a tile when Tessera runs as the add-on (HAOS, Supervised).
static void picture_of(const char *folder, const char *entity, char *out, size_t size,
                       bool entity_pictures) {
  static const char DOMAIN[] = "scene.";
  const char *id = entity;
  if (strncmp(id, DOMAIN, sizeof(DOMAIN) - 1) == 0) {
    id += sizeof(DOMAIN) - 1;
  }
  if (entity_pictures) {
    snprintf(out, size, "/api/image_proxy/image.%s", id);
  } else {
    snprintf(out, size, "/local/%s/%s.jpeg", folder, id);
  }
}

// A scene's state says it ran: an ISO time begins with the year, a digit; unknown and unavailable
// begin with a letter.
static bool ran(const char *state) { return state[0] >= '0' && state[0] <= '9'; }

// The name to draw for a scene before its data came: the tail of its entity id.
static const char *fallback_name(const char *entity) {
  const char *dot = strchr(entity, '.');
  return dot ? dot + 1 : entity;
}

// One key: a place for the picture, the scene's name, and the accent bar of the active scene.
struct Key {
  lv_obj_t *picture = nullptr;
  lv_obj_t *name = nullptr;
  lv_obj_t *bar = nullptr;
  int x = 0, y = 0, w = 0, h = 0;  // its rectangle, for the tap
  bool made = false;               // the card builds only as many keys as it has scenes
  bool shown = false;
};

// Reads a part of the tile's data: its state and its name. A part that is not there (a slot nobody
// filled) leaves the scene as it was.
static void read_part(JsonVariantConst part, Scene &scene) {
  if (part["state"].is<const char *>()) {
    snprintf(scene.state, sizeof(scene.state), "%s", part["state"].as<const char *>());
  }
  if (part["name"].is<const char *>()) {
    snprintf(scene.name, sizeof(scene.name), "%s", part["name"].as<const char *>());
  }
}

// Places a key in its cell of the grid. With pictures: the picture above, the name under it.
// Without (a board with no memory for pictures, or names off): the name alone, centered, in the
// largest font that fits.
static void place_key(Key &key, int x, int y, int w, int h, bool show_names, bool has_pictures) {
  key.x = x;
  key.y = y;
  key.w = w;
  key.h = h;
  const int bar_h = ui::px(3);
  if (has_pictures && key.picture) {
    const int name_h = show_names ? ui::line_height(Font::BODY) : 0;
    const int pad = name_h ? ui::px(3) : 0;
    lv_obj_set_pos(key.picture, x, y);
    lv_obj_set_size(key.picture, w, std::max(1, h - name_h - pad));
    if (show_names) {
      ui::set_font(key.name, Font::BODY);
      lv_obj_set_pos(key.name, x, y + h - name_h);
      lv_obj_set_size(key.name, w, name_h);
    }
  }
  if (!has_pictures || !show_names) {
    const Font face = h >= ui::line_height(Font::HEADLINE) * 3 ? Font::HEADLINE : Font::BODY_LARGE;
    ui::set_font(key.name, face);
    const int line = ui::line_height(face);
    lv_obj_set_pos(key.name, x, y + (h - line) / 2);
    lv_obj_set_size(key.name, w, line);
  }
  lv_obj_set_pos(key.bar, x, y);
  lv_obj_set_size(key.bar, w, bar_h);
}

// Fills a key with its scene: the name, the picture, and the bar of the scene that ran last.
static void fill_key(Key &key, const Scene &scene, bool active, bool has_pictures) {
  ui::set_text(key.name, scene.name[0] ? scene.name : fallback_name(scene.entity));
  if (has_pictures && key.picture) {
    ui::set_picture(key.picture, scene.picture, tessera::Fit::COVER);
  }
  if (active) {
    lv_obj_remove_flag(key.bar, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(key.bar, LV_OBJ_FLAG_HIDDEN);
  }
}

static void show_key(Key &key, bool shown) {
  key.shown = shown;
  if (shown) {
    lv_obj_remove_flag(key.name, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(key.bar, LV_OBJ_FLAG_HIDDEN);
    if (key.picture) {
      lv_obj_remove_flag(key.picture, LV_OBJ_FLAG_HIDDEN);
    }
  } else {
    lv_obj_add_flag(key.name, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(key.bar, LV_OBJ_FLAG_HIDDEN);
    if (key.picture) {
      lv_obj_add_flag(key.picture, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

// The scene that ran last, or scenes.size() when none did. States are ISO times: the newest is the
// lexicographically greatest.
static size_t active_of(const tessera::List<Scene> &scenes) {
  size_t active = scenes.size();
  for (size_t i = 0; i < scenes.size(); ++i) {
    if (ran(scenes[i].state) &&
        (active >= scenes.size() || strcmp(scenes[i].state, scenes[active].state) > 0)) {
      active = i;
    }
  }
  return active;
}

// The tile: a grid of the room's scenes, as many keys as fit.
class GalleryTile : public tessera::Tile {
 public:
  explicit GalleryTile(SceneGalleryPlugin *plugin) : plugin_(plugin) {}

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    tile_ = c.tile;
    snprintf(folder_, sizeof(folder_), "%s", c.options["folder"] | "scene-gallery");
    show_names_ = c.options["show_names"] | true;
    entity_pictures_ = c.options["entity_pictures"] | false;
    has_pictures_ = ui::pictures();

    // The tile's own entity is scene 1; the options chose scenes 2 to 8.
    slots_[0].key[0] = '\0';
    snprintf(slots_[0].entity, sizeof(slots_[0].entity), "%s", c.entity ? c.entity : "");
    for (size_t i = 1; i < SLOTS; ++i) {
      char option[10];
      snprintf(option, sizeof(option), "scene_%u", static_cast<unsigned>(i + 1));
      snprintf(slots_[i].key, sizeof(slots_[i].key), "%s", option);
      snprintf(slots_[i].entity, sizeof(slots_[i].entity), "%s", c.options[option] | "");
    }

    gap_ = ui::px(ui::large() ? 8 : 5);
    // A key a finger can hit: about 11 mm. How many fit decides how many scenes the tile shows.
    const int min_cell = ui::mm(11);
    cols_cap_ = std::max(1, std::min((int) SLOTS, width_ / std::max(1, min_cell)));
    rows_cap_ = std::max(1, std::min((int) SLOTS, height_ / std::max(1, min_cell)));

    for (size_t i = 0; i < SLOTS; ++i) {
      Key &key = keys_[i];
      key.made = true;
      key.bar = ui::block(c.parent, theme::ACCENT);
      if (has_pictures_) {
        key.picture = ui::picture(c.parent);
      }
      key.name = ui::label(c.parent, Font::BODY, theme::INK_SOFT);
      show_key(key, false);
    }

    hint_ = ui::label(c.parent, Font::BODY, theme::MUTED);
    lv_obj_set_width(hint_, width_);
    lv_obj_set_style_text_align(hint_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(hint_, 0, (height_ - ui::line_height(Font::BODY)) / 2);
    ui::set_text(hint_, plugin_->text("choose"));
    show_hint(true);
  }

  void on_state(JsonObjectConst data) override {
    scenes_.clear();
    const bool waiting = data["wait"].is<const char *>();
    for (size_t i = 0; i < SLOTS; ++i) {
      if (slots_[i].entity[0] == '\0') {
        continue;  // nobody chose a scene for this slot
      }
      Scene scene{};
      snprintf(scene.key, sizeof(scene.key), "%s", slots_[i].key);
      snprintf(scene.entity, sizeof(scene.entity), "%s", slots_[i].entity);
      if (scene.key[0] == '\0') {
        read_part(data, scene);  // the tile's own entity
      } else {
        read_part(data["entities"][scene.key], scene);
      }
      picture_of(folder_, scene.entity, scene.picture, sizeof(scene.picture), entity_pictures_);
      scenes_.push_back(scene);
    }

    show_hint(waiting || scenes_.empty());
    const size_t shown = std::min(scenes_.size(), capacity());
    if (shown == 0) {
      for (auto &key : keys_) {
        show_key(key, false);
      }
      return;
    }

    // The grid of the keys: as square as the tile allows.
    const int n = (int) shown;
    int cols = std::max(1, (int) std::ceil(std::sqrt((double) n * width_ / std::max(1, height_))));
    cols = std::min(cols, cols_cap_);
    int rows = (n + cols - 1) / cols;
    while (rows > rows_cap_ && cols < cols_cap_) {
      cols++;
      rows = (n + cols - 1) / cols;
    }
    const int cw = std::max(1, (width_ - (cols - 1) * gap_) / cols);
    const int ch = std::max(1, (height_ - (rows - 1) * gap_) / rows);
    for (int i = 0; i < (int) SLOTS; ++i) {
      if (i < n) {
        place_key(keys_[i], (i % cols) * (cw + gap_), (i / cols) * (ch + gap_), cw, ch, show_names_,
                  has_pictures_);
        show_key(keys_[i], true);
      } else {
        show_key(keys_[i], false);
      }
    }

    const size_t active = active_of(scenes_);
    for (int i = 0; i < n; ++i) {
      fill_key(keys_[i], scenes_[i], (size_t) i == active, has_pictures_);
    }
  }

  void on_tick(uint32_t epoch) override {}

  void on_theme() override {
    ui::set_color(hint_, theme::MUTED);
    for (auto &key : keys_) {
      ui::set_color(key.name, theme::INK_SOFT);
      ui::set_fill(key.bar, tessera::Tone::NORMAL, theme::ACCENT);
    }
  }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (p.x >= 0 && p.y >= 0) {
      for (size_t i = 0; i < SLOTS; ++i) {
        const Key &key = keys_[i];
        if (!key.shown) {
          continue;
        }
        if (p.x >= key.x && p.x < key.x + key.w && p.y >= key.y && p.y < key.y + key.h) {
          if (i < scenes_.size() && scenes_[i].entity[0]) {
            tessera::action("scene.turn_on", scenes_[i].entity);
          }
          return;  // one tap does one thing
        }
      }
    }
    if (!scenes_.empty()) {
      plugin_->open(scenes_, slots_[0].entity, tile_);  // a tap beside the keys: the card
    }
  }

 private:
  size_t capacity() const { return std::min<size_t>(SLOTS, (size_t) (cols_cap_ * rows_cap_)); }

  void show_hint(bool shown) {
    if (shown) {
      lv_obj_remove_flag(hint_, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(hint_, LV_OBJ_FLAG_HIDDEN);
    }
  }

  // The slots in fixed fields, and the scenes in one tessera::List: one block in PSRAM, never many
  // small strings in the memory inside the chip (docs/PLUGINS.md, "Memory").
  struct Slot {
    char key[10];
    char entity[48];
  };

  SceneGalleryPlugin *plugin_;
  int width_ = 0, height_ = 0, tile_ = -1;
  int gap_ = 0, cols_cap_ = 1, rows_cap_ = 1;
  bool show_names_ = true, entity_pictures_ = false, has_pictures_ = false;
  char folder_[40];
  Slot slots_[SLOTS]{};
  tessera::List<Scene> scenes_;
  Key keys_[SLOTS];
  lv_obj_t *hint_ = nullptr;
};

// The card: the same scenes large, one key a finger cannot miss. The tile handed its scenes over
// when it opened the card (a card cannot read the tile's options); on_state keeps them fresh.
class ScenesCard : public tessera::Card {
 public:
  explicit ScenesCard(SceneGalleryPlugin *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    width_ = c.width;
    height_ = c.height;
    has_pictures_ = ui::pictures();
    scenes_ = plugin_->opened();

    if (scenes_.empty()) {
      hint_ = ui::label(c.parent, Font::BODY, theme::MUTED);
      lv_obj_set_width(hint_, width_);
      lv_obj_set_style_text_align(hint_, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(hint_, 0, (height_ - ui::line_height(Font::BODY)) / 2);
      ui::set_text(hint_, plugin_->text("choose"));
      return;
    }

    gap_ = ui::px(ui::large() ? 10 : 6);
    const int n = (int) scenes_.size();
    const int cols = width_ >= height_ ? 2 : 1;
    const int rows = (n + cols - 1) / cols;
    const int cw = std::max(1, (width_ - (cols - 1) * gap_) / cols);
    const int ch = std::max(1, (height_ - (rows - 1) * gap_) / rows);
    const int name_h = ui::line_height(Font::BODY_LARGE);
    const int pad = ui::px(4);
    for (int i = 0; i < n && i < (int) SLOTS; ++i) {
      Key &key = keys_[i];
      const int x = (i % cols) * (cw + gap_), y = (i / cols) * (ch + gap_);
      key.made = true;
      key.shown = true;
      key.x = x;
      key.y = y;
      key.w = cw;
      key.h = ch;
      key.bar = ui::block(c.parent, theme::ACCENT);
      if (has_pictures_) {
        key.picture = ui::picture(c.parent);
        lv_obj_set_pos(key.picture, x, y);
        lv_obj_set_size(key.picture, cw, std::max(1, ch - name_h - pad));
      }
      key.name = ui::label(c.parent, Font::BODY_LARGE, theme::INK);
      lv_obj_set_pos(key.name, x, y + ch - name_h);
      lv_obj_set_size(key.name, cw, name_h);
      lv_obj_set_pos(key.bar, x, y);
      lv_obj_set_size(key.bar, cw, ui::px(4));
    }
    fill();
  }

  void on_state(JsonObjectConst data) override {
    if (scenes_.empty()) {
      return;
    }
    // What changed since the tile opened the card: the states and the names.
    for (auto &scene : scenes_) {
      if (scene.key[0] == '\0') {
        read_part(data, scene);
      } else {
        read_part(data["entities"][scene.key], scene);
      }
    }
    fill();
  }

  void on_tick(uint32_t epoch) override {}

  void on_theme() override {
    if (hint_) {
      ui::set_color(hint_, theme::MUTED);
    }
    for (size_t i = 0; i < scenes_.size() && i < SLOTS; ++i) {
      ui::set_color(keys_[i].name, theme::INK);
      ui::set_fill(keys_[i].bar, tessera::Tone::NORMAL, theme::ACCENT);
    }
  }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (p.x < 0 || p.y < 0) {
      return;
    }
    for (size_t i = 0; i < scenes_.size() && i < SLOTS; ++i) {
      const Key &key = keys_[i];
      if (p.x >= key.x && p.x < key.x + key.w && p.y >= key.y && p.y < key.y + key.h) {
        if (scenes_[i].entity[0]) {
          tessera::action("scene.turn_on", scenes_[i].entity);
        }
        return;
      }
    }
  }

 private:
  void fill() {
    const size_t active = active_of(scenes_);
    for (size_t i = 0; i < scenes_.size() && i < SLOTS; ++i) {
      fill_key(keys_[i], scenes_[i], i == active, has_pictures_);
    }
  }

  SceneGalleryPlugin *plugin_;
  int width_ = 0, height_ = 0, gap_ = 0;
  bool has_pictures_ = false;
  tessera::List<Scene> scenes_;
  Key keys_[SLOTS];
  lv_obj_t *hint_ = nullptr;
};

void SceneGalleryPlugin::setup() {
  add_tile("room", [this] { return new GalleryTile(this); });
  add_card("scenes", [this] { return new ScenesCard(this); });
}

}  // namespace esphome::scene_gallery
