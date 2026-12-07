# Working in this repo

- Keep everything inside this folder. No files, sample data, scripts or builds in `/tmp` or the home folder. Use `scratch/` (git-ignored) for throwaway files, keep it under 40 MB, and empty it when you are done.
- Build into `build/` only (`cmake -S . -B build -G Ninja && cmake --build build`), and run the program from there.
- This machine is offline. Nothing can be installed or downloaded; `LIBRARIES.md` lists what is here.
- There is no real screen. Start anything that opens a window under `xvfb-run -a`.
- Do not read files outside this folder, including saved command output under `~/.local`. If output was cut off, run the command again with less output (`| head`, `| tail`, `| grep`).
