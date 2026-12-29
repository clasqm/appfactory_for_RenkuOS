#ifndef LINK_VIEW_H
#define LINK_VIEW_H


#include <Cursor.h>
#include <StringView.h>
#include <Url.h>


// a line of text that opens a web page when clicked
class LinkView : public BStringView {
public:
	LinkView(const char* text, const char* address)
		:
		BStringView("link", text),
		fAddress(address)
	{
		SetHighUIColor(B_LINK_TEXT_COLOR);
		BFont font(be_plain_font);
		font.SetFace(B_UNDERSCORE_FACE);
		SetFont(&font);
		SetToolTip(address);
	}

	virtual void MouseDown(BPoint)
	{
		BUrl(fAddress.String(), false).OpenWithPreferredApplication();
	}

	virtual void MouseMoved(BPoint, uint32 transit, const BMessage*)
	{
		if (transit == B_ENTERED_VIEW) {
			BCursor cursor(B_CURSOR_ID_FOLLOW_LINK);
			SetViewCursor(&cursor);
		}
	}

private:
	BString	fAddress;
};


#endif	// LINK_VIEW_H
