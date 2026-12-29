# Master Design Plan

## Project Description

## How it fits together

## Resume here

- No task is in progress. Ask the user which item to take next.
- Ready to use binaries of GCC 16 Lite, GDB and Retro68 are available on the MonkDevKit repo, only pull down what you need for a given project.

## Milestones

## Testing

## Open Items (Bugs/Decisions go here)

## How to work on it

- GUI testing is typically required during development so xorg and wayland (sway) should be available, pipewire is the preferred sound system.
- Ensure background tasks are closed cleanly after serving their purpose rather than being left in a hung state to ensure sandbox stability.
- Projects must build free of warnings using (-Wall -Wextra -Wshadow -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer, ASan/UBSan and undefined behavior checks/fuzzing), this includes vendored code.
- Extra warning checks are handled on a case by case basis due to noise (-Wformat=2 -Wnull-dereference -Wold-style-cast -Wuseless-cast -Wconversion, memory leak checks)
- Projects should be built with -00 at first and then ultimately -02 since it reveals more warnings, we also release using -02.
- Projects should be built using the latest versions of it's dependencies, inform the user if the project has become outdated so appropriate fixes can be made.
- Care should be taken to not overload the sandbox, large amounts of bulk commands can crash the sandbox.
