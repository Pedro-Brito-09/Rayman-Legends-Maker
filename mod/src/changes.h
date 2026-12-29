// What is new in each version, newest first, for the What's new page. Short plain lines. The package needs an entry for its own version.
#pragma once
#include <vector>
struct Change { const char* version; std::vector<const char*> lines; };
inline const std::vector<Change> CHANGES = {
  {"1.9.12", {"Fixed the leaderboard of one level showing on the page of another"}},
  {"1.9.11", {"Fixed the Ubisoft Connect version, which did not start the mod", "Enemies can now arrive out of the ground, by parachute, by jumping in or from above", "Enemies can now run at the players", "Choose who a Teensy is: plain, baby, jester, princess, prince, queen or king", "Choose what is inside a leaf screw", "Dress it up now works at any depth and on background walls", "Fixed the blue line of roots, waterfalls and lum chains being bigger than the object", "Resizing a root or a waterfall now really changes its size", "The mod now also looks for a new version while the game is open", "Moving platforms, saws, presses and other moving objects now always stay in step, also after a restart or off screen", "Moving objects now follow when you skip in a replay", "Levels no longer stop while the pause menu is open", "Your Discord status now wins over the one of Rayman Control Panel", "The log now says more when the mod does not know a version of the game", "Moving objects can now wait for a trigger and start at different times", "Roots and lum chains can now appear on a trigger", "Choose how fast roots grow, how big a fish shoal is and where the purple lum of a chain is"}},
  {"1.9.10", {"Added support for the Ubisoft Connect version", "Your Discord status now shows the level you play (Settings turns that off)", "You can now retake the picture of a level you shared", "Online levels now start with 3, 2, 1, GO", "Joining and restarting a level now start the same way: standing still, with the clock at 0", "Ghosts no longer look like they had a head start", "This page can now be opened from the online levels", "Triggers, relays and camera zones are now one object each, with settings for what they do", "New: camera shake, music triggers, sound zones, and triggers for the camera, all players or beaten enemies", "Fixed relays that ignored some triggers", "Removed the built-in presets (your own stay)"}},
  {"1.9.9", {"Race or watch several ghosts at once", "New replay watcher: pause, skip, change the speed, follow any ghost", "Ghosts are silent while you race them", "The mod now updates itself (Settings turns that off)", "Added an installer", "Added this page"}},
  {"1.9.8", {"Your ghost is now saved for every leaderboard, not only for the fastest time"}},
  {"1.9.7", {"Added leaderboards for All Teensies and Most lums", "Levels can now have any number of Teensies", "Level pages now show the Teensy count and the lums needed for each cup", "You can now choose if others can remix your level (off by default)", "Hold X to click locked objects", "Level info and leaderboards now use icons", "Restarting a level now restarts the ghost too", "Fixed Teensies from your last run counting as already freed"}},
  {"1.9.5", {"Added handles to move, rotate and scale", "Added a 3D camera", "You can now set the lums for each cup and the number of Teensies", "Mood light now has a background, a middle and a foreground", "Added fog color for objects", "Added a switch for Murphy", "Added music from Back to Origins", "Objects without a picture now show a symbol", "Depth now goes from -1000 to 1000", "The grid can be hidden", "Levels no longer give Lucky Tickets", "Giving up no longer counts as finishing"}},
  {"1.9.4", {"Fixed leaderboards that did not update", "Added a Discord button", "The menu now offers to log in with Discord", "Fixed the sideways check mark"}},
  {"1.9.3", {"Now works together with mods that change the game's .exe"}},
  {"1.9.2", {"Security fixes"}},
  {"1.9.0", {"Added replay ghosts: race your own best run or anyone else's"}},
  {"1.8.0", {"Tested every object again and fixed many of them", "The Tested tab is now called Main"}},
  {"1.7.0", {"Added a Level editor button to the game's pause menu", "Added a pause menu to the editor", "Added difficulties, voted by the players who finish a level", "Online levels are now the first page"}},
  {"1.6.0", {"You can now import levels made with other tools", "Shared levels can now be up to 4 MB"}},
  {"1.5.0", {"Added presets", "Fixed heart and lum bubbles that never showed up"}},
  {"1.4.0", {"Added player profiles", "Fixed adding points with a double click", "Vines and lum chains can now be drawn as curves"}},
  {"1.3.0", {"Many more objects", "Added a color picker", "Object settings are now easier to understand"}},
  {"1.0.0", {"First version"}},
};
