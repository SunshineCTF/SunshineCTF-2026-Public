SunshineCTF 2026 Challenges
-----

![scoreboard](scoreboard.png)

This is the public release of the challenges from [SunshineCTF 2026](https://ctftime.org/event/3399).
Unless otherwise specified, all challenges are released under the MIT license.

### How to build/deploy Reversing and Pwn challenges

Install the `pwnmake` command by following the instructions located at https://github.com/C0deH4cker/PwnableHarness.

* To compile ~~all~~ _most_ binaries: `pwnmake`
* To build and run Docker contianers for all server-based challenges: `pwnmake docker-build`
* To publish all build artifacts that should be distributed to players into the `publish` folder: `pwnmake publish`

Each of these can be sped up by adding an argument like `-j8` to run it with 8
parallel workers.

### Challenge planning and organization

We used a combo of GitHub Projects and homebrew Google spreadsheets this year. Each team used their own method of tracking.

Next year we'll possibly switch back to GitHub Projects.

### GitHub repo structuring

This year, we used the same strategy as 2025 for managing our internal private repos.
Specifically, each challenge was developed in a separate private repo, with this naming
convention: `<Year>-<Category>-<ChallengeName>`. Authors don't need to be skilled with
git, as they have their own repo to do what they want with and no merging to worry about.
Then, each category lead was tasked with integrating each challenge repo into the main
umbrella repo by using `git subrepo`. This ended up working pretty well, though we'd still
like to automate this in the future with a Discord bot for setting up and managing challenge
repos.

SunshineCTF challenges from 2017-present are currently archived on [ctf.hackucf.com](https://ctf.hackucf.com). The in-person challenges still require physical presence though. That and my specific copy of the Hardy Boys mystery novels. :P

See you next year!
