# Assets

New objects, ground, scenery, music and sound effects for the level editor, made by players. This needs version 2.0.0 of the mod or newer, and 2.1.0 for music and sounds and for trying your own `.png`. In the game: open the level browser, then **Assets**. Every asset is an entry of its own: one object, one kind of ground, one piece of scenery, one song or one sound. A level that uses some asks players to download just those before it starts.

## The easy way: let the game do it

This needs a version of the mod newer than 2.1.0. With an older one, go straight to **Share it**.

1. In the level browser, open **Assets**, press **Share an asset** and pick a picture, a sound or an `.ipk`. For files of an object (`.tpl` or `.tpl.ckd` and so on), go into their folder, the one that holds `cache` or `world`, and press **Use this folder**.
2. To try it in the editor first, choose it under **On this PC** and press **Add to the editor**.
3. On the **Share** page, type what it is called, and press **Make the file**. The game makes the one file you need. Its folder opens, and so does the form on GitHub, filled in already.
4. Drag the file into the **Files** box and press **Create**.

## Pictures as scenery, ground or objects

These need no cooking and no `.zip`. Share the `.png` files as they are, up to 10 MB each (GitHub's limit for pictures). Each becomes an asset of its own. With one file, it has the name from the form; with several, each is called what its file is called.

Choose what a picture becomes, in the game or under **What a picture becomes** in the form:

| | |
| - | - |
| `scenery` | Only to look at. This is what you get if you choose nothing |
| `ground` | Solid ground of any shape, with the picture repeated inside. Best with a picture whose sides fit together |
| `solid` | An object to stand on |
| `platform` | An object to stand on that players can jump up through |
| `deadly` | An object that hurts players |
| `bouncy` | An object that players bounce on |

Objects have the shape of what can be seen in the picture, without holes. You can change that hitbox in the game, on the page where you add or share the picture; the game then fills in **Hitbox** in the form. With several pictures at once in a `.zip`, put it into the names where they differ: `lamp.deadly.png`.

**Animated:** in the game, under **Share an asset**, press **Select several** and choose the pictures, or choose one `.gif`. They are put on one sheet, up to 64 of them, and you set how fast they play. A sprite sheet you already have works too: press **Animation and movement** and say how many are across and down. The same page makes an object move by itself: in a line, in a circle, spinning or swinging. The game then fills in **Animation** and **Movement** in the form, and you upload one plain `.png`.

**Ground with edges:** choose **Ground** and press **Edges** to give it another picture for its top, its sides and its bottom. The mod makes the corners, puts everything on one sheet and fills in **Edges** in the form.

**Behaviour:** the **Behaviour** button makes an object that players can break, collect or hit, with lums, an effect and a sound. The game fills in **Behaviour** in the form.

- See-through parts stay see-through, so cut your picture out first.
- Up to 2048 x 2048 is used. Larger ones are made smaller.
- 100 pixels are about one unit in a level, at least 1 and at most 8 units for the longer side. Everybody can scale it in the editor.
- Cut off empty space around the picture, or it is hard to place.
- Pictures do not move by themselves. In the editor, objects can be given a movement.
- Pictures in a `.zip` with cooked files or `.ipk` files are left out, as they are usually only previews.
- To try one in the editor first, put it into `my assets` as described under **Try it**.

## Music and sounds

These need no cooking, and `.mp3` and `.wav` files no `.zip`. GitHub does not take `.ogg` and `.flac` files as they are, so put those into a `.zip`. Each file becomes an asset of its own. With one file, it has the name from the form; with several, each is called what its file is called, so give them good names.

- 10 seconds or more is **music**: in stereo, up to 6 minutes, and it plays over and over. Shorter is a **sound**.
- All are made equally loud, so nobody gets a fright.
- To try one in the editor first, put an `.mp3`, `.wav` or `.flac` into `my assets` as described under **Try it**.
- Sounds and objects can be in the same `.zip`.

## Make an object, ground or scenery

1. Make the files. The game can cook them for you: see **Files as text** below. Files cooked with another tool, such as Ubi-Canvas, work too (`.ckd` for the PC version of Rayman Legends).
2. Give them a folder of their own: `world/<short name>/`. Capital letters, spaces and accents in names are put right when you upload, so you don't need to care about them. An asset can only **add** files. Files with the name of a game file are left out, so it cannot change the game or other levels.
3. If you can, make a scene (`.isc`) in that folder and place your object in it once, set up the way it should be when somebody takes it. **Without a scene, one is made for you** from the object's `.act` or `.tpl`, or the `.fcg` of ground and scenery, with the usual settings. This works for nearly everything; the report says what was made. It can hold several objects: each becomes an asset of its own when you share it, under its name in the scene. The editor makes a missing scene in the same way, but takes one object at a time: to try several, give each a folder or an `.ipk` of its own.
4. If your pictures are used for ground or scenery, also add the `atlascontainer.ckd` that your tool made. Only the entries of your own pictures are taken.
5. Put everything into an `.ipk`, or keep the folders as they are: `cache/itf_cooked/pc/world/...`.

The picture in the marketplace is drawn from the asset's own files: ground and scenery as they are in your scene, animated objects in their `stand` animation. You don't need to make one. An asset that only uses pictures of the game gets a plain icon, and so does one with a 3D model.

Several assets of yours may share files, such as pictures, as long as those files are exactly the same in each. The scenes have to be different ones.

## Files as text

The mod cooks files itself, so you need no other tool. In a folder `world/<short name>/` it takes:

- `.tpl`, `.act`, `.isc`, `.tsc`, `.fcg`, `.gmt` and `.msh` files as text, written the way the game's makers wrote theirs: `params = { NAME = "Actor_Template", Actor_Template = { ... } }`.
- `.png` files as pictures. Where a file calls for `lamp.tga`, a `lamp.png` is enough.
- `.wav` and `.mp3` files as sounds, called `.wav` in the other files.
- `.ckd` files, as they are. If there is a text with the same name, the text counts.

The easiest start is an object that is close to what you want: select it in the editor, open **All game settings** and press **Make my own version**. That saves its files as text into `my assets`. Settings you leave out get their usual value. Parts the mod cannot read yet stay in the text as `RAW = "..."`; leave those alone. Animations (`.anm`, `.skl`, `.pbk`) have no text form, but an object can use those of the game. `includeReference` and `.isc` files in XML are not supported.

To upload, press **Share** in the game: it cooks everything and makes the `.zip`. Text files in a `.zip` you made yourself are not cooked on GitHub.

## Try it

Put the `.ipk`, `.png`, sound file or folder with cooked files into `LevelEditor\my assets` in the game's folder (**Assets**, **On this PC**, **Open folder**), press **Look again** and then **Add**. Objects are in the palette under **Modded**, under the name of the file. Music is in the list of songs, and sounds are where sounds are chosen. Levels with it cannot be shared until it is in the marketplace. When you download it from there, it takes the place of your own copy. Your own `.png` and sound files are an exception: choose the one from the marketplace in your level instead.

## Share it

1. A `.png`, `.mp3` or `.wav` is ready as it is. Put anything else into one `.zip`: `.ipk` files, folders with cooked files, `.ogg` or `.flac`. GitHub takes up to 25 MB, and up to 50 objects can come at once. Use either plain files or one `.zip`, not both.
2. [Open the form](../../../issues/new?template=assets.yml), drop the files into it and give it a name. Each object, picture and sound gets an entry of its own, with only the files it needs. The short name is then the first part of theirs: `harbour` makes `harbour-lamp` and `harbour-crate`.
3. A program checks it within a few minutes and answers with pictures, sounds to listen to, a list of all files and what is wrong. Every file must really be what its name says. Edit the issue to try again.
4. A maintainer looks at it. Once it is approved it is in the marketplace, and the issue is closed.

To **update** assets, open a new issue with the same short name, from the same GitHub account. A single asset out of many can be updated alone, with its full short name. An object in a scene of its own must stay in that scene at the same place, because levels look for it there. To have an asset taken out, ask in an issue.

## For maintainers

- Look at the report: it shows the pictures, lists every file, and has a link to listen to each sound. If you can, try the asset in the game. Then add the label `approved`. That publishes the upload that was checked last. If it changed since, nothing is published.
- If an upload was changed within the last day, the first approval is held back, in case it was meant for what was there before. Look again, then add the label again.
- For messages on Discord, make two webhooks there and save their addresses under **Settings**, **Secrets and variables**, **Actions**, as `ASSET_SUBMISSION_WEBHOOK` (somebody opened a submission) and `APPROVED_ASSET_WEBHOOK` (it is in the marketplace now). Without them nothing is sent. They can be for the same channel.
- The pictures and sounds of an issue are in a branch called `preview-` and its number, which goes away when the issue is closed.
- Approve one issue, wait until it is closed, then the next: GitHub lets only one wait in line. If an approved issue stays open, take the label off and add it again.
- To have an issue checked again: **Actions**, **Assets**, **Run workflow**, with its number.
- To take an asset out: **Actions**, **Assets**, **Run workflow**, with its short name. Players who have it keep it.
- The labels `assets` and `approved` must exist, and only people you trust may set labels (GitHub's "Triage" role and above).
- `index.json` and `packs/` are written by the workflow. The assets themselves are files of the release `assets`. That release must stay a pre-release: the mod updates itself from the latest release.
- `tool/game-files.bin` holds hashes of the names of the game's files, nothing of the files themselves. `node assets/tool/make-game-files.mjs` makes it anew.
