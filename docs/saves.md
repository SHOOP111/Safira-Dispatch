# Saves and photographs

Safira Dispatch keeps **one local campaign** in `campaign.sav`. Press **F5** to save during a game, including mid-conversation. Look for “Saved your journey in Safira.” To finish a session, press **Esc**, choose **Save & return to title**, then **Quit**. If saving fails, the game stays in the pause menu so you can try again.

**Back up your campaign before starting another story.** If a save exists, selecting **New story** twice confirms replacement. Press **Esc** at the confirmation prompt to cancel.

## Find your files

Open the folder for your operating system. On Windows, paste the folder path into the File Explorer address bar.

| System | Folder containing `campaign.sav` and `album` |
| --- | --- |
| Windows | `%LOCALAPPDATA%\SafiraDispatch` |
| Linux and macOS, if `XDG_DATA_HOME` has a value | `$XDG_DATA_HOME/safira-dispatch` |
| Linux and macOS, otherwise | `$HOME/.local/share/safira-dispatch` |

If Windows has no `LOCALAPPDATA` value, or both `XDG_DATA_HOME` and `HOME` are empty on other systems, the game uses its working directory. The game creates folders as needed.

## Back up, restore or change computers

1. Save and quit. Close all copies of the game before replacing any files. The game reads the campaign at launch and can write it again on exit.
2. Copy `campaign.sav` to a dated backup folder outside the game’s data folder. Copy `album` too if you want your photos.
3. To restore or transfer progress, back up any existing campaign at the destination first. Create the destination folder if needed, then copy your chosen save there under the exact name `campaign.sav`.
4. Launch the game and select **Continue**. Check your journal and current destination before discarding any backups.

Windows, Linux and macOS use the same save format. Use the same game release when moving between computers. This release reads format version 1. There is no built-in cloud sync, backup history or way to merge two campaigns.

## When the game saves

The game autosaves after 30 seconds of active play since the last save attempt. It also saves when you start a story, enter or advance a conversation, use an enabled dispatch board action, reach a job checkpoint, finish or fail a job, discover a landmark or confirm **Return to depot**. Closing the window normally during a campaign also triggers a save attempt.

The save includes your story choices and current line, location, vehicles and damage, upgrades, money, reputation, [dispatch jobs](jobs.md), rally records, discoveries, bookmobile funding and map pin. The clock restores daylight and weather. Job timers pause while the game is closed. Traffic and pedestrians repopulate when you continue.

## Photographs

Press **P** during play, then **Enter** to take a photo. The game writes a 1280 × 720 PNG without the controls or route markers to `album/Safira-<timestamp>.png`. You can copy, rename or remove photos independently. Starting a new story leaves the album intact.

## If something goes wrong

- **Could not save** — Check free disk space and permission to create and replace files in the save folder. Retry with **F5** before quitting. The game writes a temporary file first and replaces the previous save only after the write succeeds.
- **Continue is missing** — Check the folder, filename and user account. Restart after copying a save into place.
- **Save unreadable** — Quit without confirming **New story**. Keep a copy of the unreadable file. Check read permissions and try the game release that created it. The game rejects damaged, incomplete or unsupported saves. If the file still fails to load, restore a known good backup.
