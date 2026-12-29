#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H

#include <Window.h>

#include "Site.h"

class BButton;
class BCheckBox;
class BFilePanel;
class BListView;
class BMenuField;
class BTextControl;
class IconView;


class MainWindow : public BWindow {
public:
							MainWindow();
	virtual					~MainWindow();

	virtual	void			MessageReceived(BMessage* message);
	virtual	bool			QuitRequested();

private:
			Site*			_Selected();
			void			_Reload(const char* select);
			void			_ShowSelected();
			void			_Apply();
			void			_Fetch(const Site& site);
			void			_IconChanged(Site& site);

			std::vector<Site> fSites;
			BListView*		fList;
			IconView*		fIcon;
			BTextControl*	fName;
			BTextControl*	fURL;
			BButton*		fKeep;
			BMenuField*		fLinks;
			BMenuField*		fTabs;
			BCheckBox*		fToolbar;
			BCheckBox*		fDeskbar;
			BCheckBox*		fDesktop;
			BButton*		fChoose;
			BButton*		fFetch;
			BButton*		fLogin;
			BButton*		fAddons;
			BButton*		fRemove;
			BCheckBox*		fTray;
			BButton*		fOpen;
			BFilePanel*		fPanel;
};


#endif	// MAIN_WINDOW_H
