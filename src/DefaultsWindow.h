#ifndef DEFAULTS_WINDOW_H
#define DEFAULTS_WINDOW_H

#include <Window.h>

class BCheckBox;
class BMenuField;


// what a new app starts with; the apps already made keep their own
class DefaultsWindow : public BWindow {
public:
							DefaultsWindow();

	virtual	void			MessageReceived(BMessage* message);

private:
			BMenuField*		fLinks;
			BMenuField*		fTabs;
			BCheckBox*		fToolbar;
			BCheckBox*		fDeskbar;
};


#endif	// DEFAULTS_WINDOW_H
