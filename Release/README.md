# Share Vigil

Run these commands from the project folder in PowerShell.

## Send the game to someone

```powershell
.\Release\Installer.ps1            # Makes Saved\Installer\Vigil-V18-Setup.exe
.\Release\Installer.ps1 -Publish   # Also puts it on the repository's Releases page
```

The installer always uses the tested game in `Playtest/Windows`, so run it after `Tools/Promote.ps1` installs a new version. It checks every file first and takes about three minutes.

Players need 64-bit Windows 10 or 11 and a DirectX 12 graphics card. They do not need an administrator, Unreal or any other download. A newer installer updates the older copy, and removing the game leaves saves alone. It is not signed with a paid certificate, so Windows may show a warning until the player chooses **More info**, then **Run anyway**. [Notes.md](Notes.md) is the text players see on the Releases page.

The repository is private, so only people invited to it can open its Releases page, and they can also see all the source. To share just the game, send the installer file through a service such as Google Drive.

Do not zip `Playtest/Windows` instead. `Vigil.exe` in that folder stops with an error on a PC without the Visual C++ runtime.

## Save to GitHub

```powershell
.\Release\Save.ps1 -Preview
.\Release\Save.ps1 -Message 'V20: weapon refits and a walkable hub' -Tag v20
```

The repository is [maulmota/constantinople-vigil](https://github.com/maulmota/constantinople-vigil). Save once for each version that lands, then publish its installer. The tag must match the version, because each release is attached to its source.

- **What is left out.** Builds, caches and everything in `Saved`, including unfinished work in `Saved/Next`. `Tools/Actors/Import` and `Tools/Actors/Decoded` are also left out, because the asset tools make them.
- **Space.** Models, textures and sound go to Git LFS. GitHub includes 10 GiB and the first save used 2. When it runs out, saving stops until you add a payment method or remove old files.
- **Where the Git data is.** `E:\Vigil-Repository\Unreal.git`. Do not run `git init` in this folder. It can make `git apply` skip patches in `Saved/Next` without an error.
- **Keep it private.** `Tools/Motion/Sources` holds animation from Epic's own mannequin, under the Unreal licence. It must not go in a public repository.

## On another PC

Install a current [Git for Windows](https://git-scm.com/download/win), then run `git clone https://github.com/maulmota/constantinople-vigil.git`. Unreal Engine 5.9 and the Visual Studio tools in the main [README](../README.md) build the game. Remaking models or comparing moves with the first edition also needs the neighbouring `Threejs` folder.
