# Changelog

## 0.6.1

- Fixed the lights-off key's power icon on the tile. A scene standing after an empty slot (a
  slot nobody chose a scene for) landed on that empty slot's key, so an off key in a late slot
  showed its name on a key made for a picture and its power icon never appeared, while the card
  was right. Every key now shows the scene of its own slot.
- The bench's preview shows Scene Studio's own preset pictures now, with their authors credited
  in `preview/CREDITS.md`: a living room of four scenes, and a studio of seven plus the
  lights-off key, all eight slots taken, with the stop key on for the card.
- `scripts/make_store_picture.py` makes the store picture (`store.png`) from the bench's
  photographs of whole pages: the one or two pages you pick, the first in front, in the frame and
  with the words of the plugins repository's own `tools/store_image.py`.
- Fixed the card taking another tile's settings: with two gallery tiles on one screen, the card
  opened from one wore the mark and the stop key of the other, for the settings lived on the
  plugin, where the tile created last overwrote the first's. The tile hands its own over with
  its scenes now, the way it always handed them.
- The card's lights-off and stop keys draw their icons in the ink of the names: the card stands
  on the page's ground, where the accent blue was too faint to read, while a tile's keys stand
  on a white of their own, where it reads.
- A card key too low for an icon and a name both (a small screen's card) shows the icon alone,
  centred, where the name stood right over it.
- The README shows the store picture.

## 0.6.0

- The mark of the scene that ran last has a third look: a bar across the bottom of its key
  ("Bar across the bottom", the new choice of the "Mark of the last scene" option), under the
  scene's name, or under its picture when the names are off. The bar across the top, the small
  frame (still the default) and the card behave as before.

## 0.5.0

- Fixed the stop key: on the tile, one key too many was laid over its cell, so a tap landed on
  that empty key and did nothing; and the stop key wore the mark of the scene that ran last for
  good, a blue frame (or bar) that never left it. The stop key wears no mark now, on the tile and
  on the card, and its taps reach it.
- A lights-off key (a `scene.*_off` entity of the Scene Gallery Sync integration, like
  `scene.gallery_off`) wears the power icon where a picture would be, on the tile and on the
  card, instead of trying to show a picture it has not.

## 0.4.0

- The mark of the scene that ran last is a small frame around its key by default, or a bar across
  the top (the new "Mark of the last scene" option). The mark is now drawn over the key's picture:
  before, the bar was made before the picture and hid behind it, invisible whenever the picture
  was there.
- The new "Stop dynamic lights" option adds one more key, after the scenes, that stops Scene
  Studio's dynamic lights everywhere (`scene_studio.stop_all_dynamic_scenes`, the stop of
  Scene Studio's panel). Off by default; the tile shows it when it has room, the card always has.

## 0.3.0

- The new "Image entities" option takes the keys' pictures from the Scene Gallery Sync
  integration's image entities, at `/api/image_proxy/image.<scene>`: the address that passes the
  Tessera add-on's Supervisor proxy, which forwards paths under `/api/` alone, so a picture under
  `/local/` cannot reach the tile there. Off by default; the `/local/` route stays for a Tessera
  running from Docker Compose.

## 0.2.0

- The tile's scenes live in one PSRAM block (tessera::List with fixed fields), the way the official
  plugins keep theirs: no more small strings in the memory inside the chip, where Wi-Fi needs the
  room.
- The tile's price in the editor's memory bar drops from 6000 to 2800 bytes.

## 0.1.0

- A room's scenes as keys with their preset pictures: a tile (1x1 to a full page, up to eight
  scenes) and a card with the same scenes large.
- A tap on a key turns the scene on; a tap beside the keys opens the card. The scene that ran
  last wears an accent bar.
- The picture pipeline is scripts/sync_scene_images.py, which copies Scene Studio's preset
  pictures to /local/ for the screen.
- English and German.
