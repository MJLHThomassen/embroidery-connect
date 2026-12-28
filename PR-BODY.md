<!-- claude-projects-attribution: {"github_login":"MJLHThomassenHadrian"} -->
_Requested by **Maarten Thomassen** · [project thread](https://claude.ai/code/project/chan_01ScLf4PmJuH1jUeVJXui9z3?thread=cmsg_01ScLf4PmJuH1jUeVJXui9z3YRGvHgn5dtMLDRq9nvruMc)_

Closes #ISSUE_NUMBER

Folders can now be renamed from the web page, and deleted together with the designs in them. Until now a folder could only be deleted once it was empty.

| Folder list | Rename | Phone, dark theme |
| --- | --- | --- |
| <img src="https://raw.githubusercontent.com/MJLHThomassen/embroidery-connect/manage-folders-screenshots/list.png" width="380" alt="The design list with a pencil and a trash button on every folder row"> | <img src="https://raw.githubusercontent.com/MJLHThomassen/embroidery-connect/manage-folders-screenshots/rename.png" width="300" alt="The Rename folder dialog with the name Flowers selected"> | <img src="https://raw.githubusercontent.com/MJLHThomassen/embroidery-connect/manage-folders-screenshots/phone.png" width="200" alt="The design list on a phone, with the design count under each folder name"> |

## What changed

- **Rename:** a pencil on every folder row opens a **Rename folder** dialog. It uses the existing `POST /api/move`, so the incoming folder follows the new name.
- **Delete:** the trash button is now on every folder row. For a folder with designs the page says how many there are and asks first. A completely empty folder still goes without a question.
- **API:** `DELETE /api/folder` takes an optional `files=<n>`, which deletes the folder with everything in it, but only if it holds exactly `n` files. Any other number, or something in there that can't be read, answers 409 and deletes nothing. Without `files` the route behaves as before. The README's API table is updated.
- **Phones:** the design count now sits under the folder's name, because two buttons left no room for the name beside it.

Hidden files (names starting with a dot, such as macOS leaves behind) aren't in the count, because `/api/files` doesn't list them either. They are deleted along with the folder. If a file can't be deleted halfway through, for example a read-only one, the device stops and answers 500; what was deleted before that is gone.

## Testing

- **Hardware:** flashed on a LilyGO T-Dongle-S3 and tried by its owner. That build also contained the screen changes from #22. No embroidery machine was involved.
- **Builds:** `s3_zero`, `t_dongle_s3` and `generic_headless`, without warnings. App sizes are 0x1029e0, 0x11a900 and 0xfbf80, against the 0x180000 partition.
- **Delete code:** run on a PC against ESP-IDF 5.4.2's FatFs on a RAM disk: 302 files in nested folders with hidden files (all space came back, files outside the folder untouched), folders nested too deep, a path that is too long, and a read-only file.
- **Web page:** in Chromium against a mock of the API: renaming, name clashes, invalid names, deleting full and empty folders, cancelling, deleting during a search, and a design added after the list was loaded. I looked at the desktop layout in the light theme and the phone layout in the dark theme.
- **Not tested:** an S3-Zero or headless board, a TF card, and a power cut during a delete.

The picture in the README's Folders section still shows the old rows.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

https://claude.ai/code/session_012kQqZDyzxeiSkdYobNh6tA
