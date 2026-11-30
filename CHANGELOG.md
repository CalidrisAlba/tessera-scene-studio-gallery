# Changelog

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
