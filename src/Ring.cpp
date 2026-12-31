#include "Ring.h"

#include <Application.h>
#include <Bitmap.h>
#include <ControlLook.h>
#include <InterfaceDefs.h>
#include <IconUtils.h>
#include <Mime.h>
#include <MessageRunner.h>
#include <Path.h>
#include <Roster.h>
#include <Screen.h>
#include <View.h>

#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <vector>

#include "Icon.h"
#include "Launcher.h"
#include "Site.h"

static const uint32 kChosen = 'rcho';
static const uint32 kIdle = 'ridl';
static const int32 kFirstRing = 8;
static const int32 kSecondRing = 14;
static const bigtime_t kIdleTime = 10000000;


struct RingItem {
	BString		name;
	BString		id;
	BBitmap*	icon;
	BPoint		center;
};


class RingView : public BView {
public:
	RingView(float iconSize)
		:
		BView("ring", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
		fIconSize(iconSize),
		fCurrent(-1)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		SetEventMask(B_POINTER_EVENTS | B_KEYBOARD_EVENTS);
	}

	~RingView()
	{
		for (RingItem& item : fItems)
			delete item.icon;
	}

	void Add(const char* name, const char* id, BBitmap* icon)
	{
		fItems.push_back({name, id, icon, BPoint()});
	}

	// ring radii for the number of items
	float Radius() const
	{
		float second = fItems.size() > (size_t)kFirstRing ? _Radius(2) : _Radius(1);
		return second + fIconSize * 1.2f;
	}

	void Arrange()
	{
		float middle = Radius();
		int32 count = fItems.size();
		int32 first = std::min(count, kFirstRing);
		for (int32 i = 0; i < count; i++) {
			int32 ring = i < first ? 0 : 1;
			int32 inRing = ring == 0 ? first : std::min(count - first, kSecondRing);
			int32 position = ring == 0 ? i : i - first;
			// the outer ring takes only what there is room for
			if (position >= inRing)
				position = inRing - 1;
			// a half step apart from the first ring so icons don't line up behind each other
			float angle = -M_PI / 2 + 2 * M_PI * (position + ring * 0.5f) / inRing;
			float radius = _Radius(ring + 1);
			fItems[i].center = BPoint(middle + cosf(angle) * radius,
				middle + sinf(angle) * radius);
		}
		if (count > 0)
			fCurrent = 0;
	}

	virtual void Draw(BRect)
	{
		float middle = Radius();
		BRect bounds = Bounds();
		SetHighColor(ui_color(B_PANEL_BACKGROUND_COLOR));
		FillRect(bounds);

		SetDrawingMode(B_OP_ALPHA);
		rgb_color shade = tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), B_DARKEN_1_TINT);
		SetHighColor(shade);
		FillEllipse(BPoint(middle, middle), middle - 2, middle - 2);
		SetHighColor(tint_color(shade, B_DARKEN_2_TINT));
		StrokeEllipse(BPoint(middle, middle), middle - 2, middle - 2);

		for (size_t i = 0; i < fItems.size(); i++) {
			const RingItem& item = fItems[i];
			bool dim = !fTyped.IsEmpty() && !_Matches(item);
			if (i == (size_t)fCurrent) {
				SetHighColor(ui_color(B_LIST_SELECTED_BACKGROUND_COLOR));
				FillEllipse(item.center, fIconSize * 0.85f, fIconSize * 0.85f);
			}
			if (item.icon != NULL) {
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
				if (dim) {
					SetDrawingMode(B_OP_ALPHA);
					SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
					SetHighColor(0, 0, 0, 70);
				}
				DrawBitmap(item.icon, item.center - BPoint(fIconSize / 2, fIconSize / 2));
			}
			if (i < 9 && fTyped.IsEmpty()) {
				SetDrawingMode(B_OP_OVER);
				SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
				char digit[2] = { char('1' + i), 0 };
				SetFontSize(be_plain_font->Size() * 0.8f);
				DrawString(digit, item.center + BPoint(fIconSize * 0.45f, fIconSize * 0.75f));
				SetFont(be_plain_font);
			}
			SetDrawingMode(B_OP_ALPHA);
		}

		// the name of the highlighted one, or what has been typed, in the middle
		SetDrawingMode(B_OP_OVER);
		SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		BString label = fTyped;
		if (label.IsEmpty() && fCurrent >= 0)
			label = fItems[fCurrent].name;
		float width = StringWidth(label);
		font_height height;
		GetFontHeight(&height);
		DrawString(label, BPoint(middle - width / 2, middle + height.ascent / 2));
	}

	virtual void MouseMoved(BPoint where, uint32 transit, const BMessage*)
	{
		_Touch();
		int32 index = _ItemAt(where);
		if (index >= 0 && index != fCurrent && transit == B_INSIDE_VIEW) {
			fCurrent = index;
			Invalidate();
		}
	}

	virtual void MouseDown(BPoint where)
	{
		_Touch();
		fDown = _ItemAt(where);
		if (fDown < 0)
			Window()->PostMessage(B_QUIT_REQUESTED);
		else
			fCurrent = fDown;
	}

	virtual void MouseUp(BPoint where)
	{
		int32 index = fDown;
		fDown = -1;
		if (index >= 0 && _ItemAt(where) == index)
			_Choose(index);
	}

	virtual void KeyDown(const char* bytes, int32 numBytes)
	{
		_Touch();
		char key = bytes[0];
		if (key == B_ENTER) {
			int32 index = _FirstMatch();
			if (index >= 0)
				_Choose(index);
		} else if (key == B_BACKSPACE) {
			if (!fTyped.IsEmpty()) {
				fTyped.Truncate(fTyped.Length() - 1);
				fCurrent = _FirstMatch();
			}
		} else if (key == B_LEFT_ARROW || key == B_UP_ARROW) {
			_Step(-1);
		} else if (key == B_RIGHT_ARROW || key == B_DOWN_ARROW
			|| (key == B_SPACE && fTyped.IsEmpty())) {
			_Step(1);
		} else if (fTyped.IsEmpty() && key >= '1' && key <= '9') {
			if ((size_t)(key - '1') < fItems.size())
				_Choose(key - '1');
		} else if (isprint((uint8)key) && numBytes == 1) {
			fTyped << (char)key;
			fCurrent = _FirstMatch();
		} else {
			return;
		}
		Invalidate();
	}

private:
	float _Radius(int32 ring) const
	{
		return fIconSize * (1.5f + 1.7f * (ring - 1)) + (ring == 1 ? fIconSize * 0.5f : 0);
	}

	bool _Matches(const RingItem& item) const
	{
		return item.name.IFindFirst(fTyped) >= 0;
	}

	int32 _FirstMatch() const
	{
		for (size_t i = 0; i < fItems.size(); i++) {
			if (_Matches(fItems[i]))
				return i;
		}
		return -1;
	}

	void _Step(int32 direction)
	{
		int32 count = fItems.size();
		for (int32 step = 1; step <= count; step++) {
			int32 i = ((fCurrent + direction * step) % count + count) % count;
			if (_Matches(fItems[i])) {
				fCurrent = i;
				return;
			}
		}
	}

	int32 _ItemAt(BPoint where) const
	{
		for (size_t i = 0; i < fItems.size(); i++) {
			float dx = where.x - fItems[i].center.x;
			float dy = where.y - fItems[i].center.y;
			if (dx * dx + dy * dy <= fIconSize * fIconSize * 0.7f)
				return i;
		}
		return -1;
	}

	void _Choose(int32 index)
	{
		BMessage message(kChosen);
		message.AddString("id", fItems[index].id);
		Window()->PostMessage(&message);
	}

	void _Touch()
	{
		Window()->PostMessage(kIdle);
	}

	std::vector<RingItem>	fItems;
	float					fIconSize;
	int32					fCurrent;
	int32					fDown = -1;
	BString					fTyped;
};


RingWindow::RingWindow()
	:
	BWindow(BRect(0, 0, 100, 100), "App Factory", B_BORDERED_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE | B_CURRENT_WORKSPACE),
	fChoice(kMsgLauncherClosed)
{
	std::vector<Site> sites = Site::LoadAll();
	std::sort(sites.begin(), sites.end(), [](const Site& a, const Site& b) {
		return a.name.ICompare(b.name) < 0;
	});

	float size = be_control_look->ComposeIconSize(B_LARGE_ICON).width + 1;
	fView = new RingView(size);
	for (const Site& site : sites) {
		if (site.IsComplete())
			fView->Add(site.name, site.id, IconBitmap(site.IconPath(), size));
	}
	app_info info;
	fView->Add("App Factory", "",
		be_app->GetAppInfo(&info) == B_OK ? IconBitmap(BPath(&info.ref), size) : NULL);
	fView->Arrange();
	AddChild(fView);

	float side = fView->Radius() * 2;
	ResizeTo(side, side);

	CenterOnScreen();
	BPoint mouse;
	uint32 buttons;
	if (get_mouse(&mouse, &buttons) == B_OK) {
		BRect screen = BScreen(this).Frame().InsetByCopy(2, 2);
		float left = mouse.x - side / 2;
		float top = mouse.y - side / 2;
		MoveTo(std::max(screen.left, std::min(left, screen.right - side)),
			std::max(screen.top, std::min(top, screen.bottom - side)));
	}
	fView->MakeFocus();
	PostMessage(kIdle);
}


RingWindow::~RingWindow()
{
	delete fIdle;
}


void
RingWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kChosen:
		{
			const char* id;
			if (message->FindString("id", &id) == B_OK) {
				if (id[0] == '\0')
					fChoice.AddBool("factory", true);
				else
					fChoice.AddString("id", id);
			}
			PostMessage(B_QUIT_REQUESTED);
			break;
		}
		case kIdle:
		{
			// sent again with every key or mouse move; only the last one is waited for
			delete fIdle;
			BMessage quit(B_QUIT_REQUESTED);
			fIdle = new BMessageRunner(this, &quit, kIdleTime, 1);
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}


void
RingWindow::WindowActivated(bool active)
{
	if (!active)
		PostMessage(B_QUIT_REQUESTED);
}


bool
RingWindow::QuitRequested()
{
	be_app_messenger.SendMessage(&fChoice);
	return true;
}
