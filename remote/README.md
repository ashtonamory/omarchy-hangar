# Hangar Remote

Hangar on a phone. Pick a project from your computer and drive its agent
session from the phone: the screen is the one on the computer, live, and the
phone gives you the keys an agent asks for and a box to dictate into.

Built for an iPhone 5s running Omarchy through Orchard (4-inch screen, no
on-screen keyboard; dictation is Superwhisper on the side switch). It should
run on any aarch64 Linux phone with Qt 6, ssh and foot.

## How it works

Everything goes through `ssh <you>@<computer> hangar-session …`, on one shared
connection (ssh ControlMaster):

- `list` gives the projects, as the desk's panel sees them.
- `start` runs your default agent (`omarchy agent`) in tmux in the project,
  unless it already runs there. That's the project's **shared session**: Shift+Enter
  in the desk's panel joins the same one.
- While a session is open, the app reads its screen (`screen`) about once a
  second and sizes the tmux window to fit the phone (`size`). The keys
  (`keys`) and your message (`type`) are sent with tmux send-keys.
- The computer only accepts project folders Hangar lists, and only the keys
  on the pad.

When the agent quits, the session ends. The next tap starts a new one.

## Keys

| Key | Sends |
| --- | --- |
| Esc, ⇥, ⇤ | Escape, Tab, Shift+Tab (Claude Code's mode switch) |
| ↑ ↓ ← → | arrows (↑ ↓ repeat while held) |
| ⏎ | Enter |
| 1 2 3 | answer a numbered question |
| ^C | Control+C |
| Send | types the message, then Enter. Empty, it is Enter alone |
| Mic | `omarchy dictation toggle`, into the message box |

The ⋯ menu makes the text larger or smaller (the window on the computer
follows), opens the session in a terminal on the phone, or ends it.

## Build

```sh
cmake -S . -B build && cmake --build build && build/remote_tests   # on the computer
bin/build-phone                                                     # for the phone
```

The phone has no compiler, so `bin/build-phone` builds in an Arch Linux ARM
container under qemu. Its Qt must match the phone's (6.12 on Orchard's
Omarchy). Set `HANGAR_REMOTE_IMAGE` to the image to use.

The tests run the real `hangar-session` through a stand-in for ssh, on a
private tmux server, with `cat` standing in for the agent.

## Put it on the phone

From the computer, with the phone on USB:

```sh
orchard push --user tablet build-aarch64/hangar-remote /home/tablet/.local/bin/hangar-remote
orchard exec --user tablet -- chmod +x /home/tablet/.local/bin/hangar-remote
orchard push --user tablet share/hangar-remote.svg /home/tablet/.local/share/icons/hicolor/scalable/apps/hangar-remote.svg
orchard push --user tablet share/hangar-remote.desktop /home/tablet/.local/share/applications/hangar-remote.desktop
orchard push --user tablet bin/setup-phone /home/tablet/hangar-setup.sh
```

(On the 5s the launcher needs the full path in `Exec=`:
`/home/tablet/.local/bin/hangar-remote`.)

Then on the phone, once (`orchard shell --user tablet`):

```sh
bash ~/hangar-setup.sh <you>@<computer>
```

It installs openssh and Tailscale, signs the phone in to Tailscale, makes the
phone's ssh key, and writes `~/.config/hangar-remote/config.json`. Add the key
it prints to `~/.ssh/authorized_keys` on the computer. The computer needs
sshd, tmux and the Hangar plugin.

## Settings

`~/.config/hangar-remote/config.json`:

```json
{
  "host": "ashton@omarchy",
  "command": ".config/omarchy/plugins/ashton.hangar/hangar-session"
}
```

`command` is where `hangar-session` is on the computer, from your home folder.
Leave it out for the plugin's usual place.
