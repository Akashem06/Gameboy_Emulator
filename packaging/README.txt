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

Saves
-----
Games with battery saves (Pokemon, Zelda, ...) keep <game>.sav next to the
ROM. Save inside the game as usual, the emulator writes the file a few seconds
later and again when you close the window. Keep the .sav named like the ROM
and it loads the next time you open that game. Pokemon Gold, Silver and
Crystal also keep their clock in the .sav, and it keeps counting while the
emulator is closed.
