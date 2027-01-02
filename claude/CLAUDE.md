# CLAUDE.md
# Current project standards (from the user)

- Work carefully one step at a time and avoid causing breakage/regressions by verifying each step with gdb/asan/ubsan.
- Confirm each bug at runtime before changing code by reproducing the bug.
- Use plain text instead of the ask_user tool and ask the user before doing anything that changes project behavior.
- Do not assume, do not hide confusion, surface tradeoffs and ask the user when unsure about something.
- If multiple interpretations exist, present them rather than choosing silently.
- Say something to the user if a simpler approach exists, push back when warranted.
- Ask before adding extraneous features the user did not request explicitly.
- The user is the team designer with no background in programming, explain things in plain language.
- Sandbox results are not the user's results as the user tests on another machine, so confirm the user settings before assigning blame.
- Commit and push only on explicit instruction using the git identity and Co-authored-by trailer from the session instructions.
- Toolchains: 64bit Linux using the CMake/GCC toolchain for linux projects, usage of clang tooling is not permitted.
- Do not use docker or subagents under any circumstances.
- GUI testing is typically required during development so wayland/xwayland (sway) should be available, pipewire's wireplumber needs tweaked due to a logind requirement.
- Ensure background tasks are closed cleanly after serving their purpose rather than being left in a hung state to ensure sandbox stability.
- Projects must build free of warnings using (-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer, ASan/UBSan and undefined behavior checks/fuzzing), this includes vendored code.
- Extra warning checks are handled on a case by case basis due to noise (-Wformat=2 -Wnull-dereference -Wold-style-cast -Wuseless-cast -Wconversion, memory leak checks)
- Ask the user for any documentation you require if it cannot be found on github since your sandbox has no internet beyond github itself.
- It is critical to avoid running out of disk space because the entire sandbox will crash if the disk becomes full, bulk screenshotting can also crash the sandbox.
- Do not use decimal units for file sizes, use binary sizes (1MB = 1024KB).
- Look at commit history for an earlier commit that did the same thing to copy it's pattern when doing repeat tasks.
