# Limitations

- **Saves.** A save written with `utf8_scripts` holds these names in UTF-8, which a game without
  Mei shows as Latin-1 letters. Files are not touched, so the game's checksum stays.
- **Save names and EU4DLL.** With `utf8_save_names` a save's file name is UTF-8, as EU4DLL
  writes it, so EU4DLL's saves keep their names in Mei. Saves made with Mei show garbled names
  in a game with EU4DLL; the only way back is the old saves.
- **Multiplayer groups switch together.** Every player of a group needs Mei, or the others see
  the names garbled.
- **Multiplayer: not tested.** No multiplayer session was run. Every player needs the same mods
  anyway, and a player without Mei sees such names wrongly. Whether names can feed the game's
  checks for desynchronised games is not checked.
- **Ironman.** Mei stays on in ironman (`affects_gameplay = false`). In the tests, only the text
  of names changed between two games with the same seed.
- **Fonts.** A character that no font has shows as `?`. The original's atlases, drawn from the
  system's fonts while the game runs, are not ported.
- **IME.** The composition display is not ported, and typing with a real IME is not tested: the
  tests sent finished text to the window.
- **Not tested:** a Japanese translation mod (there is none for 1.37 on the Workshop, though the
  probe text in Japanese drew right), a text field of several rows, selecting with a mouse drag,
  and long play.
- **Not ported:** name order, which changes generated characters, would be a separate plugin.
