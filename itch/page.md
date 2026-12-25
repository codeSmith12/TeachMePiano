# What to fill in on itch.io

Dashboard, Create new project.

- **Title:** TeachMePiano
- **Short description:** Hear a song, learn each hand, then play it together and get a score. Free for Mac and Windows!
- **Classification:** Tools
- **Kind of project:** Downloadable
- **Release status:** In development
- **Pricing:** $0 or donate. Payout mode: Collected by itch.io
- **Uploads:** `TeachMePiano Windows.zip` (tick Windows) and `TeachMePiano Mac.zip` (tick macOS)
- **Cover image:** `cover.jpg`. **Screenshots:** the six `screenshot-` pictures, in order
- **Tags:** piano, music, education, midi, learning, practice, open-source
- **AI generation disclosure:** Yes, for code and graphics: the app, and the code that draws its icon and cover, were written with the help of an AI (Claude). The piano recordings, and the classical
  scores the songs come from, were made by people (see the credits below).
- **License:** GNU Affero General Public License v3, if itch asks
- **Visibility:** Draft first. Look at the page, download both files from it, then make it public.

# New versions

GitHub builds both versions and uploads them (`.github/workflows/publish.yml`), only when asked: Actions, Publish to itch.io, Run workflow. Pushing a tag such as `v0.2.0` does the same.
Run the tests on the PC first, as GitHub does not. To set up once, on GitHub under Settings, Secrets and variables, Actions:

- **Secrets:** `BUTLER_API_KEY`, a key from https://itch.io/user/settings/api-keys. Never put it in a file or a message.
- **Variables:** `ITCH_PAGE`, the page as `name/project`: `name/teachmepiano` for https://name.itch.io/teachmepiano

The first time adds two new files to the page, `windows` and `mac`. Check their names and platforms, then remove the ones uploaded by hand. Later versions replace these two.

# Theme (Edit theme, on the saved page)

- **Banner:** `banner.jpg`. **Background:** `background.jpg`, not repeated, top centre
- **Colours:** outer background `#040807`, behind the text `#0B1614`, text `#EEFAF6`, links `#3DFFE0`, buttons `#128A70`

The cover, banner and background are drawn by `tests/itch_banner.cpp`, the screenshots and icon by `tests/itch_pictures.cpp`.

# Description

Paste `description.html`, after clicking `<>` in itch's editor.
