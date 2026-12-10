Gameboy Emulator
================

A Game Boy and Game Boy Color emulator written from scratch in C++17 by Aryan Kashem.
Source and browser version: https://github.com/Akashem06/Gameboy_Emulator

Playing
-------
Drag a .gb or .gbc ROM file onto Gameboy.exe (or onto the open window). Dropping
another ROM on the window switches games.

Controls
--------
  Arrow keys        D-pad
  Z / X             A / B
  Enter             Start
  Backspace         Select
  Hold Tab          Fast forward
  M                 Mute
  F1 - F4           Save a state to slot 1 - 4
  Shift + F1 - F4   Load a state from slot 1 - 4
  F9                Undo the last load
  F12               Restart the game

Keys can be changed under Controls in the menu bar. They are kept in
gameboy.ini next to Gameboy.exe.

Saves
-----
Games with battery saves (Pokemon, Zelda, ...) keep <game>.sav next to the
ROM. Save inside the game as usual, the emulator writes the file a few seconds
later and again when you close the window. Keep the .sav named like the ROM
and it loads the next time you open that game. Pokemon Gold, Silver and
Crystal also keep their clock in the .sav, and it keeps counting while the
emulator is closed.

In Pokemon, open the menu with Enter (Start) and pick SAVE. Progress only
reaches the .sav once the game has saved.

Save states
-----------
Closing the window saves the whole game as <game>.state and reopening the
game carries on from that moment, no in-game save needed. Turn this off under
States > Resume on exit. F12 (Game > Restart) starts the game from its title
screen instead.

States > Save state and Load state hold four snapshots per game
(<game>.slot1.state to slot4). Loading one also brings back the game's save
memory from that moment, so the next in-game save replaces newer progress.
F9 undoes a load you didn't mean.
