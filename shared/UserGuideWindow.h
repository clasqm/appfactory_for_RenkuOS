/*
 * Copyright 2026 OJ Dorson
 * Distributed under the terms of the MIT License.
 */
#ifndef USER_GUIDE_WINDOW_H
#define USER_GUIDE_WINDOW_H


#include <Message.h>
#include <Window.h>


class BListView;
class GuideView;


const uint32 kMsgGuideShow = 'ugSh';


// The user guide installed with the app's package, with its sections listed beside it. It is
// read from the package's documentation folder (packages/<package>/user-guide.md). Send
// kMsgGuideShow, with "section" naming a heading, to open it there.
class UserGuideWindow : public BWindow {
public:
								UserGuideWindow(const char* appName, const char* package);

			// see GuideView::SetColors(); call before Show()
			void				SetColors(rgb_color rule, rgb_color accent);

	virtual	void				MessageReceived(BMessage* message);

private:
			BListView*			fSections;
			GuideView*			fGuide;
};


#endif
