# Porthex Native

Porthex is a Windows 11 desktop widget host. This is the **0.2.0 native application**, not a Rainmeter skin. The [legacy Rainmeter branch](https://github.com/porthex/porthex-native/tree/legacy/rainmeter) retains the previous code. The v1.0.x releases are for that older theme, not this application.

## Build and run

Use Windows 11 x64, a Direct3D 11 GPU, Visual Studio 2022 or newer with **Desktop development with C++** (MSVC and Windows SDK), and 64-bit Python 3.11 or 3.12. Run from the repository root in PowerShell:

```powershell
.\build.cmd
python tests/test.py
.\Porthex.exe
```

The offline checks run the native host in self-test mode. They do not open games, access accounts or switch desktops. Exit an existing Porthex instance before starting another copy or rebuilding its executable. There is no installer or automatic startup change.

## Desktop controls

The status bar docks on the primary display. The four Corpo widgets need a secondary display with at least 900 × 950 pixels of usable space. On one monitor only the bar is shown. `assets/Corpo.png` is an optional wallpaper, not applied automatically.

- Click the date to expand the month. Click the locked emblem to hide or show the cards.
- Click **Refresh** on AI Accounts, or click a usage bar to switch between remaining and used quota.
- Click a game to launch it. Swipe, scroll or use **Prev** and **Next** to change pages when there are more than 11 entries.
- Right-click a widget, choose **Unlock widget**, drag its header (or the emblem), then choose **Lock widget**. The top bar stays docked. Positions and locks persist per user in `HKCU\Software\Porthex\Corpo\Layout`.
- Use **Exit Porthex** in the right-click menu to release the desktop work area.

## Local configuration

**Game Vault.** A clean checkout uses `games.example.tsv` with three Steam shortcuts. Copy it to `games.tsv` to customize it. Each UTF-8 line has four tab-separated fields: label, PNG under `assets/icons/` (e.g. `icons/pubg.png`), target, and arguments. Preserve the final tab for an empty argument field. Use numeric `steam://rungameid/` targets or a trusted shortcut under `assets/links/` (e.g. `links/My Game.lnk`). A local file overrides the example and must contain at least one valid entry. Local manifests, shortcuts and additional icons are ignored by Git.

**Background providers.** Porthex looks for `%LOCALAPPDATA%\hermes\hermes-agent\venv\Scripts\python.exe` by default. To use another trusted interpreter, set `$env:PORTHEX_PYTHON = (Get-Command python.exe).Source` before launching. The UI runs independently of the providers. Virtual desktop switching uses Python and the bundled VirtualDesktopAccessor DLL; compatibility depends on the Windows build.

**Accounts and calendar.** The account provider expects an existing local Hermes installation and its configured Codex accounts. Google Calendar requires `google-api-python-client`, `google-auth` and an already-authorized `google_widget_token.json` in `%LOCALAPPDATA%\Porthex\Corpo`. This build does not provide Google sign-in. These integrations can make network requests when refreshed. Keep all credentials and runtime snapshots outside the checkout.

## Source

`Porthex.cpp` and `Host.h` manage Win32 windows, input and layout. `Draw.h` uses Direct3D 11, Direct2D, DirectWrite and DirectComposition. `Providers.h` limits concurrent Python jobs and enforces timeouts. The optional desktop tests in `tests/live.py` use pywin32 and psutil; run `python tests/live.py cursor locks` only on an idle, unobstructed desktop with the widgets locked and Game Vault on its first page.

See [LICENSE](LICENSE) and [third-party notices](THIRD_PARTY_NOTICES.md).
