# NoteGit

NoteGit is a desktop journal for notes and text files. Each page is an ordinary file in a folder. When you record a version, that wording stays, so you can open a page later and read what you thought from the beginning.

## Write

Create a vault, then start today's journal, a note, or a plain text file. The words are saved to disk as you type. **Record version** (Ctrl+S) is the moment that enters history. Give that version a line you will recognize later.

Journal pages are named by day (`journal/2026/2026-12-07.md`). Notes and text files live under `notes/`. You can also open an existing folder of `.md` and `.txt` files and start history there.

## Look back

The history column lists every recorded version of the open page, newest at the top. A taller band means that version changed more words. Select one to read it, or switch to **Changes** to see what moved since the version before it.

**From the beginning** reads the same page oldest first: the first wording, then each later version, including a working copy you have not recorded yet.

History is git, in the vault folder. NoteGit records only the page you are working on.

## Build

This project builds with Qt 6 and a C++20 compiler. On this machine, with Qt 6.10.1 and MinGW:

```powershell
.\build.ps1
```

That writes `build\notegit.exe`. `build\notegit-core-test.exe` checks the vault. `build\notegit-ui-smoke.exe` opens the window, records two versions of a note, and opens From the beginning.
