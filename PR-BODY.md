<!-- claude-projects-attribution: {"github_login":"MJLHThomassenHadrian"} -->
_Requested by **Maarten Thomassen** · [project thread](https://claude.ai/code/project/chan_01ScLf4PmJuH1jUeVJXui9z3?thread=cmsg_01ScLf4PmJuH1jUeVJXui9z31UaLZgcsLRjBPao7Ts9TYX)_

Adds Brother's Innov-is I to Aveneer EV1 line, and the Stellaire series, to the **Machine** list and the README table. All of them open folders inside folders, so their owners no longer have to pick "Other, or not sure" and get warnings about designs the machine can find.

| New entry | Source for the folder rule |
| --- | --- |
| Innov-is I, Ie, NV6700D, XV8500D | Brother's manuals describe subfolders |
| Luminaire XP1, XP2, XP3 | The XP1 and XP2 manuals describe subfolders; the XP3 manual shows a folder path and a "previous folder" key |
| Stellaire XJ1, XJ2, XE1, XE2 | The manuals only mention folders; an owner confirmed folders inside folders inside folders on a Stellaire |
| Aveneer EV1 | The manual only mentions folders; deeper folders are assumed, because it is a more advanced model than the Stellaire |

The README links the manual pages. Existing ids and entries are unchanged, and there is no firmware or API change.

<img src="https://raw.githubusercontent.com/MJLHThomassen/embroidery-connect/innovis-machines-screenshots/machine-list.png" width="420" alt="The Machine dialog with the list opened out, showing the four new Brother entries">

## Testing

- Opened the page against a mock of the API in Chromium, in light and dark theme and at phone width. Each new entry saves, shows its rule and gives no warning for a design two folders deep.
- Not tested: no firmware was built and nothing was flashed for this change. The EV1 rule has not been checked on a machine.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

https://claude.ai/code/session_012kQqZGfv7HnnUCkQsmLUMv
