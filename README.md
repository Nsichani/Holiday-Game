# ENEB 454 — Zombie Game

Team project for ENEB 454 on the DE10-Nano board.

## Current status
The repository structure and documentation are set up. **The actual final game code, build files, and artwork have not yet been uploaded, so this is not yet a playable build.**

## Folder structure
```text
ENEB454/
├── README.md             Project overview
├── .gitignore            Ignore generated files
├── src/                  C source code
├── include/              Custom headers (if needed)
├── assets/               Final artwork and audio
├── docs/                 Controls and hardware notes
└── releases/             Release/submission notes
```

## Adding the working game
1. Copy the final, tested `.c` files from the project's `final` folder to `src/`.
2. Copy any required headers to `include/` while preserving working include paths.
3. Add the assets the code actually uses to `assets/`. Leave out unused sprite experiments.
4. Add the verified Makefile and adjust file paths only as needed.
5. Test compiling and running on the DE10-Nano before calling the repository complete.
6. Document verified controls and hardware setup in `docs/CONTROLS.md`.

## Collaborating
- Keep `main` for known-working code.
- Use separate branches and pull requests for changes.
- Include a short description and testing notes with each change.
- Do not commit compiled files, temporary output, or private credentials.

## Next step
Upload the final game's folder or ZIP to this conversation so the exact working files can be added without guessing.
