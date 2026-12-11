# Contributing

1. **Run the host tests first:** `make -C tests` (Ubuntu or WSL). They need no board, and
   they replay every level's solution.
2. **Keep the game core hardware-free.** Game rules, physics, menus, sound, save data and
   drawing go in `components/courier_core/` (pure C11, no `esp_` or FreeRTOS headers), with
   a test in `tests/`. Write the test first. Only pins, SPI, LEDC and NVS belong in `main/`.
3. **Build without warnings:** `idf.py build` must not print any `warning:` lines.
4. **Changing a level?** Run `python3 tools/levelc.py levels components/courier_core/assets/levels_gen.c`,
   then update or re-record its solution in `levels/solutions/` until `make -C tests` shows
   the stars you expect. See [LEVELS.md](LEVELS.md).
5. **Changing art?** Edit `sprites/*.txt` and run `tools/spritec.py` (CI checks the generated
   files are fresh). If a frame changes on purpose, look at the PNGs from
   `host/courier --png-at`, then run `tests/bin/test_render --update-golden`.
6. **Keep the art and levels original.** No sprites, names, music or levels copied from
   other games.
7. **If you change a pin, a control, a menu or a setting, update `README.md`** and the
   hardware guide in the same pull request.
8. **Never trust stored data:** anything read from NVS goes through `save_decode`, which
   checks the magic number, version and CRC.
9. Commit messages: `feat: ...`, `fix: ...`, `docs: ...`, `test: ...`, `ci: ...`.
