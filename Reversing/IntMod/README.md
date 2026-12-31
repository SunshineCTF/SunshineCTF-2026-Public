# SunshineCTF 2026 Single Challenge Template

## Building IntMod

Clone the repo, go into the src/ directory, and run:

```bash
make clean
make release
```

This will make a stripped binary.

## Player attachment

Distribute [`attachments/intmod`](attachments/intmod) to players. It is a
stripped Linux x86-64 executable and requires glibc 2.34 or newer.

## Theme: Retro Future (think Jetsons)!

> [!TIP]
> If at any point while trying to upload your challenge you need help, please send a message to the [#challenge-team](https://discord.com/channels/554296798106353689/630191035695366145) channel in Discord and tag your challenge lead!
## Required Files
| File name         | Description
|-------------------|-------------
| `description.md`  | Markdown formatted description as should be displayed to players on the challenge description page.
| `README.md`       | Detailed information contianing steps to build and deploy this challenge as well as how to maintain it. This will not be given to players.
| `writeup.md`      | The intended solution, in the form of a write-up. This will not be given to players.
| `flag.txt`        | The challenge's flag in the format `sun{flag_goes_here}`. If the flag is of a format different than this, please mention this explicitly in your `README.md` file.
## Recommended Files
| File name            | Description
|----------------------|-------------
| `solve.sh/.py`       | Bash or sh or python3 script that triggers an autosolver (either local for non-web challenges or one which pokes the server for pwn/web/scripting challenges). [Example 1](https://github.com/SunshineCTF/SunshineCTF-2024-Public/blob/main/Reversing/dungeon-keymaster/solve.sh), [Example 2](https://github.com/SunshineCTF/SunshineCTF-2024-Public/tree/main/Web/Puzzling/solution)
| `Dockerfile`         | *(if using pwnable harness ignore)* File to run the challenge in a container (does not have to be at the root of the repo, only do it at the root if you only have one challenge or one system to start up inside the directory). [Example](https://github.com/SunshineCTF/SunshineCTF-2024-Public/blob/main/Web/botnet_1/src/Dockerfile)
| `docker-compose.yml` | *(if using pwnable harness ignore)* If you have a Dockerfile, please also include a docker-compose (even if only doing one challenge). Makes it way easier on us to maintain the challenges. [Example](https://github.com/SunshineCTF/SunshineCTF-2024-Public/blob/main/Web/botnet_1/docker-compose.yml)

## Large Files
> [!CAUTION]
> Do not enable LFS on your repository.

Any build products that should be downloadable by players should be mentioned explicitly in your `README.md` file. If a challenge has static files that should be downloadable from the challenge description, create a subdirectory `attachments` and place the files there. If the files are larger than 1MB, however, upload them to Google Drive and place a text file in the `attachments` directory with the name of the file plus `.link` appended. For example, if a challenge has files `small.txt` and `large.mp4`:

```
MyChallenge/
|- description.md
|- README.md
|- flag.txt
\- attachments/
  \- small.txt
  \- large.mp4.link (contents: https://drive.google.com/link_to_large.mp4)
```

An example challenge is available in SunshineCTF 2021's [`AudioCrypto`](https://github.com/SunshineCTF/SunshineCTF-2021-Public/tree/master/Crypto/AudioCrypto) challenge.

## Submitting a Challenge

When adding a new challenge, please follow these steps:

> [!NOTE]
> In this example, the challenge's name is `Bank Robbery`.

1. On GitHub's website, create a fork of the template, following [these instructions](https://docs.github.com/en/repositories/creating-and-managing-repositories/creating-a-repository-from-a-template#creating-a-repository-from-a-template).
   * Warning: set the Owner dropdown menu to **SunshineCTF**.
   * Name the repo to start with the intended merge year (ie, 2037-Bank-Robbery).
2. Clone your fork of the repo locally: `git clone git@github.com:SunshineCTF/2037-Bank-Robbery.git && cd 2037-Bank-Robbery`)
3. Create your source files
4. Stage your challenge files to be committed and verify that the changes look good (`git add index.html Dockerfile static/bank_robber_page.html && git status`).
5. Commit your changes (`git commit -m 'Added Bank Robbery server components'`)
6. Push the changes up to your main branch (`git push`)
7. Invite [this year's team](https://github.com/orgs/SunshineCTF/teams/sunshinectf-2025) to admin your repository following [these instructions](https://docs.github.com/en/repositories/managing-your-repositorys-settings-and-features/managing-repository-settings/managing-teams-and-people-with-access-to-your-repository#inviting-a-team-or-person)
8. When leads are satisfied, they'll submodule it into the primary repository.

> [!IMPORTANT]
> One repository per flag. 
>
> If you have submitted one challenge and want to work on another, be sure to create a new repository from the template. If you need to re-use code from another challenge, you can either submodule it or copy-paste it.

## Updating your repository with changes to this template
If you want to pull in more recent changes from this template repository, do:
1. Enable git rerere to avoid excessive change conflicts (`git config rerere.enabled true`)
2. Add the upstream repo as another remote reference in your local git repo (`git remote add upstream git@github.com:SunshineCTF/Single-Challenge-Template.git`)
3. Fetch the latest state of the upstream repo (`git fetch upstream`)
4. Bring in the new commits from the upstream repo (`git rebase upstream/main`)
