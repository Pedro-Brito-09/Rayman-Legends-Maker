# Assets

New objects, ground and scenery for the level editor, made by players. This needs version 2.0.0 of the mod or newer. In the game: open the level browser, then **Assets**. Every asset is an entry of its own: one object, one kind of ground or one piece of scenery. A level that uses some asks players to download just those before it starts.

## Make one

1. Cook your files for the PC version of Rayman Legends, for example with Ubi-Canvas. You need the cooked files (`.ckd`), not the pictures you started from.
2. Give them a folder of their own: `world/<short name>/`. Small letters, numbers, `_` and `-` only, and no spaces in the names of scenes. An asset can only **add** files. Files with the name of a game file are left out, so it cannot change the game or other levels.
3. Make a scene (`.isc`) in that folder and place your object in it once, set up the way it should be when somebody takes it. It can hold several objects: each becomes an asset of its own when you share it, under its name in the scene. To try them in the editor first, give each a scene and an `.ipk`.
4. If your pictures are used for ground or scenery, also add the `atlascontainer.ckd` that your tool made. Only the entries of your own pictures are taken.
5. Put everything into an `.ipk`, or keep the folders as they are: `cache/itf_cooked/pc/world/...`.

The picture in the marketplace is drawn from the asset's own files: ground and scenery as they are in your scene, animated objects in their `stand` animation. You don't need to make one. An asset that only uses pictures of the game gets a plain icon.

Several assets of yours may share files, such as pictures, as long as those files are exactly the same in each. The scenes have to be different ones.

## Try it

Put the `.ipk` into `LevelEditor\my assets` in the game's folder (**Assets**, **On this PC**, **Open folder**), press **Look again** and then **Add**. It is in the palette under **Modded**, under the name of the file. Levels with it cannot be shared until it is in the marketplace. When you download it from there, it takes the place of your own copy.

## Share it

1. Put the `.ipk` or the folders into a `.zip`, up to 25 MB (GitHub's limit). For many at once, put several `.ipk` files into it, or scenes with several objects, up to 50 objects.
2. [Open an issue](../../../issues/new?template=assets.yml) and drop the zip into it. With several objects in the zip, each gets an entry of its own, with its own picture and only the files it needs. The short name you choose is then the first part of theirs: `harbour` makes `harbour-lamp` and `harbour-crate`.
3. A program checks it within a few minutes and answers with what it found and what is wrong. Edit the issue to try again.
4. A maintainer looks at it. Once it is approved it is in the marketplace, and the issue is closed.

Only share what you made, or what its makers let you share. Files copied from a game are not taken.

To **update** assets, open a new issue with the same short name, from the same GitHub account. A single asset out of many can be updated alone, with its full short name. An object in a scene of its own must stay in that scene at the same place, because levels look for it there. To have an asset taken out, ask in an issue.

## For maintainers

- Look at the report, the files and the picture, and try the asset in the game. Then add the label `approved`. That publishes the upload that was checked last. If it changed since, nothing is published.
- Approve one issue, wait until it is closed, then the next: GitHub lets only one wait in line. If an approved issue stays open, take the label off and add it again.
- To take an asset out: **Actions**, **Assets**, **Run workflow**, with its short name. Players who have it keep it.
- The labels `assets` and `approved` must exist, and only people you trust may set labels (GitHub's "Triage" role and above).
- `index.json` and `packs/` are written by the workflow. The assets themselves are files of the release `assets`. That release must stay a pre-release: the mod updates itself from the latest release.
- `tool/game-files.bin` holds hashes of the names of the game's files, nothing of the files themselves. `node assets/tool/make-game-files.mjs` makes it anew.
