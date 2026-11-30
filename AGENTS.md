# AGENTS.md

A Tessera plugin, [scene_gallery](.): the tile and the card in `components/scene_gallery/` (C++,
built into the screen's firmware by ESPHome), the manifest `tessera-plugin.yaml`, the picture
pipeline `scripts/sync_scene_images.py` (Python standard library only), and what the bench shows in
`preview.yaml` with `preview/`.

The plugin API is [MaxGramser/tessera-plugins](https://github.com/MaxGramser/tessera-plugins): read
`docs/MAKING_A_PLUGIN.md`, `docs/MANIFEST.md`, `docs/FIRMWARE_API.md` and `docs/TRANSLATIONS.md`
before changing the manifest, the C++ or `translations/`. The same repository holds the tools:

    python3 tools/check.py /path/to/tessera-scene-studio-gallery      # the app's own validation
    python3 tools/preview.py /path/to/tessera-scene-studio-gallery   # the bench: every screen, --strict

Run both before saying a change is done; the bench photographs the tiles and the card and reports
what is wrong (a part outside its area, a word too faint, and so on) in `.preview/summary.json`.
After every change to the C++ also run `scripts/sync_scene_images.py` against a test config once,
and keep `preview.yaml`'s states and pictures in step with the tile's options. The swatches of
`preview/` (what the bench shows for the scenes' pictures) are made by
`scripts/make_preview_images.py` when they are missing; commit them when they are there.

Two things to know:

- **Pictures.** Tessera shows a plugin's pictures only from `/local/`, `/api/image/serve/` or
  `/api/image_proxy/`; Scene Studio's own addresses are refused, hence the sync script and the
  `/local/<folder>/<object id>.jpeg` naming. Keep the naming in the C++ (`picture_of`) and the
  script (`target`) in step, and the default folder in both and in the manifest.
- **The handover.** A card cannot read the tile's options, so the tile publishes its parsed scenes
  to the plugin (`SceneGalleryPlugin::open`) before it opens the card; the card copies them in
  `open()` and refreshes from `on_state`, keyed by the option id (`scene.key`).

Bump the version in `tessera-plugin.yaml` and note it in `CHANGELOG.md` for every change that
reaches the screen. The C++ is written for ESPHome with LVGL 9 (`lv_obj_remove_flag`, not
`lv_obj_clear_flag`) and the ArduinoJson that ships with Tessera.
