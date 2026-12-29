# App Factory

Turns a web site into an app of its own on Haiku: its own name, icon, Deskbar
entry, logins and settings. Links that open a new window on another site are
handed to your browser, or to the app for that site if you have made one. Sign-in and payment pages that lead back to the app stay in
it; "In-app sites" adds sign-in providers and other sites by hand. Links on the same site open in a new window or a new tab,
as you choose.

"Use add-ons" gives an app the ones you tick from your Firefox, or one from its page on
addons.mozilla.org. They are installed the next time the app starts.

"Use existing Firefox login" copies the saved passwords and cookies for that site, and
for its in-app sites, from your Firefox profile.

"Show in Deskbar tray" adds a menu of your apps to the Deskbar, and
"Launcher shortcut" sets keys that open a keyboard launcher.

Needs Firefox, which the apps run from where it is installed; each one adds
under a megabyte plus its own logins and history.

See the [user guide](docs/user-guide.md).

It builds against mediamise-core in the folder beside this one.

    make

Put `AppFactory` and `libfactoryshim.so` from the objects folder together in
`~/config/non-packaged/apps/AppFactory/`, and `docs/user-guide.md` with `docs/screenshots` in
`~/config/non-packaged/documentation/packages/appfactory/`.

The icon is built from the Expander and MediaConverter icons in Haiku's artwork
(MIT).

Contact: development@thedorsons.com
