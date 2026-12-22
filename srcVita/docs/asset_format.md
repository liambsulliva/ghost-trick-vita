# Converted asset format

The converter turns the remaster's Android files into small, simple files the Vita app can load. Everything it produces stays out of git, under `extracted/vita_assets/<set>/` on the Mac and `ux0:data/ghosttrick/assets/` on the Vita. The set on the Mac has exactly the layout the Vita reads, so copying its contents is the whole install. `<bucket>` is `crc32(texture_name) % 64` as two hex digits (`tools/assets/output_folders.py`, `TEXTURE_FOLDER_BUCKETS` in the Makefile), because one folder of about 24,000 files is slow to search on the Vita's card.

```
manifest.txt
textures/<bucket>/<texture_name>.gtex
animations/<animation_name>.anim
scenes/<scene_name>.scene
music/<track_name>.ogg
music/<track_name>.loop
sounds/<sound_name>.ogg
scripts/<script_name>.lmg
scripts/<script_name>.cues
scripts/<script_name>.motions
scripts/chain.txt
scripts/chain.preload
scripts/rooms.txt
scripts/audio_names.txt
scripts/text_lines.txt
scripts/balloons.txt
scripts/scripts.pack
animations/t_<table_name>.anim
```

Names use only letters, digits, `_` and `-`, and are at most 95 characters. All text files use one command per line, with fields separated by a single space.

## Vocabulary

| Word | Meaning |
|---|---|
| sheet | The object in a source timeline that lists its pages, atlas size, cell size and how many cells each page holds |
| page | One source texture cut into a grid of cells. An animation can use several |
| cell | One rectangle of that grid, holding one drawing |
| record | One entry of a source timeline: which cell to draw, and where |
| frame | One entry of an `.anim` file, written by the converter from one record |
| DS frame | One frame of the DS game, lasting 4 ticks. A timeline has 1, 2 or 4 records per DS frame |
| pose | An animation placed at an exact position, held for a check or a set description |
| `.gtex` | The texture file the converter writes |
| background | A texture the manifest lists for the viewer to browse |
| plate | A texture a scene places in a room, at a position in DS pixels |
| grain | One block of audio frames handed to an audio port: 4096 frames for music, 512 for sounds |
| cue | A `music`, `music_stop` or `sound` step, placed by splitting a `wait` |
| text line | One line of narration, rendered by the converter into its own `.gtex` |
| overlay | A bubble texture a scene places in a room, drawn above the objects |

## Coordinates

The DS game logic works in DS pixels, so positions in these files do too. The remaster's art is 4 times the size of DS pixels.

One DS pixel is 2.8125 screen pixels on the Vita. Art is converted to exactly that scale wherever possible, which means 0.703125 times its remaster size.

The DS camera covers 256 by 192 DS pixels, which is 720 by 540 screen pixels. The Vita's screen is 960 by 544, so it shows more of the room than the DS did, about 341 by 193 DS pixels. Scene files still give the DS camera, and the app works out the wider view from it:

- The art around the camera is every plate that overlaps the DS camera's 256 by 192 window. A plate that only touches that window does not count.
- If the art is bigger than the screen, the DS window stays centred on screen, and the view slides to stay inside the art. Nothing is stretched, and the screen is always full.
- If the art is smaller than the screen, it is centred with black around it. Room 11's close-up plate and the chapter card are like this, because no art exists beyond their edges.
- While the mask is on and no iris is open, only the beams can be seen, so the DS window stays centred on screen whatever the size of the art. A beam then keeps its place on screen across a cut between a wide shot and the close-up. An iris and a lit room use the two rules above, so the room does not move when an iris gives way to it.

## Textures: `.gtex`

A 20-byte header followed by pixel data, with every number a little-endian 32-bit unsigned integer.

| Offset | Meaning |
|---|---|
| 0 | The four letters `GTEX` |
| 4 | Width in pixels |
| 8 | Height in pixels |
| 12 | Format |
| 16 | Size of the pixel data in bytes |

| Format | Name | Pixel data size | Used for |
|---|---|---|---|
| 0 | RGBA8888 | width x height x 4 | Small images and tests |
| 1 | DXT5 | (width / 4) x (height / 4) x 16 | Art with transparency |
| 2 | DXT1 | (width / 4) x (height / 4) x 8 | Fully opaque art |

Width and height must both be multiples of 4 for DXT formats. Pixels run left to right, top to bottom, with straight (not premultiplied) alpha. Color under transparent pixels is filled from the nearest visible pixels, so bilinear filtering does not leave dark edges.

## Two art sets

The converter builds one of two self-contained sets, chosen with `--art`:

- `remastered` (the default) reads the remaster's art, text and sound from the Android package, and the scripts from the DS cartridge. It goes to `ux0:data/ghosttrick/assets/`.
- `ds` reads the DS cartridge alone and goes to `ux0:data/ghosttrick/assets_ds/`. While it runs, an audit hook in `convert_assets.py` (`refuse_apk_reads_from`) refuses every open or listing under the APK folder, so the build fails if any of its code reaches for the remaster's files.

The two sets share no file. Each has its own manifest (`art remastered` or `art ds`), textures, animations, tables, music and sounds, because the tables that place text, balloons and rooms keep texture sizes, and motion lines keep records per DS frame. At launch the app reads whichever set Visual Filter names, or the only one installed (`asset_sets.c`). A change of filter takes effect the next time the title screen opens, where the app relaunches into the other set.

What the DS set holds, and where each part comes from:

| Part | Source | Native reader |
|---|---|---|
| Room plates `ds_plate_<id>` | `cpac_2d.bin` block 4, at the plate id the room table gives: a 4-byte width and height, a 256-colour BGR555 palette at byte 512, then one byte per pixel from byte 1024, in 16 by 16 blocks of 8 by 8 tiles. Colour 0 is clear. Ghost-world versions get the set's ramps | `data_02083328`, `func_02009a28` |
| Sprite pages `ds_sprite_<resource>` | Every frame of a motion table's resource, packed left to right at DS size on pages at most 2048 rows tall, later pages named `ds_sprite_<resource>_<page>` | `func_0200b598`, `func_0200bf54`, `func_0200c2c0`, `func_0200857c` |
| Motion animations `t_<table>` | One frame per frame word, 4 ticks each, so their motion lines give 1 record per DS frame. A table name two resources share gets the resource id on the end | |
| Narration lines and the talk font | The script's language file and the DS font, in the text palette (`cpac_2d.bin` block 0, entry 5), rendered at DS size and placed in the cartridge's text boxes, then scaled nearest-neighbour by 2.8125. Icons keep their width but are not drawn yet | `func_0201c7c8`, `func_0201c350`, `data_02084a8c`, `func_02017b60`, `func_020197b4` |
| Faces `ds_face_<entry>` | `cpac_3d.bin` block 0, a `.tds` texture at the entry the face table names, at DS size (128 by 192, head icons 64 by 64) | `data_02085724`, `func_0201e664` |
| Interface textures (`talk_box_top`, `talk_box_bottom`, `ui_choice_buttons`, `ui_select_button`, `ui_tap_balloon`, `ds_tap_balloons`, `rewind_rocks_*`, `soul_spokes`, `soul_glow`, `soul_orb`, `soul_blob`, `soul_beam`) | `cpac_3d.bin` block 0, the parts the set description's `ds_textures` lists, a part optionally recoloured flat to another texture's main colour (`flat_color_of`), or a texture item of a block 3 effect (`{"effect", "item"}`, `ds_effects.py`) for the `banner_*` labels, placed where the app's layout for the remastered texture of the same name reads them | `func_0201e664` |
| HUD pills `hud_pills` | `cpac_3d.bin` block 0, each button's resting and touched texture, one row per pill and one column per state, 88 by 32 DS pixels a cell | `func_0204f850` |
| Menu sheets `pause_widgets`, `pause_labels`, the cat pages `pause_cat_<page>` and their tables under `pause/` | The remastered set's cell names and layout, written in the cartridge's main font at whole DS pixels; title buttons from `cpac_3d.bin` textures 192 to 194, the meter flame from 31, the cat from the DS set's own `st01_neko` sprite pages; the port's own shapes hardened to DS pixels | `func_0201e664`, `func_0200b598` |
| `title_logo`, `pause_backdrop` | The logo cut out of the cartridge's title picture (`cpac_3d.bin` texture 1042); the backdrop is a flat red, because the cartridge has no title backdrop without the logo | `func_0201e664` |
| Music `music_ds/bgm<id>_new` | `sound_data.sdat`, the sequence at the music id | `ds_music.py` |
| Sounds `sounds/<group>_<index>` | `sound_data.sdat`'s sequence archives `SEQ_SE_SYS` and `SEQ_SE_GIM` | `func_02007250`, `func_02004a84` |

All DS textures are uncompressed (format 0), and the texture cache samples every texture of a DS set nearest-neighbour. Anything the cartridge's decoders do not cover yet, such as the pause menu, the title and the pre-rendered movies, has no file in the set: the app logs it once as missing and draws nothing.

## Animations: `.anim`

```
animation st01_example_000
loops 1
frame st01_example_000_00 2 -40.5 -96 84 96 0 0 0.25 0.5
frame - 2 0 0 0 0 0 0 0 0
```

`frame` fields, in order:

| Field | Meaning |
|---|---|
| texture | Texture name, or `-` for a blank frame that draws nothing |
| ticks | How long the frame lasts, at 60 ticks per second |
| x, y | Top-left corner in DS pixels, relative to the object's position |
| width, height | Size in DS pixels |
| u, v | Top-left corner of the cell in the texture, from 0 to 1 |
| u_size, v_size | Size of the cell in the texture, from 0 to 1 |

An animation has at most 1024 frames.

The converter crops each atlas page to the cells the set actually uses, so `u` and `v` are measured against the cropped texture rather than the original page. A pose held alone on a page comes out as `0 0 1 1`.

## Scenes: `.scene`

A scene is a list of steps that run in order. Most take effect immediately. `wait`, `fade_in`, `fade_out` and `camera_pan` hold the script for the number of ticks they name, at 60 ticks per second, while animations keep playing. The audio steps, text steps and overlay steps never hold the script. Text fades and overlay growth run on their own timers, so the scene places a `wait` between them. They stop when a pause stops the scene, and they finish after the script ends. The end prompt waits until no text is still fading out.

`beam_animate`, `iris`, `dim_to`, `flash` and `dissolve` do not hold the script. They run on their own timers while the script carries on with its next steps, and they stop when a pause stops the scene. Except for `dissolve`, their ticks can be 0 to change at once. Positions are in DS pixels and pass through the same view as the art.

| Step | Meaning |
|---|---|
| `scene <name>` | Names the scene. Must be the first line |
| `room <room_id>` | Starts a new room: clears its plates and objects |
| `plate <texture> <x> <y> <width> <height>` | Adds a background plate to the room, in DS pixels. Later plates draw over earlier ones |
| `object <object_name> <animation> <x> <y> <layer> <flip>` | Adds an object, or changes the one with that name. Lower layers draw first. `flip` is 1 to mirror it horizontally, otherwise 0 |
| `remove_object <object_name>` | Removes an object |
| `camera <x> <y>` | Moves the camera's top-left corner, in DS pixels |
| `camera_pan <x> <y> <ticks>` | Moves the camera there in a straight line |
| `card <texture>` | Shows a 720 by 540 image, centred over black, over the room |
| `hide_card` | Removes the card |
| `text_show <id> <texture> <center_x> <top_y> <fade_ticks>` | Shows a text line at its texture's own size, in screen pixels, fading it in. Showing an `id` again replaces that line. Lines stay across rooms and are cleared when a scene starts or stops |
| `text_hide <id> <fade_ticks>` | Fades a line out from its current alpha, then removes it. 0 removes it at once |
| `text_hide_all` | Removes every line at once with no fade |
| `overlay <id> <texture> <x> <y> <width> <height> <grow_ticks>` | Shows an overlay, in DS pixels through the same view as objects, growing from nothing about its centre. Showing an `id` again replaces it. A new room clears overlays |
| `overlay_hide <id>` | Removes an overlay at once |
| `fade_out <ticks>` | Fades the screen to black |
| `fade_in <ticks>` | Fades the screen back in |
| `wait <ticks>` | Waits |
| `mask_on` | Everything outside the beams goes black across the whole screen. With no beams the screen is black |
| `mask_off` | Removes the mask and any iris |
| `beam_create <name> <apex_x> <apex_y> <base_x> <base_y> <half_width>` | Adds a beam: a triangle from its apex to a horizontal base, lit while the mask is on. Using a name again replaces that beam |
| `beam_animate <name> <base_x> <base_y> <half_width> <ticks>` | Moves a beam's base in a straight line. The apex stays |
| `beam_delete <name>` | Removes a beam |
| `iris <center_x> <center_y> <radius> <ticks>` | Opens a soft-edged circle in place of the mask, starting from nothing, or from its current size if an iris is already open. Black starts at `radius`, the picture is clear inside half of it, and nothing is drawn once the clear part reaches every screen corner |
| `dim_to <brightness> <ticks>` | Moves the picture's brightness, from 0 to 1, in a straight line. A full-screen black overlay does this |
| `flash <brightness> <ticks>` | A full-screen white overlay starting at that brightness and falling to nothing |
| `dissolve <ticks> <end_zoom>` | Takes a snapshot of the stage as drawn so far: plates, objects, black around the art, mask or iris, overlays and dim. The snapshot is drawn over the live stage for `ticks`, fading from opaque to nothing in a straight line while it grows in a straight line from its own size to `end_zoom` times it, about the bottom centre of the DS camera's window, (480, 542) on screen. The steps after it change the live stage underneath. `ticks` and `end_zoom` must be above 0 |
| `music <track> <loop>` | Plays a track, fading out any other first. `loop` is 1 to loop, otherwise 0 |
| `music_stop <ticks>` | Fades the music out over that many ticks. 0 stops it at once |
| `sound <sound>` | Starts a sound effect. Up to 4 play at once, and a fifth is logged and dropped |

A scene has at most 1024 steps and 4 beams at once.

Rooms do not change the mask or the beams. What draws over what, from the bottom: plates and objects, black around the art, the mask or iris, overlays, the dim, the dissolve's snapshot, text lines, the flash, the card, the fade. So a bubble dims with the room and overflows a beam's edge, and text stays at full brightness above the dim.

A dissolve keeps running if a hold is skipped and after the script ends, and it stops with a pause. Replaying the scene, leaving it for browsing and quitting end it. A new dissolve replaces one still running, and its snapshot does not hold the old one. If the app has no snapshot target, the step logs `snapshot=0` and the change is a plain cut. The snapshot target is made once when the app starts: a 960 by 544 RGB565 texture and the depth buffer vitaGL adds to a framebuffer, 3,133,440 bytes of video memory in all. Its 5-6-5 color can differ from the stage by up to 4 levels in red and blue and 2 in green, only while the dissolve runs. The log gives what each snapshot cost on the main loop, as `scene dissolve ... snapshot_us=`, and what the target took, as `renderer snapshot_target ... video_bytes= main_bytes= render_target_bytes=`. The last is the driver's own block in main memory, outside vitaGL's heaps.

The opening's `dissolve 32 2` comes from the reference video, where each frame of the change fits the old shot at zoom `1 + p` and alpha `1 - p` over the still new shot, with `p` rising by 1/32 per tick. The video skips one step at tick 3045 and the app does not copy that, so from there the app is one tick behind it.

A DS spotlight's `radius` becomes `half_width` as radius x 0.75 / 32, so 0x500 is 30 and 0xA00 is 60. The DS iris's radius 0x4000 is 384 by the same rule.

The preload waits for the first `music` track and every `sound` the scene names, and goes on if a file is missing or will not decode. A later `music` step loads its track when it runs. Replaying the scene, leaving it for browsing and quitting stop all audio, and the music also stops when the script ends.

## Text lines

Each line of narration becomes its own `.gtex` named `text_<message>_<line>`, in DXT5, white with its shape in alpha. The app has no fonts and draws these like any other texture. Bubble text works the same way, in its own color.

- Size is 29.8 screen pixels per em, smaller than the clip's 38.5, so that the opening's widest line fills about 2/3 of the screen. A line is at most 640 pixels wide, and only a wider line is squeezed, by exactly enough to fit.
- Lines are centred on the 960 pixel screen. Every line of one size has the same texture height and baseline.
- At the clip's size, the first line's ink starts at `2 + 0.75 x (8 + 3.77 x posY)` screen pixels, from the clip's 720p measurement scaled to the screen, plus the 2 pixels that centre the 540 pixel picture on the 544 pixel screen.
- At the clip's size, lines in a paragraph are 50.25 pixels apart, and the next paragraph starts `59.25 x lines + 50.25` pixels below the first line of the one above. These places are then pulled in by `29.8 / 38.5` about the middle of the message, so each message stays centred where the clip has it.
- Bubble art and bubble text are placed to land on whole screen pixels, because the screen filters textures linearly and a fractional place would soften them. With the camera at `0 192` in a room 384 DS pixels tall, screen `x` is `2.8125 x` and screen `y` is `2.8125 x (y - 190.5778)`. Under the mask with no iris open the view stays centred on the DS window, so with the same camera screen `x` is `2.8125 x (x + 42.6667)` and screen `y` is `2.8125 x (y - 191.2889)`.

The set description names what to render, and its steps use these forms, which the converter expands into the steps above:

| Key or step | Meaning |
|---|---|
| `narration_font` | Pack path of the font for narration |
| `narration` | List of `name`, `file` and `entry` for each message |
| `bubble_text` | List of `name`, `file`, `entry`, `font`, `pixels_per_em` and `color` for one line of bubble text |
| `composed_textures` | List of `name`, `source`, `width`, `height` and `parts`, each part with `crop`, `x`, `y`, `width`, `height`, and optionally `flip_x` and `flip_y`, pasted in order over transparent white |
| `["narration_show", message, paragraph, fade_ticks]` | One `text_show` per line of that paragraph, with the line's place |
| `["narration_hide", message, fade_ticks]` | One `text_hide` per line of that message |
| `["overlay", id, texture, x, y, grow_ticks]` | One `overlay`, at the texture's own size on screen |

Nothing the converter writes holds story text as text. Decoded fonts and the working files for each line stay in a work folder in the system's temporary directory, never in the output folder. The converter deletes that folder when it finishes, fails, or receives SIGINT, SIGTERM or SIGHUP, even a second one while it is stopping. Only SIGKILL can leave it behind, still outside the repository, and the next conversion removes any such folder older than an hour. `tools/rom_audit.py` refuses fonts, message files, `.gtex` files, Ogg audio and DDS textures by name and by their first bytes, and `.rgba` work files by name.

Texture names must differ across atlas pages, plates, screen textures, composed textures, narration lines and bubble text, and by more than case, because each becomes one file. A set that repeats one is refused with a `failed:` line naming it, before anything is written.

Text and composed textures go through the same bake record as other textures, `.bake_record.json` in the output folder. A text line is baked again only when its decoded text, the stored bytes of its font, its size, width limit or color, or the code that draws it changes, so a repeat run decodes no font and draws nothing. A composed texture is baked again only when its source bytes, its description or its code changes. A message that only moves needs no new texture, because a line's place is part of the scene. The record holds hashes and each line's measured width. It holds no text and no font, and the text key is not part of any hash. A line or composed texture that fails is named on stderr with `failed:`, the rest still bake, and the last good scene and manifest stay.

## Languages: `lang/`

Every language but English is an overlay on the base set. `lang/<code>/` holds only the files whose bytes differ from English, at the same relative paths: `textures/<name>.gtex`, `scripts/<name>.txt` and `.cues`, and `pause/<name>.txt`. `lang/<code>/names.txt` lists each of them, one relative path per line. The codes are `ja`, `fr`, `it`, `de`, `es`, `zhtw`, `zhcn` and `ko`.

While a language is chosen, the app reads every listed path from its folder and everything else from the base set. Texture names stay the same, so a scene, a table or the code names a texture once for every language. The one exception is the talk glyph atlas, which a language names `talk_font_<code>` in its own `scripts/talk.txt`, so an open talk can keep drawing from the old atlas. Overlay files are never packed into `scripts.pack`. On the Vita they sit at the same paths under `ux0:data/ghosttrick/assets/`, with no texture buckets.

## Manifest: `manifest.txt`

Lists what the viewer can browse and play, one per line.

```
scene opening
background st01_00
animation st01_example_000
```

## Audio: `.ogg` and `.loop`

`music/<track_name>.ogg` and `sounds/<sound_name>.ogg` are the remaster's own Ogg Vorbis files, unchanged apart from losing their wrapper. Every one must be 44100 Hz, and the converter and the app both refuse any other rate. Music plays on the BGM port and sounds on the VOICE port. Mono sounds play on both channels.

When the app opens an `.ogg` it first checks the CRC of every Ogg page, and the file must be whole pages from its first byte to its last. A bad CRC, a cut page or extra bytes after the last page log `decoder_failed` with `error=-1`, and the decoder never sees those bytes, because it can write out of bounds on damaged headers. This guards against damage only: a file built with correct CRCs and bad contents still reaches the decoder. A sound with no audio frames logs `decoder_failed` with `error=no_frames`.

`music/<track_name>.loop` exists only for a track whose wrapper sets its loop flag. It holds one line, the frame to go back to and the last frame to play:

```
1000 2000
```

A `music` step with `loop` 1 seeks to the first number after playing the frame named by the second. Without a `.loop` file it restarts at frame 0. The Ogg files' own `LoopStart` and `LoopEnd` tags are not read, because they say -1 on almost every stream.

## Scripts: `.lmg`

`scripts/<script_name>.lmg` is a DS scene script, byte for byte the decompressed file from your own USA DS ROM, in the format `docs/lmg_format.md` describes. `script_player.c` reads them before a run starts, on a background task, and never during a tick. `scripts/` stays flat: a script's path becomes its name by turning `/` into `-` and dropping a final `.xml`, so `area9/area9_start.xml` becomes `area9-area9_start`. The result follows the name rule above, and the converter refuses a path whose name would not. `tests/fixtures/script_name_pairs.h` holds invented examples of the rule.

A set lists its scripts in a `scripts` section. A set with no such section needs no ROM.

| Field | Meaning |
|---|---|
| `entry` | The script a run starts on |
| `files` | The scripts to bake |
| `language` | The language of the message data |
| `stop_at_act` | The act that ends a run |
| `stop_before` | Scripts a whole-game set leaves out, with whatever only they lead to |
| `never_taken` | Script changes the opening's scripts hold but never make |
| `timing` | The timing profile: `ds` or `remaster`. The device runs what this says |
| `card_texture` | The texture effect 66 shows |
| `motion_tables` | DS motion table name to the set animation that holds its timeline |
| `room_plates` | Room id to its plates, each a texture name and an x and y in DS pixels |
| `music_ids` | BGM id to music name. An id with no row is not requested |
| `sound_kinds` | Sound kind to sound name. A kind with no row is logged once and not played |

Every script change in a baked file has to name a file in `files` or `never_taken`, or sit inside the `stop_at_act` act. Otherwise the bake stops and names the change.

The converter reads the ROM named by `--ds-rom`, by default `extracted/ds_rom/game.nds`. A missing ROM gives one warning, keeps any scripts already baked, and everything else still converts. A ROM with any game code but `BGTE` is refused, because no other region's scripts have been compared with the trace. The conversion then stops before it converts anything, and existing output stays as it was. A script that fails its checks stops the bake the same way: no script from that run is stored, and the last good ones stay.

## Script pack: `scripts.pack`

`scripts/scripts.pack` holds a copy of every file in `scripts/` except itself, `tiles.txt` and half-written `.new` files, so the app opens one file for a whole chain instead of one per table and script. Opening a file on the Vita's card costs about 50 ms whatever its size, and the chain is about 500 files. Layout, little-endian: `GTSP`, version (u32, 1), file count (u32), then for each file its name length (u16), its name in ASCII, its data's offset from the start of the pack (u32) and its size (u32), then the data. Names are sorted. The converter, `read_ahead.py` and `route_pacing.py` each rewrite the pack after they write into `scripts/` (`tools/assets/script_pack.py`), and only when its bytes differ. A folder with no `chain.txt` has no pack. When the pack is missing or unreadable the app opens the loose files, after listing the folder once so it never opens a file the folder lacks. The app keeps the pack in memory for the chain's run, so each scene's `.anims` comes from memory too.

## Script tables

These hold no script bytes and no text, only names, numbers and places. They are rewritten only when their bytes differ, and they stay under `scripts/`, except the per-table animations.

`chain.txt` names the run: `stop <act>`, `timing <ds|remaster>`, `card <texture>`, then one `file <script_name>` line per script, in any order. A script change to a name it does not list ends the run cleanly.

`<script_name>.cues` holds the control codes narration timing needs, for every label a `0x5d` in that script names. It never holds a glyph. A script with no language file or no `0x5d` has none.

```
message <label>
page <limit> <options> <group_count> <hold of each group>
```

`<script_name>.motions` maps a motion table to its animation: `motion <table file offset in hex> <animation_name> <records_per_frame>`. `animations/t_<table_name>.anim` is that table's own animation, its name lower case, with records in the table's frame order. A one-frame table takes the first record of its frame, at 1 record per DS frame. A longer table takes all records of each frame, and in a table whose frames step down, each frame's records run in reverse. The VM picks a record as `word_index * records_per_frame + ticks_into_frame * records_per_frame / 4`. These animations are not listed in the manifest.

`rooms.txt` has `plate <room> <texture_name> <x> <y> <width> <height>`. `audio_names.txt` has `music <id> <name>` and `sound <kind> <name>`. `text_lines.txt` has `line <label> <group> <id> <texture_name> <center_x> <top_y>`, in screen pixels, from the narration bake. `balloons.txt` has a `balloon <kind or -1> <label or -> <delay>` line for each row, then one `part <texture_name> <dx> <dy> <width> <height> <after> <grow>` line per part, with `dx` and `dy` in DS pixels from the anchor to the part's centre, and `after` and `grow` in ticks. A remastered label has one row for each kind a script opens it with, and its shape is an `oval_bubble_<l or r>_<width>x<height>` texture, named by the side of its tail. A balloon with no row draws nothing and logs its name once.

`talk.txt` holds every talk: `font <texture_name>`, one `glyph <atlas_x> <atlas_y> <width> <height> <left> <top> <advance>` line per glyph, then each talk with its pages.

```
talk <label>
page <face or -> <flipped> <top_box> <fades_in> <ending> <line_count> <face_fade> <flash> <quake_level> <quake_frames> <face_sound> <more_pauses_after> <hidden_cues> [<window_shakes> <white_to_black_frames>]
cue <glyph> <wait_ticks> <effect> [<number> <volume> <ticks>]
line <x> <y> <glyph_count> <code of each glyph>
```

`ending` is 0 for a press, 1 for a script Forward that turns the page, 2 for a Forward that closes the talk, 3 for a hold that closes it, 4 for a page that turns or closes by itself once its cues are done, and 5 for a script Forward and then a press. A `cue` waits when the text reaches that glyph, and its effect is 0 for nothing more, 1 for a flash and 2 for text that fades away over the wait. Effects 3 to 8 are sounds and music, and only they carry the three extra fields: 3 plays sound kind `number`, 4 stops it, 5 starts track `number` at `volume` over `ticks`, 6 takes the music to `volume` over `ticks`, 7 stops the music over `ticks`, and 8 names the sound of the next page turn. Full volume is 256. A `balloon_sound <label> <kind>` row names the sound a shout balloon plays as it grows. `face_fade` is the number of ticks a portrait takes to fade in where it stands, or 0 for one that slides in. `face_sound` is the sound kind it arrives with, or 0 for none. A page that waits for the script before its text has a row of its own for each wait. `window_shakes` is 1 when a quake moves the box with the picture. `white_to_black_frames` covers the picture with white that fades to black over that many frames. A page with neither leaves both out. The box stays hidden until the first `hidden_cues` cues are done, or for the whole page when the number is -1.

`chain.preload` lists what a run loads before its first tick, one `animation`, `texture`, `music` or `sound` line per name.

A missing ROM keeps what is already in `scripts/`, and the tables that need only baked scripts still come out.

## Pause menu: `pause/`

`tools/assets/pause_art.py` bakes the pause menu from the `pause` section of the set description. The engine reads it in `src/app/pause_menu.c`.

- `pause/cat.txt` starts with `pages <count>`, for the DXT5 pages `pause_cat_00` onward. Each `frame <animation> <index> <ticks> <page> <x> <y> <width> <height> <left> <top>` line is one frame of the listed cat animations, in order. `x y width height` is the cell on its page. `left top` is where the cell goes, in screen pixels from the paw anchor, which the engine puts at whole pixels.
- The cat is baked at twice the atlas scale from the remaster pages. Every frame is pinned by its toe, paw row and body band to whole source pixels. Then it is placed on one shared grid whose size and anchor are multiples of 32 source pixels, so the 45/32 resize puts the anchor on a whole screen pixel. Each frame is resized as part of that grid.
- `pause/cat_track.txt` holds `every <ticks>`, `link <idle tick>` and `dissolve <ticks>`, then one `idle <row>` line and one `fidget <row>` line per tick. Rows count the `frame` lines of `cat.txt` from 0. The fidget's `play` ranges in the set description are inclusive and may run backwards. A `walk` animation adds `lead <row> <x>` lines to `cat.txt`, where the drawing's solid pixels balance, in screen pixels from the paw anchor. Its track lines are `stride <pixels>` (one cycle's travel), `pace <pixels>` (the travel per tick) and one `walk <row> <shift>` per tick. The shift is what the engine adds to the cat's place on that tick of the cycle, so that lead plus shift rises by one pace every tick.
- `pause/labels.txt` places the menu words on `pause_labels`: `label <item> <x> <y> <width> <height>` for the cream word, the same cell `selected_column` pixels to the right for the ghost blue word, and `arrows <x> <y> <size>` for the right-pointing arrow, with the left-pointing one beside it.
- `pause/widgets.txt` places everything the submenus draw on `pause_widgets`. `text <style>.<key> <x> <y> <width> <height>` is one baked string: style `row` and `header` in Chiaro at 30 points (white, or orange for headers), `bar` at 26 points, and `language` for each language's name in its own font. `slice <style> <corner> <x> <y> <width> <height>` is a pill or box drawn nine-sliced, with corners `corner` pixels square. `flame <number> <lit> ...` is one meter flame, `cell <name> ...` a small picture such as `arrow_down`, and `glyph <button> <x> <y> <size>` points at that face button's cell on `hud_sheet`, so the menu shows the same Vita buttons as the pills. `preview <plate> <left> <top> <width> <height>` names the room plate the High Contrast row shows and the part of it to show, as fractions of the plate, so the same line fits the plate of either art set.
- `pause/people.txt` is the notebook for the People screen, baked by `tools/assets/pause_people.py` from the `pause.people` section. `order` lists person ids in the DS strip order, `skip_people` and `skip_places` the ids the DS leaves out (art variants), `first_people` and `first_places` the entries an empty tab shows at level 10, and `place_count` how many place ids exist. Ids count from 1, as the script's notebook op stores them. `face <id> <texture>` and `place <id> <texture>` name the 372 by 280 DXT1 art for a person or place, `thumb <name> <x> <y> <width> <height>` its cell on `pause_people_thumbs` (with `unknown` and the red `frame`), and `note <list> <id> <level> <texture>` a 448 by 304 DXT5 card holding the title band and the profile for that level, list 1 for people and 2 for places. The engine shows the card with the highest level at or below the one the story reached, or the lowest card when none is. The text comes from the remaster's database messages at bake time, keyed `database_` plus the DS label (`%s_sub_%03d` title, `%s_sub2_%03d` place name, `%s_%03d` profile). `pause_people_spot` is the left panel's spotlight on its dark red floor. The person-to-portrait map in `pause.people.portraits` was matched by eye; the remaster numbers its portraits without names.
- `pause_spotlight` is the database screen's ring pool, rebuilt as a full circle and drawn 1:1. `pause_backdrop` is a `screen_textures` entry, and so is `title_logo`, the remaster's English `title_up` logo drawn on the title screen.

## Source files

The byte offsets the converter reads from the remaster's files, and only those. For what the fields mean see [frame_mapping.md](../../docs/frame_mapping.md), and for the format codes and pack names see [inventory.md](../../docs/inventory.md). Numbers are little-endian.

`.asrc`, in `audio_file.py`, read only from the path under `natives/android/streaming/sound`, because the same name under `natives/android/sound` is a 16-byte stub:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | The letters `srcd` |
| 8 | 4 | Size of the Ogg file |
| 12 | 4 | The letters `ogg` and a space |
| 28 | 4 | Channels |
| 36 | 4 | Sample rate |
| 52 | 1 | Loop flag |
| 53 | 4 | Loop start frame, not aligned |
| 57 | 4 | Last frame, not aligned |
| 78 | 4 | Where the Ogg file starts, which must be 86 |
| 86 | | The Ogg file, starting with `OggS` |

`.tex`, in `texture_tool.c` and `texture_encoder.py`:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | The letters `TEX` and a zero byte |
| 8 | 2 | Width |
| 10 | 2 | Height |
| 12 | 2 | Must be 1. Meaning unknown |
| 14 | 1 | Must be 1. Meaning unknown |
| 15 | 1 | Mip count times 16 |
| 16 | 4 | Format code |
| 40 | 8 | Offset of the top mip's pixels |
| 52 | 4 | Size of the top mip's pixels |

`.user`, in `timeline_file.py`:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | The letters `USR` and a zero byte |
| 32 | 8 | Position of the RSZ block |
| RSZ + 0 | 4 | The letters `RSZ` and a zero byte |
| RSZ + 12 | 4 | Object count |
| RSZ + 24 | 8 | Offset of the object type table, from the RSZ block |
| RSZ + 32 | 8 | Offset of the object data, from the RSZ block |

A record holds 20 16-bit values. The converter reads values 0, 1, 2, 6 and 7. It calls 1 and 2 the anchor and 6 and 7 the point, because what they stand for is not established. The root's trailing values 0 and 2 are unknown and unused.

KPKA packs, in `pack_files.py`:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | The letters `KPKA` |
| 4 | 1 | Version, which must be 4 |
| 8 | 4 | Entry count |
| 16 | | The entry table, 48 bytes per entry |

An entry holds, in order, two 4-byte path hashes, then 8-byte values for the offset, stored size, plain size and attributes. The low 4 bits of the attributes are the compression method. The last 8 bytes are not read.

`.msg` version 22, in `message_file.py`:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | Version, which must be 22 |
| 4 | 4 | The letters `GMSG` |
| 16 | 4 | Entry count |
| 24 | 4 | Language count |
| 32 | 8 | Position of the string area |
| 72 | | One 8-byte position for each entry |
| entry + 24 | 8 | Position of the entry's name |
| entry + 40 | | One 8-byte position per language. Slot 1 is English |

The string area runs to the end of the file. Each byte is stored as `plain ^ previous stored byte ^ key[index % 16]`, and strings are UTF-16LE with a zero ending. Text holds tags of the form `<TRCK verb attribute="value" />`. The reader knows `mes_wait_set`, `mono_pos_set`, `paragraph_end`, `auto_pf` and `mono_type_set`, and refuses any other.

The 16-byte key is not in this repository. `tools/assets/extract_text_key.py` finds it in the library inside your own copy of the Android package and saves it as `text_key.bin` beside the packs. It never prints the key.

1. Entry names are ASCII, so every high byte in them is zero, and that gives the key bytes that fall on high bytes directly from the stored bytes of a message file in the packs.
2. A regular expression finds every 16-byte window of the library that has those bytes at those places.
3. A window counts as the key only if it decodes the whole string area so that every entry name holds only letters, digits and `_`, every string is strict UTF-16 and every string ends before the next one starts.

Exactly one distinct key must pass. No key, hash, position or expected byte is stored in the code. The converter reads `text_key.bin` only for a set with `narration` or `bubble_text`, and stops before any other work if the file is missing or the wrong size. The tool writes the key to a temporary `text_key_*.bin` file with owner-only permissions and renames it into place, so a stopped run leaves either the old file or a whole new one, and git ignores the temporary name as well. SIGINT, SIGTERM and SIGHUP delete the temporary file, even if a second one arrives while it is stopping. SIGKILL leaves it behind.

`tools/rom_audit.py` refuses a file named `text_key.bin` and, by rule, any `.so` file or ELF library, because a library copied out of the package holds the key. When `extracted/remaster_apk/text_key.bin` exists, the audit also searches every tracked or unignored file for the key:

- any 8 bytes in a row of the key, in forward order, reverse order or with its 2-byte or 4-byte words swapped, as raw bytes, as a Python bytes literal, as C octal escapes, as hex text with anything between the bytes, or as decimal numbers with anything between them
- the whole key in base64, URL-safe base64, base32, base85 or as one big number
- the MD5, SHA-1, SHA-256 or SHA-512 digest of the key, as raw bytes or hex text

The audit also reads text saved as UTF-16. It reads each file's working copy and, when that differs, its staged copy, but never commit history, so a key that was committed and later removed is not found. It cannot find a compressed or encrypted copy of the key, or a piece shorter than 8 bytes. Without a key file it prints `key search skipped`, so a run in CI or a clean clone never looks for the key. It also cannot tell whether a key file holds the right bytes. Run it with the real key file in place before pushing.

`.oft`, in `font_file.py`:

| Offset | Size | Use |
|---|---|---|
| 0 | 4 | The letters `FBFO` |
| 4 | | An OpenType or TrueType font XORed with a repeating 8-byte key |

The key differs per file. The converter recovers it from the first 12 bytes of the font, whose values are fixed by the font format and its table count.

## Test audio

`tests/fixtures/sine_stereo_ogg.h` and `sine_mono_ogg.h` hold synthetic sine waves encoded with libvorbis at quality 0.1: 1 second of stereo at 440 and 660 Hz, and 0.25 seconds of mono at 880 Hz. They contain no game data. The stereo file's decoded CRC-32 is pinned in `tests/fixtures/fixture_facts.h`, and matched between arm64 and x86_64 builds with `-ffp-contract=off`. A test that edits a fixture and still wants it decoded calls `ogg_edit_refresh_crcs` from `tests/fixtures/ogg_edit.h` afterwards, because the app refuses a page whose CRC no longer matches.
