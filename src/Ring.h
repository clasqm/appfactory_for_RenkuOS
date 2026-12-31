#ifndef RING_H
#define RING_H


#include <Window.h>


class BMessageRunner;
class RingView;


// The apps in rings around the pointer: up to eight in the first ring, the rest in an
// outer one. Replies like LauncherWindow does.
class RingWindow : public BWindow {
public:
								RingWindow();
	virtual						~RingWindow();

	virtual	void				MessageReceived(BMessage* message);
	virtual	void				WindowActivated(bool active);
	virtual	bool				QuitRequested();

private:
			RingView*			fView;
			BMessageRunner*		fIdle = NULL;
			BMessage			fChoice;
};


#endif	// RING_H
