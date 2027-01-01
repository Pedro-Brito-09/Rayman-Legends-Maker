# Rayman Legends Maker

Create, upload and play custom levels for Rayman Legends, right inside the game.

**[Download the installer](https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/latest/download/Rayman-Legends-Maker-Setup.exe)** · [Guide](docs/GUIDE.md) · [Discord](https://discord.gg/FPz3BGuKuG)

## What it does

- **Level editor in the game:** ground, enemies, platforms, triggers, moving objects, music, light and more, using the game's own objects
- **Online levels:** share your levels and play, like and comment on everyone else's
- **Leaderboards:** Fastest, All Teensies and Most lums for every level
- **Replay ghosts:** race one or several runs at once, yours or other players', or just watch them
- **Asset marketplace:** use objects, scenery, music and sounds other players made, or [share your own](assets/README.md)
- **Import:** open levels made in Ubi-Canvas

## You need

- Rayman Legends on Steam or Ubisoft Connect, up to date
- Windows 10 or 11, a mouse and a keyboard

Mods that change the game's `.exe` are fine. Ubisoft Connect support is new: if the mod does not start there, send `LevelEditor\log.txt` from the game folder.

## Install

1. Close the game.
2. Download and open [the installer](https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/latest/download/Rayman-Legends-Maker-Setup.exe). It finds the game and puts the latest version in.
3. Start the game and press **F2**, or pick **Level editor** in the pause menu.

Windows may warn about an unknown publisher, because the installer is not signed.

From 1.9.9 on, the mod updates itself: it looks on GitHub when the game starts and while it is open, and a new version is there the next time you play. You can turn that off in the editor under **Menu > Settings**. If you have an older version, run the installer once.

### Without the installer

1. Close the game.
2. Download the zip from the [latest release](https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/latest).
3. In Steam, right click Rayman Legends > **Manage** > **Browse local files**. In Ubisoft Connect, open the game's page > **Properties** > **Open folder**.
4. Copy `dinput8.dll` from the zip into that folder, next to `Rayman Legends.exe`.
5. Start the game and press **F2**, or pick **Level editor** in the pause menu.

To remove the mod, delete `dinput8.dll`. Your levels are in the `LevelEditor` folder.

## Good to know

- Once you open the editor, the game stops saving your progress until you restart it. The mod does not change the game's own files or your save.
- You can play online levels without an account. To share levels and get on the leaderboards, link your Discord account in the game.
- Antivirus programs can set off false alarms, because the mod loads together with the game.
- Something wrong? Send `LevelEditor\log.txt` along when you report it.

## Build it yourself

You only need this to change the mod. Players can use the [installer](https://github.com/Pedro-Brito-09/Rayman-Legends-Maker/releases/latest/download/Rayman-Legends-Maker-Setup.exe).

1. Install [Node.js](https://nodejs.org) 24 and [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) (the `ucrt-x86_64` zip).
2. Set `LLVM_MINGW` to the llvm-mingw folder. If the game is not in Steam's usual folder, set `RAYMAN_LEGENDS` to its folder.
3. Run `npm run build`. The mod is then `mod/out/dinput8.dll`. `npm run install-mod` also copies it into the game, and `npm run installer` builds the installer.

| Folder | What is in it |
|---|---|
| `mod/src` | The mod, in C++ |
| `mod/test`, `test` | Tests. Most of them need the game installed |
| `assets` | The asset marketplace, and how to share an asset |
| `installer` | The installer |
| `src/scene` | Reads and writes the game's scene files |
| `tools` | Makes the object list and the download |
| `relay/looks.tsv` | Sizes and colours of objects, for the small level pictures |

The level server is not part of this repo.

A free fan-made mod. Not made or approved by Ubisoft. You need your own copy of the game; none of its files are in this download. The logo on the installer uses art from Rayman Legends, which belongs to Ubisoft.

## License

The code is under the [GNU General Public License v3.0](LICENSE). You can use and change it, but if you release your version, you have to share its source under the same license. This does not cover Rayman Legends itself, which belongs to Ubisoft.
