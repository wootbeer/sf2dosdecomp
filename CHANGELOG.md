# Changelog

## 0.1.0 - 2026-12-26

First release. "Changed" and "Fixed" are against the original DOS game. All extras are off to begin with.

### Added
- Windows, Linux, Steam Deck and Android versions, with no DOS or DOSBox
- Gamepads for both players, with buttons of your choice, and touch controls on Android
- Full screen, and a menu for the extras (F12, or Back on a gamepad)
- Portable: options, high scores and saved fights are kept next to the program
- Command line options for every extra
- An About page in the menu, with the credits and a link to GitHub
- Online V.S. battles between two PCs by IP address, with rollback and chat
- Fights: six buttons, playing as the four bosses, training, game speed, hit stop, rewind, and five slots for saved fights
- Picture: wide screen, smooth motion, whole pixels, round edges, scanlines and CRT looks, colours, hit flash, shake
- Sound: music and effects volume, effects that do not cut each other off, reverb
- Rumble in gamepads and phones
- Your own music (ogg, mp3, wav) and pictures (png, up to 4 times as large)
- Cheats: never hurt, one hit wins, next opponent, endless credits, same fighters, health keys

### Changed
- MT-32 music is played with a SoundFont, or exactly as on an MT-32 with your own ROMs
- Gamepads play as the players' keys, and not as the PC's joysticks
- Options are also saved when the window is closed, not only on quitting from the menu
- The game's folder is never written to
- With a gamepad connected, the game does not ask for a word to be typed before the first fight
- The original's own command line options (`/help`, `/vesa105`, `/updownmove`) are gone

### Fixed
- The demo could hang if the game was started just after midnight
- With an AdLib, every sixteenth sound effect could change how loud the later ones were

The original's other bugs are kept, so that it plays the same: see [docs/NOTES.md](docs/NOTES.md#bugs-in-the-original).
