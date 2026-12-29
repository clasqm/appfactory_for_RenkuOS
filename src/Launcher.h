#ifndef LAUNCHER_H
#define LAUNCHER_H


#include <Window.h>


class BListView;


// sent to the application as it closes, with "id" for an app, "factory" for the
// main window, or neither
const uint32 kMsgLauncherClosed = 'lcls';


// What the keyboard shortcut opens: the list of apps, worked entirely from the keys.
class LauncherWindow : public BWindow {
public:
								LauncherWindow();

	virtual	void				DispatchMessage(BMessage* message, BHandler* handler);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			void				_Choose();

			BListView*			fList;
			BMessage			fChoice;
};


#endif	// LAUNCHER_H
