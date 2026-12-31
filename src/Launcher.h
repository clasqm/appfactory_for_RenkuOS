#ifndef LAUNCHER_H
#define LAUNCHER_H


#include <String.h>
#include <Window.h>

#include <vector>


class BListView;
class BStringView;
class LauncherItem;


// sent to the application as it closes, with "id" for an app, "factory" for the
// main window, or neither
const uint32 kMsgLauncherClosed = 'lcls';


// What the keyboard shortcut opens: the list of apps, worked entirely from the keys; typing narrows it.
class LauncherWindow : public BWindow {
public:
								LauncherWindow();
	virtual						~LauncherWindow();

	virtual	void				DispatchMessage(BMessage* message, BHandler* handler);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			void				_Choose();
			void				_Filter();

			BListView*			fList;
			BStringView*		fHint;
			std::vector<LauncherItem*> fItems;
			BString				fTyped;
			BMessage			fChoice;
};


#endif	// LAUNCHER_H
