#ifndef ADDONS_WINDOW_H
#define ADDONS_WINDOW_H

#include <Window.h>

#include "Site.h"

class BGroupView;
class BTextControl;


class AddonsWindow : public BWindow {
public:
							AddonsWindow(const Site& site);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_Fill();
			void			_Set(const Addon& addon, bool on);

			BString			fID;
			std::vector<Addon> fChoices;
			BGroupView*		fList;
			BTextControl*	fAddress;
};


#endif	// ADDONS_WINDOW_H
