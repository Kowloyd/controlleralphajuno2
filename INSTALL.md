# INSTALL.md

| Platform | Copy | To |
|---|---|---|
| macOS | `Alpha Juno Editor.component` | `~/Library/Audio/Plug-Ins/Components/` |
| macOS | `Alpha Juno Editor.vst3` | `~/Library/Audio/Plug-Ins/VST3/` |
| macOS | `Alpha Juno Editor.app` | `/Applications/` |
| Windows | `Alpha Juno Editor.vst3` | `C:\Program Files\Common Files\VST3\` |
| Windows | `Alpha Juno Editor.exe` | anywhere |
| Linux | `Alpha Juno Editor.vst3` | `~/.vst3/` |
| Linux | `Alpha Juno Editor` | anywhere |

Logic Pro: after copying the AU, restart Logic (or run `auval -a`), insert *Alpha Juno Editor* as a
software instrument, open it and choose the MIDI output that goes to the Alpha Juno. Notes of the
track are forwarded to the Alpha Juno. Keep the arpeggiator routing on **Hardware**.

Windows: most MIDI interface drivers allow only one application per port. Close other software
using the Alpha Juno's port, and use one plugin instance per port.

User data: `UserLibrary.json`, `ArpUserPatterns.json` and the `Presets/` folder for extra
`.ajpreset` files are in
* macOS `~/Library/Application Support/AlphaJunoEditor/`
* Windows `%APPDATA%\AlphaJunoEditor\`
* Linux `~/.config/AlphaJunoEditor/`
