# rumo

![rumo](docs/screenshot.png)

What's left to do in each of your projects, for [Omarchy](https://omarchy.org). Every
git repository in `~/Work` keeps its pending work in its own `TODO.md`, committed with
the code, and rumo shows them side by side with git and GitHub Actions. A **compass in
the bar** shows a green dot when nothing is open anywhere and a yellow one while some
project still has work left.

[Português](README.pt-BR.md)

- **One file per project**: plain Markdown checklists (`- [ ]`) under `##` headings. rumo
  only ever touches checkbox lines; notes, code blocks, and links stay as written.
- **Git at a glance**: branch, commits to push or pull, uncommitted changes, last commit.
- **CI**: the latest GitHub Actions run of each project, through `gh`. The **Track CI**
  switch turns it off, and then rumo never calls GitHub.
- **Claude Code**: `C` opens a terminal in the project with Claude working on the
  selected item. `rumo skill install` teaches Claude Code to keep `TODO.md` up to date.
- **Live**: edits from an editor or an agent show up at once; undo refuses to overwrite them.
- Follows the Omarchy accent, window rounding, and language (English and Portuguese).

## Shortcuts

| Key | Action |
|---|---|
| `↑` `↓` / `J` `K` | Move between items |
| `Tab` / `1`–`9` | Switch project |
| `Space` | Mark done or open |
| `N` | New item (in the section picked beside the field) |
| `Enter` / `E` | Rename the item |
| `Del` / `X` | Remove the item (asks first) |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / redo |
| `C` | Claude Code on the selected item |
| `Shift+C` | Claude Code on the whole project |
| `T` | Open `TODO.md` in the editor |
| `F` | Terminal in the project |
| `G` / `I` | GitHub / the latest CI run |
| `Shift+I` | Turn CI tracking on or off |
| `H` | Hide or show done items |
| `R` | Refresh git and CI |
| `?` | All shortcuts |
| `Q` | Quit |

## Commands

For agents and scripts; each exits 0 or 1 with the reason on stderr.

```sh
rumo list [--json] [--ci]               # every project: open items, git, CI
rumo show <project> [--all] [--json]    # a project's checklist, numbered
rumo add <project> "text" [--section "name"]
rumo done|reopen|remove <project> <number|text>
rumo init [project...]                  # create TODO.md where it is missing
rumo watch                              # a JSON line on every change (the bar uses it)
rumo skill install                      # ~/.claude/skills/rumo/SKILL.md
rumo install-bar [--force] / uninstall-bar
```

`<project>` is a folder name under the root (`~/Work`, or `$RUMO_ROOT`, or `--root`), or
a path: `rumo show .` inside a repository.

## Build and install

```sh
bin/build      # build/rumo
bin/test       # Qt Test, offscreen
bin/install    # makepkg -fsi: the binary, launcher entry, icon, and bar widget
```

Needs `qt6-base`, `qt6-declarative`, `qt6-wayland`, and `git`; `github-cli` for CI.

## License

GPL-3.0-or-later. Third-party parts are listed in [NOTICE.md](NOTICE.md).
