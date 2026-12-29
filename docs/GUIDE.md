# Level editor guide

## Start

1. Start Rayman Legends as usual. The mod is `dinput8.dll` plus the `LevelEditor` folder in the game's folder. With every start it looks on GitHub for a newer version and puts it in place for the next start; **Menu > Settings > Update by itself** turns that off. If Discord is running, your status there shows the level you play or that you are in the editor; it never names a level you are still building. **Menu > Settings > Show in Discord** turns that off. **What's new**, at the bottom of the online levels and in the editor's menu, lists what changed in each version.
2. Open the editor in one of two ways: press **F2**, or pick **Level editor** in the game's pause menu. The levels other players shared come first; your own are under **My levels**. Pick **My levels**, then **New level**, choose a look and press **Create**.
3. Press **Play** (F5) to try it. **F2** brings you back to editing.

**Esc** opens the editor's own menu when nothing is selected, and so does **Menu** at the top left: resume, play, save, share, your levels, online levels, settings, controls and the way back to the gallery. Arrow keys and Enter work there too. Leaving asks about unsaved changes.

Once you open the editor, the game stops saving until you start it again, so test runs cannot touch your progress.

## Build

- **Ground:** pick a style on the left and drag out a block, or press B. Drag its points to shape it. Double click an edge, or the grass along it, to add a point; keep holding to drag it.
- **Objects:** pick one on the left and click to place it. Right click or Esc when done. "Main" holds the main set: 498 objects that were tried in the game, one by one. "Everything" searches all 5,573 objects in the game; many of those need other objects before they do anything.
- **Presets:** the last group on the left. Select some objects and press **Save selection**; they are then there in every level. Click one, then click where it goes.
- **Import levels made in Ubi-Canvas:** press F2, then **My levels** and **Import**. Press **Import folder** and put the file from Ubi-Canvas in it: the `patch_PC.ipk` it makes (or any other `.ipk`), a single `.isc.ckd` scene, or a whole `cache` folder. Press **Look again**, find the level and press **Import**. You first see what comes along and what does not; **Open it** then makes a new level that you can change, play and save. A `patch_PC.ipk` that is already in the game's folder is listed too. The files themselves are only read. Left behind are: movement the editor has no tool for (those objects stand still), objects, pictures and sounds that were added to the game, and music, which you choose again under Mood. A shared level can be up to 4 MB after compression, which is far more than even the biggest imported levels need. Only share levels you made, or have the maker's permission for.
- **Bubbles with a prize:** a Heart bubble or Lum bubble placed on its own hangs there from the start. A Big lum bubble appears when a player comes close, and floats up. Link a trigger to a bubble and it appears when a player walks in; link a Bulb of lums to it and it comes out of the bulb.
- **Pictures:** press **Show pictures** above the list once. The mod photographs every object and every look for a new level in your own game, which takes three to four minutes, and keeps the result in `LevelEditor\pictures.png` and `LevelEditor\looks`. The button is on the **New level** page too. Those files show the game's art, so do not pass them on. Delete them to take new ones.
- **Properties:** the panel on the right shows what is selected. Rest the mouse on a row to read what it does. Drag a number to change it, or click it and type. A changed setting turns blue, and the small round arrow next to it puts it back to normal.
- **What it does:** the settings that matter most for this object, such as how far an enemy walks, how often a launcher shoots or how long a laser is. **All game settings** below it lists every number the game keeps for the object, under the game's own names. Those are for trying out; many have no visible effect.
- **Pipes and planks:** logs, pipes, planks and piers. Draw them like ground, as an open line to walk on.
- **Roots, waterfalls and lum chains:** pick one, click to place it, then pull its blue dots to bend it. Double click the blue line to add a dot, press Del to remove the one you pulled last. The gold dots of a lum chain show where its lums stop.
- **Laser:** hurts players who touch the beam. With **Hurts the players** off it only changes colour.
- **Cake, chocolate and guacamole to dig** (in Breakables): blocks Murphy eats a tunnel through when a player presses the Murphy button, from left to right, or from the top down if the block is tall. Pull the corner to make one larger. Choose how big the hole gets, and whether it grows back behind the players. The chocolate has spikes that hurt.
- **Colours:** click a colour to open the picker. Drag in the square and the rainbow bar, type a code like `#FF8800`, or press **Take from level** and click any place in the level. Your last colours stay under **Recent**.
- **Movement:** select something and choose Line, Circle or Spin. Set how far it goes in the panel or drag the blue handle, then choose Slow, Normal or Fast, or an exact time.
- **Trigger** (in Logic): one object for everything that sets something off. Choose when: a player gets in, every player is in, a player hits it, the camera sees it, or all enemies in it are beaten. Then choose how often, and whether it sets things off, turns them on or turns them off.
- **Relay:** passes a trigger on to what it is linked to. It can also pause and resume what moves, or turn things on and off.
- **Camera shake:** link a trigger to it. Choose a small jolt, a big jolt or a rumble.
- **Music trigger:** plays another song when a player gets in, or stops the music. **Sound zone** plays rain, wind and other sounds of the game around the players.
- **Links:** place a trigger from Logic, select it, press L and click what it should set off.
- **Secret rooms:** put a wall from **Walls behind** or scenery over the room and bring it to the front. Place **Hide when close** (in Logic), press L and click each object that covers the room. It fades away while a player is inside and comes back when they leave. To keep it open, choose **Hides for good**.
- **Murphy:** objects he can move, cut or tickle need nothing else. When a player is near one, Murphy comes; press the Murphy button and he does it. To keep him out of a level, turn him off in **About level**.
- **Dress it up:** select ground and press this to grow fitting plants or props on top of it. **Another try** rolls again, **Clear** takes them away.
- **Several objects at once:** drag a box around them. H mirrors them as one, Q and E turn them, + and - resize them. **K** selects everything of the same kind.
- **Locked objects:** tick **Locked** on an object, and clicks go past it. Hold **X** to see and click locked ones anyway. They still cannot be moved or deleted until you untick **Locked**; **About level** can unlock them all at once.
- **T** drops what is selected onto the ground below it. Scenery and objects also snap their feet to the ground when you place them close to it; hold Ctrl to stop that.
- **Searching** also knows everyday words: try "enemy", "trampoline", "goal" or "frog". Ctrl+F jumps to the search box, Ctrl+A selects its text to type something else. **In this level** above the results takes you to the ones you already placed, one after another (with Shift it selects them all). The button below the results looks through all of the game.
- **Rows of the same object:** copy it with Ctrl+D or an Alt drag, move the copy where it belongs, and press Ctrl+D again: each next one goes just as far on.
- **Sprinkling plants:** pick scenery, hold Shift and drag. It scatters them along the way of the mouse, each a little different. Close to ground they stand on it.
- **Used lately**, at the top of the list, holds the last twelve objects you placed. **I** picks up the object under the mouse, with its size and settings, to place more like it.
- **Scenery with several pictures:** **,** and **.** switch to the previous or next one, while you place it or when it is selected.
- **Something in the way?** **1**, **2** and **3** hide what is behind, at and in front of the players. **N** hides what is selected, **Shift+N** shows everything again. This is only for editing; it all shows when you play.
- **Enemies that move by themselves** also move while you edit, so you see their way. A line leads to the dot where they belong.
- **Older versions:** when you save, the version before it is kept, up to eight for each level and at most one every two minutes. **About level** lists the last four; a click brings one back, and Ctrl+Z undoes that. The files are in `LevelEditor\older`.
- **Forgot something?** **About level** has a check-up. It also points out likely mistakes: triggers that set nothing off, objects that wait for a trigger nobody linked, portals that lead nowhere, two of the same object in one place, something lost far away. Click one to go there.
- **How far is a jump?** Hold **R**: the lines show how far and how high players get from the ground below the mouse.
- **Your way:** after a test run, the way each player took is drawn over the level, with a cross where they died. **J** shows or hides it.
- **Camera zone** (in Logic): changes the camera's distance while a player is inside, as usual, slowly or at once. With **View stays inside it** the camera stops at the zone's edges; in a zone no larger than the screen it stands still. The edge of the screen then stops the players too, so where they should leave, let a second zone with a higher **Priority** overlap.
- **Sounds:** the editor uses the game's own menu sounds, as loud as sound effects are in the game's options. Turn them off under Help (F1), "Editor sounds".
- **Cups and Teensies:** **About level** sets how many lums the bronze, silver and gold cup take (normally 150, 300 and 600). There is no lucky ticket in custom levels. The Teensy counter is out of 10, or out of 3 if you choose that. You can also type any other number: then a Teensy with the count shows when one is freed and in the pause menu, instead of the game's own counter. **None** leaves the counter out. Out of 10 or 3, each Teensy you place gets the next index in the counter; its panel shows it and lets you change it.
- **3D view:** the **3D** button or C shows the level from the side. Drag with the right button to look around, hold W and S to fly forward and back through the depth, A and D to go sideways, and E and Q to go up and down (while nothing is selected). F takes you to the selected object, whatever its depth. The blue handle of a selected object pulls it nearer or pushes it away. C goes back.
- **Handles:** **Normal**, **Move**, **Rotate** and **Scale** at the top left of the level (or M) choose what a selected object's handles do. Move has an arrow for each direction (also depth, in the 3D view) and a square for moving freely; Rotate has a ring; Scale has one handle for the width, one for the height and a square for both. They also work on ground and on several objects at once, which always keep their proportions. Hold Ctrl for no snapping.
- **Grid:** the **Grid** button shows or hides the grid (as does G) and sets its size. Snapping has its own button and also works while the grid is hidden.
- **Tint and fog:** a selected object has a **Tint**, which colours its picture, and a **Fog colour**, which fades it towards one colour, as the game does with far-away scenery (Ubi-Canvas calls it ColorFog).
- **Mood:** music (61 songs from the game, 30 of them from Back to Origins), sky colour, light and picture effects. The light has three parts: **Background** (deeper than -0.9), **Middle** (where the players are) and **Foreground** (nearer than 0.9), each with a light from the front and one from behind that shines on the edges. If the foreground has its own light, light objects only light their own part. Music starts when you play the level, not in the editor. If you hear none, check that music is turned up in the game's own options.
- **F1** lists every key.

Levels are saved in `LevelEditor\levels`, one small `.json` file each. They only name the game's objects and contain none of its art, so they are safe to pass on.

## Share

**About level > Share online** uploads the open level. First finish it yourself, from the start (F5) through the exit door; after any change to its objects you finish it again. This keeps out levels that cannot be done, but someone who edits the file by hand can get around it. **Levels > Online** lists everyone's: play or like them, or edit a copy of those whose maker allows it. Only the maker can update or remove a level.

**Who can remix it:** nobody but you can open your shared level in the editor, unless you tick **Others can remix this** under **About level** and share it. To change your mind later, tick or untick it and press **Share the new version**. This is a rule of the mod, not a lock: to play a level the game has to download it, so someone with tools of their own could still get at it.

That right belongs to the secret `id` in `LevelEditor\settings.json`, so keep that file private and backed up.

**More** on a level shows all about it: plays, likes, Teensies, objects, times and how many lums each cup takes. Point at a picture to read what it stands for. Levels shared before 1.9.7 say nothing about Teensies and cups until their maker shares them again. There you can report it (rude, broken, copied, something else), hide it, or hide everything by its maker. Hiding is only for you; undo it under **My levels > Shared online > Hidden**.

When you share, the game takes a screenshot of the view behind the **About level** page, without the editor's panels. Move the view first to choose it; sharing again replaces it. To change only the picture, press **Retake picture** on the page of your level (**More**) or in **About level**, move the view and press **Take picture**. A level without a screenshot shows a small picture of its busiest spot, drawn on your PC with your palette pictures. If you see dots in place of objects, open a level and press **Show pictures** on the left once.

## Difficulty

Levels have one to five skulls, the ones the game uses itself.

- **The maker's guess:** pick skulls under **About level** before you share. You can change it later on the level's page.
- **Votes:** the first time you finish somebody else's level, the game asks how hard it was. Only players with a linked Discord account who finished the level can vote, once each. Change your vote under **More** on that level.
- **What is shown:** the maker's guess until 3 players voted, then the average of the votes. A level without a guess shows the votes from the first one on.
- **Finding levels:** the skull button above the list shows only levels of one difficulty. Click it again for the next.
- **Moderators** see a **Lock** button there. It keeps the difficulty as it is; clicking a skull sets another one and locks that. Votes are still counted meanwhile, and decide again after **Unlock**.

## Accounts

To share, like or report levels, link your Discord account with the button at the bottom of the Online page. Your Discord name becomes your maker name. Your best times on online levels are kept on this PC, and in your account once you link one. Click your name there to see your profile, and **Account** on it to sign out on every PC or to delete your account with everything you shared.

## Profiles

Click any player's name, in the list, on a level, in a leaderboard or under **Hidden**, to open their profile. It shows their Discord picture, name and username, since when they are here, and the levels they shared. It counts the plays and likes on those levels, the levels by other makers they finished, and on how many of those they are the fastest. Everyone can see it, also without an account. Profiles of blocked players are hidden.

Name and picture are taken from Discord when you link. After changing them there, click **Update from Discord** on your own profile. Accounts linked before version 1.4 have no picture until then. Without one, the first letter of the name is shown.

## Best times

**More** on a level shows its leaderboards, 50 places each, and how many players finished it:

- **Fastest**: the best times.
- **All Teensies**: the best times of runs in which every Teensy of the level was freed. Nobody gets on it in a level without Teensies.
- **Most lums**: who finished with the most lums. Between equals the faster one is first. When several play together, their lums are added up.

One run can count on all three, and each keeps your own best. Finish a level from the browser, from its start, and your best time goes there if your Discord account is linked. A maker's own run counts too. Times never reset. When a maker changes the objects in a level it gets a new version, and every time shows on which one it was set (v1, v2, ...).

When a moderator takes a time off, the player starts over on that level: any other time counts again, also a slower one. The same time never comes back. That takes them off the other two lists as well; **Take off** on **All Teensies** or **Most lums** only takes them off that one.

The game measures the times itself, so someone who changes the mod can send a false one. Moderators see **Take off** next to each time, and can block the player on one of their levels. The clock counts whole frames: at 60 pictures a second times are exact to about 17 thousandths.

## Ghosts

When you finish a level from its start, the mod keeps a recording of your best run on each of the three leaderboards: where every player was, how they moved and what they wore, 60 times a second. Play the level again and that run plays along as a ghost: see-through, silent, and in nobody's way. **Restart level** in the pause menu starts the ghost and the clock over with you; going back to a checkpoint does not.

An online level begins with **3, 2, 1, GO**, when you join and when you restart it. Until GO everybody stands at the start and only the pause menu works; then the clock, the recording and the ghosts start together. When you try your own level from the editor there is no countdown, but the clock also waits until you have landed. Runs from before version 1.9.10 began a moment after the player could move, so those ghosts have a small lead.

**More** on a level has a **Ghost** button that says who runs along whenever you press **Play**: nobody, your best, or the fastest. **Race** next to a time picks that run for one go, on any of the three leaderboards. At the end you see how much faster or slower you were.

To race several at once, tick the boxes next to their times, on one leaderboard or on all three, and press **Race them**. Each ghost then has its name above it. The game can show four characters at once, so four ghosts fit, or fewer when a run was made by several players.

### Watching runs

**Watch** next to a time plays that run without you playing: the view follows the ghost, and you hear it. **Watch them** does the same with all the runs you ticked. Move the mouse for the controls: pause, a bar to skip to any moment, four speeds, and whose ghost to follow. With the keyboard:

| Key | What it does |
| --- | --- |
| Space | Pause and go on |
| Left, Right | 5 seconds back or ahead |
| Up, Down | Faster or slower |
| Tab | Follow the next ghost |
| Mouse wheel | Zoom |
| R | Start over |
| Esc | Stop, back to the level's page |

Ghosts touch nothing, so lums, cages and breakable objects stay as they were, and doors that a player opens stay shut. Skipping moves only the ghosts, not the level; **Start over** brings moving platforms back in step. Watching counts as neither a play nor a finish.

If your Discord account is linked, your best runs go online, where anyone can race them. A run that is your best on several leaderboards is kept only once, and a new best replaces the old one. Before version 1.9.8 only the run of the best time was kept, so places on the other two may have no ghost until you beat them. Runs go when the level is removed, when a moderator takes the time off, or when you delete your account. A run made while offline or not linked is sent later. Times from before version 1.9 have no ghost until you beat them. Runs longer than half an hour are not recorded (with more players, the half hour is shared between them), and one that is over 256 KB stays on your PC.

Your own runs are in `LevelEditor\ghosts`. When a level gets a new version its old ghosts stay, so one may run through ground that was moved since.

## Remove the mod

Delete `dinput8.dll` and `LevelEditor` from the game's folder, and `cache\itf_cooked\pc\world\leveleditor`. Copy `LevelEditor\levels` first if you want to keep your levels.
