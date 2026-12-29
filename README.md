# App Factory

Turns a web site into an app of its own on Haiku: its own name, icon, Deskbar
entry, logins and settings. Links that open a new window on another site are
handed to your browser, or to the app for that site if you have made one. Sign-in and payment pages that lead back to the app stay in
it; "Kept sites" adds sign-in providers and other sites by hand. Links on the same site open in a new window or a new tab,
as you choose.

"Add-ons" gives an app the ones you tick from your Firefox, or one from its page on
addons.mozilla.org. They are installed the next time the app starts.

"Use my Firefox login" copies the saved passwords and cookies for that site, and
for its kept sites, from your Firefox profile.

Needs Firefox, which the apps run from where it is installed; each one adds
under a megabyte plus its own logins and history.

    make

Put `AppFactory` and `libfactoryshim.so` from the objects folder together in
`~/config/non-packaged/apps/AppFactory/`.

The icon is built from the Expander and MediaConverter icons in Haiku's artwork
(MIT).

Contact: development@thedorsons.com
