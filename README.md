# App Factory

Turns a web site into an app of its own on Haiku: its own name, icon, Deskbar
entry, logins and settings. Links that open a new window on another site are
handed to your browser.

Needs Firefox, which the apps run from where it is installed; each one adds
under a megabyte plus its own logins and history.

    make

Put `AppFactory` and `libfactoryshim.so` from the objects folder together in
`~/config/non-packaged/apps/AppFactory/`.

Contact: development@thedorsons.com
