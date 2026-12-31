# App Factory

![with apologies to René Magritte](nofork.jpeg)

*This is not a fork, except in the most superficial sense. It is a placeholder for a RenkuOS build (see Releases), made with the full knowledge and permission of the author. If you wish to contribute, please take your PRs upstream to https://github.com/ojdorson/appfactory*

Turns a web site into an app of its own on Haiku: its own name, icon, Deskbar
entry, logins and settings. Each one is a site-specific browser (SSB). Links that open a new window on another site are
handed to your browser, or to the app for that site if you have made one. Sign-in and payment pages that lead back to the app stay in
it; "In-app sites" adds sign-in providers and other sites by hand. Links on the same site open in a new window or a new tab,
as you choose.

![App Factory's main window](docs/screenshots/main-window.png)

"Use add-ons" gives an app the ones you tick from your Firefox, or one from its page on
addons.mozilla.org. They are installed the next time the app starts.

"Use existing Firefox login" copies the saved passwords and cookies for that site, and
for its in-app sites, from your Firefox profile.

"Show in Deskbar tray" adds a menu of your apps to the Deskbar, and
"Launcher shortcut" sets keys that open a keyboard launcher. "Group apps in a Deskbar
folder" keeps your apps in a submenu of their own.

Needs Firefox, which the apps run from where it is installed; each one adds
under a megabyte plus its own logins and history. MIT licensed.

See the [user guide](docs/user-guide.md).

Download the .hpkg from [Releases](https://github.com/ojdorson/appfactory/releases) and double-click it to
install.

To build from source, on Haiku:

    make

`packaging/make-package.sh` builds the package. The user guide is a web page made from
`docs/user-guide.md` with [haiku-userguide](https://github.com/ojdorson/haiku-userguide)'s
`md2html.py`; `docs/index.html` is that page, made again whenever the guide changes:

    md2html.py docs/user-guide.md docs/index.html

`shared/OpenGuide.h` is a copy of the helper.

The icon is built from the Expander and MediaConverter icons in Haiku's artwork
(MIT).

Contact: development@thedorsons.com
