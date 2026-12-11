**QLocate**

A fast, native **Qt6 / C++** graphical front-end for 
[plocate](https://plocate.sesse.net/) on Linux, designed with tight **KDE
Frameworks 6 (KIO)** and **systemd** integration.

![Screenshot](20261211-040319.png)

**Features**

- **Fast Asynchronous Search:** Streams results from `plocate` in batches
  without freezing the UI, supporting case-sensitivity, basename-only matching,
  and instant search cancellation.
- **Multi-Level Filtering:**
  - Secondary path filter (`grep`\-style, with inversion support) before results
    populate the table.
  - Live table filtering by file name and/or path.
  - Result type filter (`All`, `Files only`, `Directories only`).
  - File size filter (`>=` or `<=` in KB, MB, GB).
- **Search History Management:** Persistent search and filter histories with
  quick save buttons and a dedicated history editor dialog.
- **KDE / KIO & Desktop Integration:**
  - Native context menu with *"Open With..."* actions (`KFileItemActions`), file
    properties dialog (`KPropertiesDialog`), and *"Open terminal in path"* (`
    KTerminalLauncherJob` with fallbacks for common terminal emulators).
  - Direct *"Open in File Manager"* support via `org.freedesktop.FileManager1`
    D-Bus (with Dolphin `\--select` and `xdg-open` fallbacks).
  - Drag-and-drop support directly from the results table to external
    applications.
  - Move to Trash or permanently delete single/multiple selected items.
- **Export & Clipboard:** Copy file names, paths, file URLs, or formatted tables
  to the clipboard, or export results to CSV.
- **Live Database Status Monitoring:** Connects to `systemd` over the system
  D-Bus to display an indeterminate progress bar while `plocate-updatedb.service`
  is running and shows the last indexing timestamp in the status bar (surviving
  reboots via `plocate-updatedb.timer`).

- - -
**Requirements**

**Runtime**

- `plocate` (with `plocate-updatedb.service` and `plocate-updatedb.timer`
  systemd units)
- `systemd` and D-Bus (`org.freedesktop.systemd1`)
- Polkit (for passwordless or GUI-authenticated database updates)

**Build Dependencies**

- C++ compiler with C++17 (or newer) support
- **CMake** (>= 3.19)
- **Qt 6** (`Core`, `Gui`, `Widgets`, `DBus`)
- **KDE Frameworks 6** (`KF6KIO` / `KF6::KIOWidgets`)

**Installing dependencies on openSUSE Tumbleweed**

**bash**

```
sudo zypper install cmake gcc-c++ plocate qt6-base-devel kf6-kio-devel

```
Usa il codice con cautela.

- - -
**Building from Source**

**bash**

```
git clone https://github.com/MarioUnoDueTreQuattro/QLocate.git

cd QLocate

cmake -B build -DCMAKE_BUILD_TYPE=Release

cmake --build build -j$(nproc)

```
Usa il codice con cautela.

Run the application:

**bash**

```
./build/QLocate

```
Usa il codice con cautela.

- - -
**Database Update & Polkit Configuration (Optional)**

QLocate triggers database updates by starting `plocate-updatedb.service` via `
systemctl`. To allow your user to update the `plocate` database from the GUI
without being prompted for a password every time, create a Polkit rule (e.g., `
/etc/polkit-1/rules.d/50-plocate-updatedb.rules`):

**javascript**

```
polkit.addRule(function(action, subject) {

    if (action.id == "org.freedesktop.systemd1.manage-units" &&

        action.lookup("unit") == "plocate-updatedb.service" &&

        action.lookup("verb") == "start" &&

        subject.user == "YOUR_USERNAME" &&

        subject.local &&

        subject.active) {

        return polkit.Result.YES;

    }

});

```
Usa il codice con cautela.

To enable automatic periodic indexing in the background:

**bash**

```
sudo systemctl enable --now plocate-updatedb.timer

```
Usa il codice con cautela.

- - -
**License**

This project is licensed under the GNU General Public License v3.0 (or later) —
see the `LICENSE` file for details.

