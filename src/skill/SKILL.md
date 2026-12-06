---
name: rumo
description: Keep each project's TODO.md up to date with the rumo command, so the owner's rumo app and Omarchy bar compass show what is left to do. Use when starting work in a git project under ~/Work, when finishing or abandoning a task, when the user asks what is pending, what to do next, or where a project stands, or mentions rumo, TODO.md, pendências, encaminhamentos, or próximos passos.
---

# rumo: what's left to do, per project

Every git repository directly under `~/Work` keeps its pending work in its
own `TODO.md`, committed with the code. The rumo window, the compass in the
Omarchy bar (green: nothing open, amber: something open), and these commands
all read that one file. There is no other database.

## The file

```markdown
# Por fazer

## Section name

- [ ] An open item, one line, imperative ("Publicar a v0.3 no AUR")
  - [ ] A sub-item, indented two spaces
  Notes, commands, and links may follow an item, indented under it.
- [x] A finished item
```

Only `- [ ]` / `- [x]` lines are items; headings (`##`) group them. Leave
every other line alone: notes, code blocks, and links belong to the owner.
Write items in the language the file is already in (Portuguese for this
owner).

## Commands

```sh
rumo list --json                 # every project: open/done counts, git state
rumo list --json --ci            # ... plus the latest GitHub Actions run
rumo show . --json               # the project you are in, items numbered
rumo show <project> --all        # including finished items
rumo add . "Texto do item" [--section "Nome da seção"]
rumo done . <number|text>        # mark done (by number from `show`, or a unique fragment)
rumo reopen . <number|text>
rumo remove . <number|text>
rumo init [project]              # create TODO.md where it is missing
```

`.` means the repository you are in; a bare name is a folder under `~/Work`.
Every command exits 0 or 1, with the reason on stderr. Editing `TODO.md`
directly is just as good; rumo picks up the change at once.

## How to keep it

- **Starting work in a project:** run `rumo show . --json` and tell the owner
  what is open before diving in, unless they gave a specific task.
- **Finishing something listed:** `rumo done . <n>` as part of finishing,
  before the final message, not as a separate step to ask about.
- **Leaving something unfinished** (blocked, waiting on the owner, needs a
  decision, follow-up found along the way): add it as an item, specific
  enough that someone else could pick it up, with the blocker in the text.
- **Commit `TODO.md` with the change it belongs to** when you are committing
  anyway. Don't make commits only for TODO.md unless asked.
- Don't pad the list with vague items ("melhorar código") or duplicate what
  is already there; rename or extend the existing item instead.
