// Scene gallery: a room's scenes as keys with their pictures. The tile shows as many keys as fit
// (a small tile a few, a full page all eight), a tap on a key turns the scene on, a tap beside the
// keys opens the card that shows them large. The scene that ran last wears a mark: a bar across
// the top of its key, a bar across its bottom, or a small frame around it (the "Mark" option; the
// frame is the default).
// With the "Stop dynamic lights" option on, one more key at the end stops Scene Studio's dynamic
// lights. A scene's state is the moment it last ran, an ISO time that begins with the year
// ("2026-11-30 ..."), while unknown and unavailable begin with a letter. A lights-off key (a
// scene.*_off entity of the sync integration) runs like a scene and wears the power icon where a
// picture would be.
#include "scene_gallery.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace esphome::scene_gallery {

using tessera::Font;
namespace ui = tessera::ui;

static constexpr size_t SLOTS = 8;  // the tile's own scene and the seven options

// The icon of the stop key, of Tessera's own set: "stop".
static constexpr uint32_t STOP_ICON = 0xF04DB;

// The icon of the lights-off keys, of Tessera's own set: "power-standby".
static constexpr uint32_t OFF_ICON = 0xF0906;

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

// One of the Scene Gallery Sync integration's lights-off keys: it runs like a scene (Home
// Assistant writes the moment into its state, so it takes the mark of the scene that ran last),
// but its id always ends in _off. It wears an icon instead of a picture, for it has none.
static bool is_off_key(const char *entity) {
  const char *tail = fallback_name(entity);
  const size_t len = strlen(tail);
  return len > 4 && strcmp(tail + len - 4, "_off") == 0;
}

// One key: a place for the picture, the scene's name, the icon of the stop key, and the mark of
// the scene that ran last.
struct Key {
  lv_obj_t *picture = nullptr;
  lv_obj_t *name = nullptr;
  lv_obj_t *icon = nullptr;   // the stop key alone: its icon where a picture would be
  lv_obj_t *mark = nullptr;  // the bar or the frame of the scene that ran last
  int x = 0, y = 0, w = 0, h = 0;  // its rectangle, for the tap
  bool made = false;               // the card builds only as many keys as it has scenes
  bool shown = false;
};

// The mark of the scene that ran last: a bar across the top of its key, a bar across its bottom,
// or a frame around it. It is made after the key's picture and its name, so it lies over them: a
// mark made before its picture hides behind it, invisible.
static lv_obj_t *make_mark(lv_obj_t *parent, MarkStyle style) {
  lv_obj_t *mark = ui::block(parent, theme::ACCENT);
  if (style == MARK_FRAME) {
    lv_obj_set_style_bg_opa(mark, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(mark, std::max(2, ui::px(2)), 0);
    lv_obj_set_style_border_color(mark, ui::color(theme::ACCENT), 0);
  }
  return mark;
}

// The mark of a key, where its cell is: a bar across the top, a bar across the bottom (under the
// name, or under the picture when the names are off), or a frame around the whole key. The stop
// key wears none (it is not a scene and never runs), so its mark is empty.
static void place_mark(Key &key, MarkStyle style) {
  if (key.mark == nullptr) {
    return;
  }
  const int thick = ui::px(3);
  lv_obj_set_pos(key.mark, key.x, style == MARK_BOTTOM ? key.y + key.h - thick : key.y);
  lv_obj_set_size(key.mark, key.w, style == MARK_FRAME ? key.h : thick);
}

// The mark of a key in the colour of this look (the theme changed, or the key was made).
static void color_mark(Key &key, MarkStyle style) {
  if (key.mark == nullptr) {
    return;
  }
  if (style == MARK_FRAME) {
    lv_obj_set_style_border_color(key.mark, ui::color(theme::ACCENT), 0);
  } else {
    ui::set_fill(key.mark, tessera::Tone::NORMAL, theme::ACCENT);
  }
}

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
// largest font that fits. The stop key (an icon, no picture) takes its icon where the picture
// would be, centered, with its name under it as every key's.
static void place_key(Key &key, int x, int y, int w, int h, bool show_names, bool has_pictures,
                      MarkStyle style) {
  key.x = x;
  key.y = y;
  key.w = w;
  key.h = h;
  if (key.icon) {
    const int icon_h = ui::line_height(Font::ICON);
    const int room = std::max(1, h - (show_names ? ui::line_height(Font::BODY) : 0));
    lv_obj_set_pos(key.icon, x, y + (room - icon_h) / 2);
    lv_obj_set_size(key.icon, w, icon_h);
    lv_obj_set_style_text_align(key.icon, LV_TEXT_ALIGN_CENTER, 0);
    const int name_h = ui::line_height(Font::BODY);
    ui::set_font(key.name, Font::BODY);
    lv_obj_set_pos(key.name, x, y + h - name_h);
    lv_obj_set_size(key.name, w, name_h);
  } else if (has_pictures && key.picture) {
    const int name_h = show_names ? ui::line_height(Font::BODY) : 0;
    const int pad = name_h ? ui::px(3) : 0;
    lv_obj_set_pos(key.picture, x, y);
    lv_obj_set_size(key.picture, w, std::max(1, h - name_h - pad));
    if (show_names) {
      ui::set_font(key.name, Font::BODY);
      lv_obj_set_pos(key.name, x, y + h - name_h);
      lv_obj_set_size(key.name, w, name_h);
    }
  } else {
    const Font face = h >= ui::line_height(Font::HEADLINE) * 3 ? Font::HEADLINE : Font::BODY_LARGE;
    ui::set_font(key.name, face);
    const int line = ui::line_height(face);
    lv_obj_set_pos(key.name, x, y + (h - line) / 2);
    lv_obj_set_size(key.name, w, line);
  }
  place_mark(key, style);
}

// Fills a key with its scene: the name, the picture, and the mark of the scene that ran last.
static void fill_key(Key &key, const Scene &scene, bool active, bool has_pictures) {
  if (key.name) {
    ui::set_text(key.name, scene.name[0] ? scene.name : fallback_name(scene.entity));
  }
  if (has_pictures && key.picture) {
    ui::set_picture(key.picture, scene.picture, tessera::Fit::COVER);
  }
  if (key.mark == nullptr) {
    return;  // the stop key wears no mark: it is not a scene and never runs
  }
  if (active) {
    lv_obj_remove_flag(key.mark, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(key.mark, LV_OBJ_FLAG_HIDDEN);
  }
}

static void show_key(Key &key, bool shown) {
  key.shown = shown;
  if (key.name) {
    if (shown) {
      lv_obj_remove_flag(key.name, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(key.name, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (shown) {
    if (key.picture) {
      lv_obj_remove_flag(key.picture, LV_OBJ_FLAG_HIDDEN);
    }
    if (key.icon) {
      lv_obj_remove_flag(key.icon, LV_OBJ_FLAG_HIDDEN);
    }
  } else {
    if (key.picture) {
      lv_obj_add_flag(key.picture, LV_OBJ_FLAG_HIDDEN);
    }
    if (key.icon) {
      lv_obj_add_flag(key.icon, LV_OBJ_FLAG_HIDDEN);
    }
  }
  if (key.mark) {
    if (shown) {
      lv_obj_remove_flag(key.mark, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(key.mark, LV_OBJ_FLAG_HIDDEN);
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

// The grid of a tile or a card: how many columns the keys take. As square as the room allows.
static int columns_of(int n, int width, int height) {
  int cols = std::max(1, (int) std::ceil(std::sqrt((double) n * width / std::max(1, height))));
  return cols;
}

// The tile: a grid of the room's scenes, as many keys as fit, and the stop key when one is wanted
// and there is room after them.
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
    const char *mark = c.options["active_mark"] | "frame";
    mark_ = strcmp(mark, "bar") == 0 ? MARK_BAR
            : strcmp(mark, "bottom") == 0 ? MARK_BOTTOM : MARK_FRAME;
    stop_ = c.options["stop_dynamic"] | false;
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
      if (is_off_key(slots_[i].entity)) {
        // An off key (the sync integration's): its icon where a picture would be
        key.icon = ui::label(c.parent, Font::ICON, theme::ACCENT);
        ui::set_text(key.icon, ui::icon(OFF_ICON));
      } else if (has_pictures_) {
        key.picture = ui::picture(c.parent);
      }
      key.name = ui::label(c.parent, Font::BODY, theme::INK_SOFT);
      key.mark = make_mark(c.parent, mark_);  // after the picture and the name: over them
      show_key(key, false);
    }
    // The stop key (no picture, no scene): its icon and its name. No mark: it is not a scene
    // and never runs last, so a mark of its own would sit on it for good.
    stop_key_.made = true;
    stop_key_.icon = ui::label(c.parent, Font::ICON, theme::ACCENT);
    ui::set_text(stop_key_.icon, ui::icon(STOP_ICON));
    stop_key_.name = ui::label(c.parent, Font::BODY, theme::INK_SOFT);
    stop_key_.mark = nullptr;
    show_key(stop_key_, false);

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
      slot_of_[scenes_.size()] = (uint8_t) i;  // its key is the key of the slot it came from
      scenes_.push_back(scene);
    }

    show_hint(waiting || scenes_.empty());
    const size_t shown = std::min(scenes_.size(), capacity());
    shown_ = shown;
    if (shown == 0) {
      for (auto &key : keys_) {
        show_key(key, false);
      }
      show_key(stop_key_, false);
      return;
    }
    // The stop key comes after the scenes, when the room is there for it; a small tile without
    // room shows the scenes alone (the card always has room).
    const bool stop_shown = stop_ && shown < capacity();
    const int n = (int) shown + (stop_shown ? 1 : 0);

    // The grid of the keys: as square as the tile allows.
    int cols = columns_of(n, width_, height_);
    cols = std::min(cols, cols_cap_);
    int rows = (n + cols - 1) / cols;
    while (rows > rows_cap_ && cols < cols_cap_) {
      cols++;
      rows = (n + cols - 1) / cols;
    }
    const int cw = std::max(1, (width_ - (cols - 1) * gap_) / cols);
    const int ch = std::max(1, (height_ - (rows - 1) * gap_) / rows);
    bool on_grid[SLOTS] = {};  // the slots whose keys sit on the grid
    for (int i = 0; i < (int) shown; ++i) {
      // The scenes skip empty slots, so the i-th scene sits on the key of the slot it came
      // from: its icon and its mark live on that key alone (before, a scene standing after an
      // empty slot landed on that slot's key, and an off key's power icon never showed). The
      // cells before the stop key's belong to the scenes; a key shown over the stop key's
      // cell would take its taps and leave them doing nothing.
      const uint8_t slot = slot_of_[i];
      on_grid[slot] = true;
      place_key(keys_[slot], (i % cols) * (cw + gap_), (i / cols) * (ch + gap_), cw, ch, show_names_,
                has_pictures_, mark_);
      show_key(keys_[slot], true);
    }
    for (size_t s = 0; s < SLOTS; ++s) {
      if (!on_grid[s]) {
        show_key(keys_[s], false);  // the key of an empty slot, or of one beyond the tile's room
      }
    }
    if (stop_shown) {
      place_key(stop_key_, ((int) shown % cols) * (cw + gap_), ((int) shown / cols) * (ch + gap_),
                cw, ch, show_names_, has_pictures_, mark_);
      ui::set_text(stop_key_.name, plugin_->text("stop_key"));
    }
    show_key(stop_key_, stop_shown);

    const size_t active = active_of(scenes_);
    for (size_t i = 0; i < shown; ++i) {
      fill_key(keys_[slot_of_[i]], scenes_[i], i == active, has_pictures_);
    }
  }

  void on_tick(uint32_t epoch) override {}

  void on_theme() override {
    ui::set_color(hint_, theme::MUTED);
    for (auto &key : keys_) {
      ui::set_color(key.name, theme::INK_SOFT);
      if (key.icon) {
        ui::set_color(key.icon, theme::ACCENT);  // an off key's icon
      }
      color_mark(key, mark_);
    }
    ui::set_color(stop_key_.name, theme::INK_SOFT);
    ui::set_color(stop_key_.icon, theme::ACCENT);
    color_mark(stop_key_, mark_);
  }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (p.x >= 0 && p.y >= 0) {
      for (size_t i = 0; i < shown_ && i < scenes_.size(); ++i) {
        const Key &key = keys_[slot_of_[i]];
        if (p.x >= key.x && p.x < key.x + key.w && p.y >= key.y && p.y < key.y + key.h) {
          tessera::action("scene.turn_on", scenes_[i].entity);
          return;  // one tap does one thing
        }
      }
      const Key &stop = stop_key_;
      if (stop.shown && p.x >= stop.x && p.x < stop.x + stop.w && p.y >= stop.y &&
          p.y < stop.y + stop.h) {
        tessera::action("scene_studio.stop_all_dynamic_scenes", "");
        return;
      }
    }
    if (!scenes_.empty()) {
      plugin_->open(scenes_, slots_[0].entity, tile_, mark_, stop_);  // a tap beside the keys: the card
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
  MarkStyle mark_ = MARK_FRAME;
  bool stop_ = false;
  char folder_[40];
  Slot slots_[SLOTS]{};
  tessera::List<Scene> scenes_;
  size_t shown_ = 0;              // how many scenes the tile has room for (on_state's count)
  uint8_t slot_of_[SLOTS] = {};   // the i-th scene's slot: every key shows the scene of its own slot
  Key keys_[SLOTS];
  Key stop_key_;
  lv_obj_t *hint_ = nullptr;
};

// The card: the same scenes large, one key a finger cannot miss, and the stop key at the end. The
// tile handed its scenes over when it opened the card (a card cannot read the tile's options);
// on_state keeps them fresh.
class ScenesCard : public tessera::Card {
 public:
  explicit ScenesCard(SceneGalleryPlugin *plugin) : plugin_(plugin) {}

  void open(const tessera::CardContext &c) override {
    width_ = c.width;
    height_ = c.height;
    has_pictures_ = ui::pictures();
    mark_ = plugin_->mark_style;
    stop_ = plugin_->stop_key && plugin_->text("stop_key") && *plugin_->text("stop_key");
    scenes_ = plugin_->opened();

    if (scenes_.empty()) {
      hint_ = ui::label(c.parent, Font::BODY, theme::MUTED);
      lv_obj_set_width(hint_, width_);
      lv_obj_set_style_text_align(hint_, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_pos(hint_, 0, (height_ - ui::line_height(Font::BODY)) / 2);
      ui::set_text(hint_, plugin_->text("choose"));
      return;
    }

    const size_t n = std::min(scenes_.size(), SLOTS);
    stop_index_ = stop_ ? (int) n : -1;
    const int cells = (int) n + (stop_index_ >= 0 ? 1 : 0);
    gap_ = ui::px(ui::large() ? 10 : 6);
    const int cols = width_ >= height_ ? 2 : 1;
    const int rows = (cells + cols - 1) / cols;
    const int cw = std::max(1, (width_ - (cols - 1) * gap_) / cols);
    const int ch = std::max(1, (height_ - (rows - 1) * gap_) / rows);
    const int name_h = ui::line_height(Font::BODY_LARGE);
    const int pad = ui::px(4);
    for (int i = 0; i < cells; ++i) {
      Key &key = keys_[i];
      const bool stop = (i == stop_index_);
      const int x = (i % cols) * (cw + gap_), y = (i / cols) * (ch + gap_);
      key.made = true;
      key.shown = true;
      key.x = x;
      key.y = y;
      key.w = cw;
      key.h = ch;
      if (stop || is_off_key(scenes_[i].entity)) {
        // The stop key, or one of the sync integration's lights-off keys: an icon where the
        // picture would be, the name under it as every key's (fill() writes the off key's). The
        // icon in the ink of the names: the card stands on the page's ground, on which the
        // accent blue is too faint to read (the keys of a tile stand on a white of their own,
        // where it reads; the bench measures both).
        key.icon = ui::label(c.parent, Font::ICON, theme::INK);
        const int icon_h = ui::line_height(Font::ICON);
        ui::set_text(key.icon, ui::icon(stop ? STOP_ICON : OFF_ICON));
        if (ch >= name_h + icon_h + pad) {
          lv_obj_set_pos(key.icon, x, y + (ch - name_h - pad - icon_h) / 2);
          key.name = ui::label(c.parent, Font::BODY_LARGE, theme::INK);
          if (stop) {
            ui::set_text(key.name, plugin_->text("stop_key"));  // an off key's: fill() writes it
          }
          lv_obj_set_pos(key.name, x, y + ch - name_h);
          lv_obj_set_size(key.name, cw, name_h);
        } else {
          // A cell too low for the two of them (a small screen's card): the icon alone,
          // centred, for the name would stand right over it.
          lv_obj_set_pos(key.icon, x, y + (ch - icon_h) / 2);
        }
        lv_obj_set_size(key.icon, cw, icon_h);
        lv_obj_set_style_text_align(key.icon, LV_TEXT_ALIGN_CENTER, 0);
      } else {
        if (has_pictures_) {
          key.picture = ui::picture(c.parent);
          lv_obj_set_pos(key.picture, x, y);
          lv_obj_set_size(key.picture, cw, std::max(1, ch - name_h - pad));
        }
        key.name = ui::label(c.parent, Font::BODY_LARGE, theme::INK);
        lv_obj_set_pos(key.name, x, y + ch - name_h);
        lv_obj_set_size(key.name, cw, name_h);
      }
      // The stop key wears no mark: it is not a scene and never runs last, so a mark of its
      // own would sit on it for good.
      key.mark = stop ? nullptr : make_mark(c.parent, mark_);  // after the name: over it
      place_mark(key, mark_);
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
      if (keys_[i].name) {
        ui::set_color(keys_[i].name, theme::INK);
      }
      if (keys_[i].icon) {
        ui::set_color(keys_[i].icon, theme::INK);  // an off key's icon, in the ink of the names
      }
      color_mark(keys_[i], mark_);
    }
    if (stop_index_ >= 0) {
      if (keys_[stop_index_].name) {
        ui::set_color(keys_[stop_index_].name, theme::INK);
      }
      if (keys_[stop_index_].icon) {
        ui::set_color(keys_[stop_index_].icon, theme::INK);
      }
      color_mark(keys_[stop_index_], mark_);
    }
  }

  void on_tap() override {
    const tessera::Point p = tessera::tap_point();
    if (p.x < 0 || p.y < 0) {
      return;
    }
    const int cells = (int) std::min(scenes_.size(), SLOTS) + (stop_index_ >= 0 ? 1 : 0);
    for (int i = 0; i < cells && i < (int) SLOTS + 1; ++i) {
      const Key &key = keys_[i];
      if (p.x >= key.x && p.x < key.x + key.w && p.y >= key.y && p.y < key.y + key.h) {
        if (i == stop_index_) {
          tessera::action("scene_studio.stop_all_dynamic_scenes", "");
        } else if (i < (int) scenes_.size() && scenes_[i].entity[0]) {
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
  int width_ = 0, height_ = 0, gap_ = 0, stop_index_ = -1;
  bool has_pictures_ = false, stop_ = false;
  MarkStyle mark_ = MARK_FRAME;
  tessera::List<Scene> scenes_;
  Key keys_[SLOTS + 1];
  lv_obj_t *hint_ = nullptr;
};

void SceneGalleryPlugin::setup() {
  add_tile("room", [this] { return new GalleryTile(this); });
  add_card("scenes", [this] { return new ScenesCard(this); });
}

}  // namespace esphome::scene_gallery
