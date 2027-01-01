# Level editor guide

## Start

1. Start Rayman Legends as usual. The mod is `dinput8.dll` plus the `LevelEditor` folder in the game's folder. With every start it looks on GitHub for a newer version and puts it in place for the next start; **Menu > Settings > Update by itself** turns that off. If Discord is running, your status there shows the level you play or that you are in the editor; it never names a level you are still building. **Menu > Settings > Show in Discord** turns that off. **What's new**, at the bottom of the online levels and in the editor's menu, lists what changed in each version.
2. Open the editor in one of two ways: press **F2**, or pick **Level editor** in the game's pause menu. The levels other players shared come first; your own are under **My levels**. Pick **My levels**, then **New level**, choose a look and press **Create**.
3. Press **Play** (F5) to try it. **F2** brings you back to editing.

**Esc** opens the editor's own menu when nothing is selected, and so does **Menu** at the top left: resume, play, save, share, your levels, online levels, settings, controls and the way back to the gallery. Arrow keys and Enter work there too. Leaving asks about unsaved changes.

While you are in the editor or a custom level, the game does not save, so nothing you do there can touch your progress. Opened from the title screen, the editor first loads your save, as **Continue** does. Going back to the gallery brings your own progress back, and the game saves again.

## Build

- **Ground:** pick a style on the left and drag out a block, or press B. Drag its points to shape it. Double click an edge, or the grass along it, to add a point; keep holding to drag it.
- **Objects:** pick one on the left and click to place it. Right click or Esc when done. "Main" holds the main set: 502 objects that were tried in the game, one by one. "Everything" searches all 5,573 objects in the game; many of those need other objects before they do anything.
- **Presets:** the last group on the left. Select some objects and press **Save selection**; they are then there in every level. Click one, then click where it goes.
- **Import levels made in Ubi-Canvas:** press F2, then **My levels** and **Import**. Press **Import folder** and put the file from Ubi-Canvas in it: the `patch_PC.ipk` it makes (or any other `.ipk`), a single `.isc.ckd` scene, or a whole `cache` folder. Press **Look again**, find the level and press **Import**. You first see what comes along and what does not; **Open it** then makes a new level that you can change, play and save. A `patch_PC.ipk` that is already in the game's folder is listed too. The files themselves are only read. Left behind are: movement the editor has no tool for (those objects stand still), objects, pictures and sounds that were added to the game, and music, which you choose again under Mood. A shared level can be up to 4 MB after compression, which is far more than even the biggest imported levels need. Only share levels you made, or have the maker's permission for.
- **Bubbles with a prize:** a Heart bubble or Lum bubble placed on its own hangs there from the start. A Big lum bubble and King Lum appear when a player comes close, and float up; both give ten lums. Link a trigger to a bubble and it appears when a player walks in; link a Bulb of lums to it and it comes out of the bulb.
- **Pictures:** press **Show pictures** above the list once. The mod photographs every object and every look for a new level in your own game, which takes three to four minutes, and keeps the result in `LevelEditor\pictures.png` and `LevelEditor\looks`. The button is on the **New level** page too. Those files show the game's art, so do not pass them on. Delete them to take new ones.
- **Properties:** the panel on the right shows what is selected. Rest the mouse on a row to read what it does. Drag a number to change it, or click it and type. A changed setting turns blue, and the small round arrow next to it puts it back to normal.
- **What it does:** the settings that matter most for this object, such as how far an enemy walks, how often a launcher shoots or how long a laser is. **All game settings** below it lists every number the game keeps for the object, under the game's own names. Those are for trying out; many have no visible effect. Lines marked **(template)** belong to the kind of object, such as how an enemy takes hits; changing them changes only this one object. Scenery has none of those, and enemies that come out of a spawner keep the game's own.
- **Enemies:** **Hits it takes** is how many hits beat it. **Lums when hit**, **Lums for more hits** and **Lums when beaten** say what it gives, and it can give a heart or be made impossible to hit.
- **Pipes and planks:** logs, pipes, planks and piers. Draw them like ground, as an open line to walk on.
- **Roots, waterfalls and lum chains:** pick one, click to place it, then pull its blue dots to bend it. Double click the blue line to add a dot, press Del to remove the one you pulled last. A root linked to a trigger grows out or goes back; **Easing** sets whether it starts slowly (in), slows down at the end (out) or both. The gold dots of a lum chain show where its lums stop.
- **Laser:** hurts players who touch the beam. With **Hurts the players** off it only changes colour.
- **Cake, chocolate and guacamole to dig** (in Breakables): blocks Murphy eats a tunnel through when a player presses the Murphy button, from left to right, or from the top down if the block is tall. Pull the corner to make one larger. Choose how big the hole gets, and whether it grows back behind the players. The chocolate has spikes that hurt.
- **Colours:** click a colour to open the picker. Drag in the square and the rainbow bar, type a code like `#FF8800`, or press **Take from level** and click any place in the level. Your last colours stay under **Recent**.
- **Movement:** select something and choose Line, Circle or Spin. Set how far it goes in the panel or drag the blue handle, then choose Slow, Normal or Fast, or an exact time.
- **Advanced movement:** press **Advanced: timeline** under Line, Circle and Spin to build a movement from up to 50 steps. It goes on from the movement the object already had, and a timeline opens at the bottom. **Move** goes to a place and can turn the object and change its size on the way, **Circle** goes round a point, **Wait** rests, **Jump** is at another place at once, and **Set off** triggers what the object is linked to. **Shake** trembles left and right or up and down, and **Effect** plays particles or a sound of the game where the object is.
  - Press **Space** or drag the red line to see the movement right in the level. For objects that cannot be shown moving, a red outline does it.
  - Drag the end of a block to change its time, the block itself to do it earlier or later, and the two dots on its curve to change the easing: how softly it starts and stops. The panel on the right has exact numbers, and **Split** cuts the step at the red line.
  - Mouse wheel over the timeline: zoom. Right drag: slide. **Ctrl** while dragging: off the grid. **Del** and **Ctrl+D** delete and copy the step while you work in the timeline.
  - Click a step and the object stands where that step ends. Whatever you do to it there changes that step: move it, turn it, resize it, or drag the points of ground to bend its shape (in Move, Circle and Jump). The steps after it keep that shape until one has its own. A Jump takes no time, so put a Wait or a Move after it to see it. The white outline is where it starts. **Start**, on the left of the timeline, goes back to the object itself.
  - An **Effect** that goes on, such as smoke or fire, plays until a second Effect step ends it.
  - **Groups move too:** group some objects (Ctrl+G) and give the group a movement. They move, turn, grow and shake as one.
  - Scenery made with **Dress it up** and attached objects do not follow single points, only the ground as a whole.
  - After the last step it can **Go back** the same way, **Start over**, or **Stay** there.
- **Trigger** (in Logic): one object for everything that sets something off. Choose when: a player gets in, every player is in, a player hits it, the camera sees it, or all enemies in it are beaten. Then choose how often, and whether it sets things off, turns them on or turns them off. **Delay** makes it wait before that happens.
- **Treasure chest** (in Collectibles): press **Add a stop** in its panel and drag the stop where the chest should go. Every stop says how the chest gets there: run, jump, take off, fly, land, swim, dive, along the ceiling, wait there for the players, or tease them there until a trigger linked to the chest goes off again. It can also have speeds of its own, and from any stop on the chest can be open to hits or not, and in view of the camera or not. **Add a stop after this** puts one in between. The chest sets off when a player comes close, or when a trigger linked to it goes off, and can be hit open at its last stop, where it gives its lums.
- **Chest intro** (in Logic) is the cutscene before a chase: the chest sleeps, wakes up and runs off. Put it where the players should stand, about 5 m before a treasure chest, and link it to that chest. It starts when a player comes close, or when a trigger linked to it goes off. In its panel you choose which world it is from. It plays once: after the players died, the chest runs off right away.
- **chest destroyed** (search for it in All) is the cutscene where everybody cheers. Link a treasure chest or a trigger to it. In its panel you choose whether it gives lums and how many, and whether it ends the level.
- **Rescue rooms** (in Basics) are hidden rooms with a small challenge and a Teensy, mostly the King or the Queen. Place a **Rescue door** in the level and press **Add its entrance** in its panel; drag the entrance to where the room is. Doors seen from the side are entered, and left, on the side their opening faces (**H** turns them); touching their back hurts. Build the challenge there, with a Teensy cage at the end and a **Rescue ritual** next to the cage. Once the Teensy is free the players celebrate, come back next to the door and get a heart from the Teensy. A Checkpoint next to the door counts as reached from then on; without one the mod adds an unseen one. The ritual takes the closest Teensy and the door of its own room; link it (L) to another cage or door to choose yourself. A rescue does not end the level: that still takes an Exit door.
- **Relay:** passes a trigger on to what it is linked to. It can also pause and resume what moves, or turn things on and off, and it has a **Delay** of its own.
- **Camera shake:** link a trigger to it. Choose a small jolt, a big jolt or a rumble.
- **Bumpers:** under **Throws players**, choose **To a spot** and drag the spot to where players should land. With **Lands at depth** they go to another layer, further back or to the front, and stay there. Put ground at that depth under the spot, and another bumper there to bring them back.
- **Dark Rayman** (in Enemies): the shadow from the invaded levels. Place his zone where he should appear. When a player enters it, he shows up after a moment and does everything that player did. You choose how far behind he is and whom he hurts. He stays until that player dies. To end the chase, place another one and set it to **He leaves**: it works when a player enters it, or when a trigger linked to it goes off. Racing ghosts are hidden while he is there, because the game has only one set of them.
- **Music trigger:** plays another song when a player gets in, or stops the music. **Sound zone** plays rain, wind and other sounds of the game around the players.
- **Links:** place a trigger from Logic, select it, press L and click what it should set off.
- **Attach:** select an object, press U (or **Attach to...**) and click another one. It then goes and turns along with that one while playing, and moves with it in the editor. Attached objects can have a movement of their own and carry others. **Disappears with it** removes it when the other one is picked up, popped or beaten. Enemies follow sideways but still fall and walk by themselves. In the In level list, attached objects stand below what they are attached to: the arrow folds them away, and the eye, the lock and Shift include them (while searching, only what is listed).
- **Secret rooms:** put a wall from **Walls behind** or scenery over the room and bring it to the front. Place **Hide when close** (in Logic), press L and click each object that covers the room. It fades away while a player is inside and comes back when they leave. To keep it open, choose **Hides for good**.
- **Murphy:** place a **Murphy trigger** (in Logic) to bring him in: when a player gets in, he comes and stays. Set it to **He leaves** to send him away again; you can use as many as you like. While he is there, objects he can move, cut or tickle need nothing else: when a player is near one, press the Murphy button and he does it. If several are in reach he goes to the closest. The trigger's panel can also let him play with small creatures such as rats and spiders, in the whole level. Levels made before there were such triggers keep him from the start; the button in the panel of a Murphy trigger changes that.
- **Ducks:** a **Duck trigger** (in Logic) turns all players into ducks when one gets in. Set another one to **Turn back** to end it. After a restart, players are what they were at the last checkpoint.
- **Mosquitoes:** place a **Mosquito** (in Logic) where mosquitoes should wait. Players jump onto one to fly, and the screen then moves on by itself; the panel sets how fast, which way and how far away the camera is. A **Mosquito speed** zone changes that on the way. Place a second Mosquito set to **Get off here** (the windsock) where the flight ends, before the exit door. It is a checkpoint too.
- **Wagon** (in Platforms): Murphy pushes it along. **How far it goes** sets where it stops.
- **Murphy's wheel** (in Platforms): link it to what it should turn. A group turns as one, round its middle; a single object turns round its own. The wheel's settings say how far it turns each way.
- **Dress it up:** select ground and press this to grow fitting plants or props on top of it. **Another try** rolls again, **Clear** takes them away.
- **In level:** the third tab on the left (or O) lists everything in the level by type. Click a name to select the object and go there; with Shift you select several, or everything under a heading. The eye hides objects while you edit, the lock makes clicks go past them. The search box searches the list too. What you select in the level is shown in the list.
- **Icons and names:** objects you cannot see when playing, such as triggers, cameras and sounds, show an icon and their name. They are the icons of the editor the game was made with. Untick **Names in the level** in that tab to hide the names.
- **Selecting:** click anywhere an object shows, also grass that hangs over an edge. The empty corners of its box only count when nothing else is there. Click again to reach what lies beneath. For objects this uses the pictures from **Show pictures**; without them it goes by the box.
- **Zones:** click the border, the icon, the name, or anywhere inside where nothing else is. Click again for the next zone at that spot. Dragging inside a zone still draws a selection box; to move the zone, drag its icon, name or border.
- **Triggers:** drag the lower right corner to make one as wide and as tall as you like. The upper left corner stays where it is.
- **Several objects at once:** drag a box around them. H mirrors them as one, Q and E turn them, + and - resize them. **K** selects everything of the same kind.
- **Locked objects:** tick **Locked** on an object, and clicks go past it. Hold **X** to see and click locked ones anyway. They still cannot be moved or deleted until you untick **Locked**; **About level** can unlock them all at once.
- **T** drops what is selected onto the ground below it. Scenery and objects also snap their feet to the ground when you place them close to it; hold Ctrl to stop that.
- **Searching** also knows everyday words: try "enemy", "trampoline", "goal" or "frog". Ctrl+F jumps to the search box, Ctrl+A selects its text to type something else. **In this level** above the results takes you to the ones you already placed, one after another (with Shift it selects them all). The button below the results looks through all of the game.
- **Rows of the same object:** copy it with Ctrl+D or an Alt drag, move the copy where it belongs, and press Ctrl+D again: each next one goes just as far on.
- **Sprinkling plants:** pick scenery, hold Shift and drag. It scatters them along the way of the mouse, each a little different. Close to ground they stand on it.
- **Used lately**, at the top of the list, holds the last twelve objects you placed. **I** picks up the object under the mouse, with its size and settings, to place more like it.
- **Scenery with several pictures:** **,** and **.** switch to the previous or next one, while you place it or when it is selected.
- **Length:** pipes, walls and other long pieces are drawn from one point to another, and you drag their ends afterwards. If a piece of scenery only has a size, **Change its length** gives it two ends, if the game can stretch it. **Thickness** makes it thicker or thinner. Some, such as Coffin platform, grow in whole stones only.
- **Something in the way?** **1**, **2** and **3** hide what is behind, at and in front of the players. **N** hides what is selected, **Shift+N** shows everything again. This is only for editing; it all shows when you play.
- **Enemies that move by themselves** also move while you edit, so you see their way. A line leads to the dot where they belong.
- **Saves by itself:** while you edit, the level is saved into its own file every three minutes when something changed. A new level gets its file that way too. The version you saved yourself before that is kept under **Older versions**.
- **Posts** are only posts. Tick **A Teensy is tied to it** to have one to free there.
- **Older versions:** when you save, the version before it is kept, up to eight for each level and at most one every two minutes. **About level** lists the last four; a click brings one back, and Ctrl+Z undoes that. The files are in `LevelEditor\older`.
- **Forgot something?** **About level** has a check-up. It also points out likely mistakes: triggers that set nothing off, objects that wait for a trigger nobody linked, portals that lead nowhere, two of the same object in one place, something lost far away. Click one to go there.
- **How far is a jump?** Hold **R**: the lines show how far and how high players get from the ground below the mouse.
- **Your way:** after a test run, the way each player took is drawn over the level, with a cross where they died. **J** shows or hides it.
- **Camera zone** (in Logic): changes the camera's distance while a player is inside, as usual, slowly or at once. With **View stays inside it** the camera stops at the zone's edges; in a zone no larger than the screen it stands still. **Left**, **Right**, **Top** and **Bottom** stop it at just those edges. The edge of the screen then stops the players too, so where they should leave, let a second zone with a higher **Priority** overlap.
- **Sounds:** the editor uses the game's own menu sounds, as loud as sound effects are in the game's options. Turn them off under Help (F1), "Editor sounds".
- **Cups and Teensies:** **About level** sets how many lums the bronze, silver and gold cup take (normally 150, 300 and 600). There is no lucky ticket in custom levels. The Teensy counter is out of 10, or out of 3 if you choose that. You can also type any other number: then a Teensy with the count shows when one is freed and in the pause menu, instead of the game's own counter. **None** leaves the counter out. Out of 10 or 3, each Teensy you place gets the next index in the counter; its panel shows it and lets you change it.
- **Teensies' looks:** select a Teensy, or anything one waits in, and pick **Who it is** and **Clothes**: yellow, orange, green, blue or purple, the colours they wear in the five worlds of the game. A **Leaf screw** can have a Teensy inside too: choose it under **What is inside**. Players ground pound next to the plant to pull out a cage, then hit the cage. It counts like any other.
- **3D view:** the **3D** button or C shows the level from the side. Drag with the right button to look around, hold W and S to fly forward and back through the depth, A and D to go sideways, and E and Q to go up and down (while nothing is selected). F takes you to the selected object, whatever its depth. The blue handle of a selected object pulls it nearer or pushes it away. C goes back.
- **Handles:** **Normal**, **Move**, **Rotate** and **Scale** at the top left of the level (or M) choose what a selected object's handles do. Move has an arrow for each direction (also depth, in the 3D view) and a square for moving freely; Rotate has a ring; Scale has one handle for the width, one for the height and a square for both. They also work on ground and on several objects at once, which always keep their proportions. Hold Ctrl for no snapping.
- **Grid:** the **Grid** button shows or hides the grid (as does G) and sets its size. Snapping has its own button and also works while the grid is hidden.
- **Tint and fog:** a selected object has a **Tint**, which colours its picture, and a **Fog colour**, which fades it towards one colour, as the game does with far-away scenery (Ubi-Canvas calls it ColorFog).
- **Mood:** music (203 songs from the game, sorted by world, with the musical levels, the dojo, invasions, bosses and Back to Origins), sky colour, light and picture effects. The light has three parts: **Background** (deeper than -0.9), **Middle** (where the players are) and **Foreground** (nearer than 0.9), each with a light from the front and one from behind that shines on the edges. If the foreground has its own light, light objects only light their own part. Music starts when you play the level, not in the editor. If you hear none, check that music is turned up in the game's own options.
- **Modded music and sounds:** the marketplace also has music and sound effects. Once added, music is in the list of songs under **Modded** (Mood and Music trigger), and sounds are in the list of a **Sound zone**, under **Sound** of a trigger or relay, and among the effects of an advanced movement. To use a sound of your own, put an `.mp3`, `.wav` or `.flac` into the folder under **Assets**, **On this PC**, press **Look again** and then **Add**. To use it in a level for others, press **Share** there first. Anything of 10 seconds or more counts as music and can be up to 6 minutes long.
- **Your own pictures:** press **Assets**, **On this PC**, **Choose a file**, pick a picture from anywhere on your PC (`.png`, `.jpg`, `.bmp`, `.webp` or `.gif`; it is copied, so the original stays as it is), and choose what it becomes: **Scenery**, **Ground** (the picture repeats inside any shape), or an object that is **Solid**, a **Platform** to jump up through, **Deadly** or **Bouncy**. Objects have the shape of what can be seen in the picture. That hitbox is drawn on top of the picture, and you can change it: drag a point to move it, click the line to add one, right-click a point to remove it. **Automatic** brings back the shape of the picture. A hitbox has up to 40 points and no holes, and of a **Platform** only the green part on top holds players. It is in the palette under **Modded** and works like all others of its kind. See-through parts stay see-through. To share a level with it, put the picture into the marketplace, get it from there and place that one.
- **Ground with edges:** choose **Ground** and press **Edges**. Pick a strip for the **Top**, such as grass, and if you like others for the **Sides** and the **Bottom**. Draw all of them lying, with the outside up, and with a left and right end that fit together; the mod turns them and bends the corners out of them. Of a strip that is more than twice as long as it is high, it takes the part that repeats best. Set how high the edge is and where in it players stand (the yellow line). **Paint the corners yourself** opens the sheet with all strips and corners in your paint program: save it at the same size and it is used as it is.
- **Changing an object of the game into your own:** select it, open **All game settings** and press **Make my own version**. Its files are saved as text into a folder under `my assets`, which opens. Change what you like with Notepad, put your own `.png` and `.wav` files next to them, then press **Add** under **Assets**, **On this PC**. If something is wrong, the mod says in which file and line. After a change, press **Add again**: the level that is open then shows it.
- **Animated and moving objects:** on the same page, **Animation and movement** makes a picture come alive. Press **Select several** while choosing a file to take the pictures of an animation (they play in the order of their names, up to 64), or choose an animated `.gif`. For a sprite sheet, choose **Several on a sheet** and set how many are across and down. Then set how many play a second, and whether they start over or go back and forth. **Movement** is what the object does when you place it: a line, a circle, spinning or swinging. You can still change it for each one in the level, like any other movement. The hitbox is that of the first picture. Ground cannot be animated, but it can move.
- **Objects that break, can be collected or react:** press **Behaviour** on the same page. **Breaks**: it is gone after 1 to 9 hits, and can give up to 100 lums. **Pickup**: players take it by touching it. **Reacts**: it shakes, hops, grows or spins at every hit. Choose an effect and a sound for the moment it happens. In the editor the same choices are in the panel of the object, for each one you placed. Link it to something, and breaking, collecting or hitting it also sets that off. This works for everything made from a picture except ground. After players die, broken objects are back, but each gives its lums only once in a run.
- **Hearing and seeing effects first:** the play icon next to an effect, sound or song plays it, and choosing one plays it too. A small box shows what it looks like. This is in the behaviour of your own objects, in movement steps, in the sound of triggers and relays, and in sound zones. Songs have the icon too, under **Mood** and in a **Music trigger**: it plays up to 10 seconds of the song, also in the editor, where the music of the level itself stays off.
- **Finding assets:** the buttons above the list of the marketplace show only objects, ground, scenery, music or sounds. They work together with the search.
- **Modded assets:** **Modded** in the palette holds objects other players made, and **Get more assets** opens the marketplace. A level that uses them asks players to download them before it starts. They are kept in a file of their own in the game's folder, `RL_Maker.ipk`; no file of the game is changed. **Share** next to a file under **On this PC** makes the file to upload and opens the form for it. How to make your own: [assets/README.md](../assets/README.md).
- **F1** lists every key.

Levels are saved in `LevelEditor\levels`, one small `.json` file each. They only name the game's objects and contain none of its art, so they are safe to pass on.

## Share

**About level > Share online** uploads the open level. First finish it yourself, from the start (F5) through the exit door; after any change to its objects you finish it again. This keeps out levels that cannot be done, but someone who edits the file by hand can get around it. **Levels** lists everyone's as cards with their picture. Point at a card and press **Play**, or click it to open its page, where you can also like it or edit a copy if its maker allows that. Only the maker can update or remove a level.

**Who can remix it:** nobody but you can open your shared level in the editor, unless you tick **Others can remix this** under **About level** and share it. To change your mind later, tick or untick it and press **Share the new version**. This is a rule of the mod, not a lock: to play a level the game has to download it, so someone with tools of their own could still get at it.

That right belongs to the secret `id` in `LevelEditor\settings.json`, so keep that file private and backed up.

The page of a level shows all about it: plays, likes, Teensies, objects, times and how many lums each cup takes. Point at a picture to read what it stands for. Levels shared before 1.9.7 say nothing about Teensies and cups until their maker shares them again. Under **More** on that page you can report it (rude, broken, copied, something else), hide it, or hide everything by its maker. Hiding is only for you; undo it under **My levels > Shared online > Hidden**.

**Add to gallery**, under **More** on that page, hangs a painting of the level at the right end of your Main Gallery, which grows to make room. Jump into it to play, like into any other painting; afterwards you are back in front of it. Stand under it and press the suitcase button (**P**, or **Y** on a gamepad) to open the page of the level. Its frame shows how hard the level is. The same button takes the painting down again. Up to 12 levels can hang there, and only you see them.

**Painting** (in Basics) takes players to another shared level. Open that level's page, press **More**, then **Copy id**, and paste it as the painting's **Level Id**: it then shows that level's picture and difficulty by itself. Players jump into it as into the game's own paintings. With **Count as completion** on, jumping in finishes your level, with the time and lums so far; such a painting can take the place of the exit. Off, players leave without finishing. When you try it from the editor, F2 or finishing the other level brings you back to yours.

**Hubs.** A hub is a level that leads to other levels of yours. Tick **Make it a hub** on the New level page, or **This is a hub** under About level. It needs a Start and an Exit door, but nobody has to finish it before you share it, and it has no Teensies, times or difficulty. Under Your levels, **+ Add level** next to a hub makes a level under it; for a level you already have, pick the hub at **Under** on its About level page. Levels under a hub show indented below it, on your PC, and online on the page of the hub in place of the best times. Put a Painting in the hub for each of them: its panel lists them to pick from, once they are shared. Players who finish or leave such a level come back to the hub, in front of its painting. Share again after you change which hub a level is under.

When you share, the game takes a screenshot of the view behind the **About level** page, without the editor's panels. Move the view first to choose it; sharing again replaces it. To change only the picture, press **Retake picture** under **More** on the page of your level or in **About level**, move the view and press **Take picture**. A level without a screenshot shows a small picture of its busiest spot, drawn on your PC with your palette pictures. If you see dots in place of objects, open a level and press **Show pictures** on the left once.

Both need a level server. The mod uses https://rayman-legends-editor.duckdns.org; players cannot change it in the game. To try another one, close the game and set `"server"` in `LevelEditor\settings.json`. To move everyone, change the address in `mod/src/browse.cpp` and hand out a new version.

## Difficulty

Levels have one to five skulls, the ones the game uses itself.

- **The maker's guess:** pick skulls under **About level** before you share. You can change it later on the level's page.
- **Votes:** the first time you finish somebody else's level, the game asks how hard it was. Only players with a linked Discord account who finished the level can vote, once each. Change your vote on the page of that level.
- **What is shown:** the maker's guess until 3 players voted, then the average of the votes. A level without a guess shows the votes from the first one on.
- **Finding levels:** the skull button above the list shows only levels of one difficulty. Click it again for the next.
- **Moderators** see a **Lock** button there. It keeps the difficulty as it is; clicking a skull sets another one and locks that. Votes are still counted meanwhile, and decide again after **Unlock**.

## Comments

**Comments** on the page of a shared level or hub shows what players wrote about it, newest first. Everyone can read them; to write one, link your Discord account. A comment has up to 200 letters. A level keeps its newest 100 comments, and up to 20 by the same player. Letters the game's font does not have become plain ones, or a question mark.

- **Delete** takes away your own comment. On your own level you can delete anyone's.
- **Report** tells the moderators about one. After reports from 3 different addresses it disappears until a moderator looks.
- Your comments go when you delete your account, and all comments of a level go when it is removed.

## Moderators

A level disappears for everyone once 3 different addresses reported it, until a moderator looks. To make yourself a moderator:

1. In the game open the level browser and click your name at the top, then **Account**. Your maker code is there.
2. Run `powershell -ExecutionPolicy Bypass -File tools\vps.ps1 -Vps <address> -Key <key file> moderator` and type the code, or run `levels moderator <code>` on the VPS itself. The same command again undoes it. (On a PC: `node relay/server.mjs moderator <code>`, then restart the server.)

You then get a **Reports** button next to the search, and more buttons under **More** on the page of a level: *It is fine* (clears the reports and shows the level again), *Hide for everyone*, *Block maker* (all their levels disappear and they cannot share or report) and *Remove for ever*.

Levels with reported comments are in that list too. Next to a reported comment are *It is fine*, *Delete* and *Block*, which hides all levels and comments of its writer.

- A blocked maker stays blocked with that Discord account, but could make another one. On a server without accounts, deleting the mod's `settings.json` is enough.
- If the server runs behind a proxy, set `"trustProxy": true` in its settings. Otherwise all reports seem to come from one address and nothing is hidden by itself. Without a proxy leave it out, or anyone can fake their address.
- `"hideAfter": 5` in the settings changes the 3.

## Accounts

To share, like or report levels, link your Discord account with the button at the bottom of the Online page. Your Discord name becomes your maker name. Your best times on online levels are kept on this PC, and in your account once you link one. Click your name there to see your profile, and **Account** on it to sign out on every PC or to delete your account with everything you shared.

## Profiles

Click any player's name, in the list, on a level, in a leaderboard or under **Hidden**, to open their profile. It shows their Discord picture, name and username, since when they are here, and the levels they shared. It counts the plays and likes on those levels, the levels by other makers they finished, and on how many of those they are the fastest. Everyone can see it, also without an account. Profiles of blocked players are hidden.

Name and picture are taken from Discord when you link. After changing them there, click **Update from Discord** on your own profile. Accounts linked before version 1.4 have no picture until then. Without one, the first letter of the name is shown.

## Best times

**Best times** on the page of a level shows its leaderboards, 50 places each, and how many players finished it:

- **Fastest**: the best times.
- **All Teensies**: the best times of runs in which every Teensy of the level was freed. Nobody gets on it in a level without Teensies.
- **Most lums**: who finished with the most lums. Between equals the faster one is first. When several play together, their lums are added up.

One run can count on all three, and each keeps your own best. Finish a level from the browser, from its start, and your best time goes there if your Discord account is linked. A maker's own run counts too. Times never reset. When a maker changes the objects in a level it gets a new version, and every time shows on which one it was set (v1, v2, ...). The leaderboards then show the times on the newest version; the arrows next to the lists go to older versions, or to all of them together. Each list keeps one run for each player, their best on any version, so someone whose best was on version 1 shows there until they beat it.

When a moderator takes a time off, the player starts over on that level: any other time counts again, also a slower one. The same time never comes back. That takes them off the other two lists as well; **Take off** on **All Teensies** or **Most lums** only takes them off that one.

The game measures the times itself, so someone who changes the mod can send a false one. Moderators see **Take off** next to each time, and can block the player on one of their levels. The clock counts whole frames: at 60 pictures a second times are exact to about 17 thousandths.

## Ghosts

When you finish a level from its start, the mod keeps a recording of your best run on each of the three leaderboards: where every player was, how they moved and what they wore, 60 times a second. Play the level again and that run plays along as a ghost: see-through, silent, and in nobody's way. **Restart level** in the pause menu starts the ghost and the clock over with you; going back to a checkpoint does not.

An online level begins with a quick **3, 2, 1, GO** (one second in all), when you join and when you restart it. Until GO everybody stands at the start and only the pause menu works; then the clock, the recording and the ghosts start together. When you try your own level from the editor there is no countdown, but the clock also waits until you have landed. Runs from before version 1.9.10 began a moment after the player could move, so those ghosts have a small lead.

The page of a level has a **Ghost** button that says who runs along whenever you press **Play**: nobody, your best, or the fastest. **Race** next to a time picks that run for one go, on any of the three leaderboards. At the end you see how much faster or slower you were.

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

## The level server

To put it online for everyone, with screenshots in Discord, see [SERVER.md](SERVER.md).

The server stands between players and Roblox, so the Roblox key never leaves it. It needs Node.js and nothing else.

To try it on this PC, with levels kept as files in `relay/data`:

    npm run server

To keep levels in your Roblox experience:

1. At https://create.roblox.com/dashboard/credentials make an API key for your experience, with the data store permission to read, create, update and delete **objects/entries**.
2. Copy `relay/settings.example.json` to `relay/settings.json`. Put the key in `key` and the experience's universe ID in `universe`. Do not share this file.
3. Run `node relay/server.mjs check`. It writes, reads and deletes one test entry.
4. Run `npm run server`.

By default only this PC can reach the server. For other players it has to run on a computer that is always on, behind an HTTPS address. Set `"trustProxy": true` if a proxy in front of it adds `X-Forwarded-For`. Run only one server per datastore: it keeps the list of levels in memory.

## Remove the mod

Delete `dinput8.dll`, `RL_Maker.ipk` and `LevelEditor` from the game's folder, and `cache\itf_cooked\pc\world\leveleditor`. Copy `LevelEditor\levels` first if you want to keep your levels.

### How it saves space and requests

Levels and the list are packed before they are stored (`relay/pack.mjs`): levels to about 1/17 of their size or less. Places are kept to the millimetre. The list is stored in pieces of 500 levels, as in Prism's database, and only pieces that changed are written.

| What happens | Roblox requests |
|---|---|
| Server starts | 1, plus 1 for every 500 levels |
| Browse, search, sort | 0 |
| Look at a profile | 0 to 2 the first time, then 0 while the server remembers it |
| Link Discord for the first time | 4 at most |
| Look at a level's leaderboard | 1 the first time, then 0 while the server remembers it |
| Open a level | 1 the first time, then 0 while the server remembers it |
| Read a level's comments | 1 the first time, then 0 while the server remembers them; 0 if there are none |
| Write, delete or report comments | 1 for all changes to a level's comments within a minute, and 1 for its piece of the list |
| Set a new best time with its run | 1 for the run; the time goes with the leaderboard and the account |
| Set a new best with all Teensies or most lums | 1 for its run, if it is not the best time too; the rest goes with the leaderboard |
| Race a ghost | 1 the first time, then 0 while the server remembers it |
| Share a new level | 3 |
| Update or remove a level | 2 |
| Report a level, or lock its difficulty | 1 |
| Plays, likes and difficulty votes | together, at most 1 a minute for every 500 levels |
| Keep a vote with the player who gave it | at most 1 a minute for each player |

A run is squeezed to 5 to 10 KB for a minute of play (`mod/src/replay.cpp`), and a player has one to three for each level they finished: one for each different run that is their best on a leaderboard. It is the biggest object stored after the levels themselves.

No image is stored in Roblox. The list holds which objects stand where for the drawn picture (`relay/look.mjs`, about 28 characters) and the number of the screenshot's Discord message (about 10). The server remembers recently seen screenshots; only others are fetched from Discord, with 2 requests each. Profile pictures (128 by 128, a few KB) are kept in the same Discord channel; an account holds only the number of that message. A new picture replaces the old one.

Never change `relay/typical.json`, or the order of `relay/refs.txt` and `relay/looks.tsv`: stored levels can only be opened with them. A test guards this.

## Give the mod to others

`npm run package` builds the mod and writes `dist/rayman-legends-level-editor-<version>.zip` with `dinput8.dll` and a read-me. It stops if folder names of this PC or a key from `relay/settings.json` are in the file. Raise the number in `mod/src/version.h` first for every version you hand out. It works with the current Steam version of the game only; with another one the mod says so and stays off. Never add `LevelEditor` to the zip: its `settings.json` holds your account and `pictures.png` the game's art.

It also writes `dist/Rayman-Legends-Maker-Setup.exe`, the installer. That one holds no copy of the mod: it finds the game through Steam or Ubisoft Connect, takes the newest release from GitHub, compares it with the fingerprint GitHub gives and puts `dinput8.dll` into the game. A release needs the tag `v<version>` and both files; as soon as it is public, every mod out there from 1.9.9 on takes it. `node installer/test.mjs` tries it all against a pretend GitHub.
