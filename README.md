# Scene gallery

![Scene gallery](store.png)

A [Tessera](https://github.com/MaxGramser/homeassistant_espscreen) plugin: a room's scenes as keys
with their pictures, made for the scenes of
[Scene Studio](https://github.com/andrejem/scene-studio) by
[andrejem](https://github.com/andrejem) (it works with any `scene.*` entity). One tile per room: the
scene you give the tile is the first key, up to seven more come from its options. Each key shows the
scene's preset picture and its name; a tap starts the scene, a tap beside the keys opens the
plugin's card with the same scenes large, and the scene that ran last wears a mark: a bar or a
small frame around its key.

## The tile and its options

| Option | What |
|---|---|
| Entity (the inspector's first field) | Scene 1 of the room. |
| Scene 2 … Scene 8 | Up to seven more scenes of the same room. The tile shows as many keys as fit its size: a few on a small tile, all eight on a full page. |
| Scene names | The scene's name under its picture; off shows the pictures alone (a board without pictures shows the names alone, whatever this says). |
| Picture folder | Where the scene's pictures are, under `/local/`. Default `scene-gallery`. |
| Image entities | Take each key's picture from the Sync integration's image entities, at `/api/image_proxy/image.<scene>`. Off by default; under the Tessera add-on it has to be on (see *The pictures*). |
| Mark of the last scene | A bar across the top of the last-run scene's key, a bar across its bottom (under the name, or under the picture when the names are off), or a small frame around it. Default: the frame. |
| Stop dynamic lights | One more key, after the scenes, that stops Scene Studio's dynamic lights everywhere (its `scene_studio.stop_all_dynamic_scenes`, the same as the stop in Scene Studio's panel). Off by default; it needs Scene Studio. The tile shows it when it has room after the scenes, the card always has. |

## The keys' marks and the lights-off keys

The scene that ran last is marked with the option above. A scene's state is the moment it last
ran, so the mark follows the last key that was tapped — including a lights-off key: tapping one
moves the mark to it, for the lights are off now.

For turning the lights off there is nothing to set on the tile: the
[Scene Gallery Sync](https://github.com/CalidrisAlba/tessera-scene-studio-gallery-sync) integration
(0.4.0+, *Lights-off keys* setting) adds `scene.gallery_off`, a scene entity that turns the
lights of every scene that ran since it last did off (all of them on a second tap), and one
`scene.<scene>_off` per scene. Add them to the tile like any other scene: a key whose entity
ends in `_off` wears the power icon instead of a picture (it has none).

## The pictures

Tessera screens may only show pictures of Home Assistant's own: `/local/`,
`/api/image/serve/` and `/api/image_proxy/`. Scene Studio serves its preset pictures under
`/api/scene_studio/image/...`, which a screen refuses, so this plugin asks for each scene's picture
at

    /local/<picture folder>/<object id>.jpeg        (object id = the part of scene.living_room_relax after "scene.")

and something has to put them there. The companion
[Scene Gallery Sync](https://github.com/CalidrisAlba/tessera-scene-studio-gallery-sync) integration for Home
Assistant does so on its own, with nothing to run by hand: it copies when Home Assistant starts,
when a scene is added or removed, and within about a minute after Scene Studio's files change, and
it converts pictures that are not JPEG. Its folder option has to say the same as the tile's
*Picture folder* option.

**Under the Tessera add-on** (HAOS or Supervised), those `/local/` files cannot reach the screen:
the add-on fetches them through the Supervisor's proxy, which forwards paths under `/api/` alone,
so a `/local/` address answers 404 there. Turn the tile's **Image entities** option on for that
case: it needs Scene Gallery Sync 0.2.0+, which creates one image entity per saved scene, and the
tile then takes each key's picture from `/api/image_proxy/image.<scene>` instead. A Tessera
running from Docker Compose reaches `/local/` files as they are; leave the option off there.

The script `scripts/sync_scene_images.py` does the same from a shell, for a sync without Home
Assistant running (an SSH session or an add-on shell), from the config directory or with
`--config`:

    python3 scripts/sync_scene_images.py --config /homeassistant/config

It reads Scene Studio's files (nothing of Scene Studio is changed, and Home Assistant need not
run), copies each saved scene's preset picture, builtin or made in the panel, to
`www/scene-gallery/<object id>.jpeg`, and leaves alone what is already there. Run it again whenever
scenes or their pictures change; a cron job or a `shell_command` automation fits. `--prune` also
removes files in the folder that no scene wants any more. Pictures that are not JPEG (a photo the
panel was given as PNG or WebP) are copied with a warning: Tessera screens decode JPEG, so convert
those once (`magick in.png out.jpg`).

The tile needs the scene entities, not Scene Studio's raw storage: Scene Studio makes one
`scene.*` entity per saved scene, and this plugin turns those on, so dynamic scenes, music scenes
and daytime scenes behave exactly as they do in Scene Studio's own panel.

## Set up

1. In Tessera: **Plugins → Add with a link**, with
   `https://github.com/CalidrisAlba/tessera-scene-studio-gallery`.
2. Add the plugin to a screen and build.
3. Place the **Scenes** tile and give it the room's scenes: the tile's entity is scene 1, the
   options *Scene 2 … 8* the rest.
4. Install
   [Scene Gallery Sync](https://github.com/CalidrisAlba/tessera-scene-studio-gallery-sync) for the
   pictures (or run the sync script, see above).
5. Under the Tessera add-on, turn the tile's **Image entities** option on (see above).

On a computer, the plugins repository's bench shows the plugin on every screen without one:

    python3 tools/preview.py /path/to/tessera-scene-studio-gallery

The tiles' pictures come from `preview/`: Scene Studio's own preset pictures, as Scene Gallery
Sync copies them to `www/` (already scaled to key-sized JPEGs), with `preview.yaml`'s `pictures:`
naming each file for the address the tile asks for. Their authors are credited in
`preview/CREDITS.md`, carried over from Scene Studio. The lights-off key needs no picture: it
wears the power icon. (Without the pictures the bench runs too, with drawn ones and a note;
`python3 scripts/make_preview_images.py` makes stand-in swatches.) The bench photographs whole pages
too (`page-<n>-<light|dark>.png` in its `--out` folder); `scripts/make_store_picture.py` composes
the store picture, `store.png`, from the one or two pages you pick, the first in front, in the
frame and with the words of the plugins repository's own `tools/store_image.py`.

## Files

| File | What |
|---|---|
| `tessera-plugin.yaml` | The manifest: the tile, its options, the card. |
| `components/scene_gallery/` | The tile and the card, C++ for the screen's firmware. |
| `scripts/sync_scene_images.py` | The picture pipeline, Python standard library only. |
| `scripts/make_preview_images.py` | The swatches the bench shows, when `preview/` is missing. |
| `scripts/make_store_picture.py` | The store picture (`store.png`), from the bench's photographs of the pages you pick. |
| `preview.yaml`, `preview/` | What the bench shows, with the pictures' credits in `preview/CREDITS.md`. |
| `translations/` | English and German. |

## With thanks

[Tessera](https://github.com/MaxGramser/homeassistant_espscreen) is by
[MaxGramser](https://github.com/MaxGramser);
[Scene Studio](https://github.com/andrejem/scene-studio) is by
[andrejem](https://github.com/andrejem). The preview's pictures are Scene Studio's preset
pictures, their authors credited in `preview/CREDITS.md`. This plugin is a small thing on top of
their work.

MIT licensed; see [CHANGELOG.md](CHANGELOG.md) for what changed.
