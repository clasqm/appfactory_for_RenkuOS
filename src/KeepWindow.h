#ifndef KEEP_WINDOW_H
#define KEEP_WINDOW_H

#include <String.h>
#include <Window.h>

#include "Site.h"

class BGroupView;
class BTextControl;


// a label and the hosts that ticking it keeps inside
struct Choice {
	BString	label;
	BString	hosts;
};


// picks the other sites that count as part of an app
class KeepWindow : public BWindow {
public:
							KeepWindow(const Site& site);

	virtual	void			MessageReceived(BMessage* message);

private:
			void			_Fill();
			void			_Set(const BString& hosts, bool on);

			BString			fID;
			std::vector<Choice> fChoices;
			BGroupView*		fList;
			BTextControl*	fAddress;
};


#endif	// KEEP_WINDOW_H
