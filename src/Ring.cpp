#include "Ring.h"

#include <Application.h>
#include <Bitmap.h>
#include <ControlLook.h>
#include <GradientLinear.h>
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
static const bigtime_t kIdleTime = 10000000;


struct RingItem {
	BString		name;
	BString		id;
	BBitmap*	icon;
	BBitmap*	shadow;
	BBitmap*	light;
	BRect		cell;
};


// The apps in squares around the middle one, which is left for the pointer: eight in
// the first layer, sixteen in the next.
class RingView : public BView {
public:
	RingView(float iconSize)
		:
		BView(BRect(0, 0, 1, 1), "ring", B_FOLLOW_ALL, B_WILL_DRAW),
		fIconSize(iconSize),
		fCell(iconSize * 2.4f),
		fCurrent(-1),
		fDown(-1)
	{
		SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
		SetEventMask(B_POINTER_EVENTS | B_KEYBOARD_EVENTS);
	}

	~RingView()
	{
		delete fBackdrop;
		for (RingItem& item : fItems) {
			delete item.icon;
			delete item.shadow;
			delete item.light;
		}
	}

	void SetBackdrop(BBitmap* backdrop)
	{
		fBackdrop = backdrop;
	}

	void Add(const char* name, const char* id, BBitmap* icon)
	{
		fItems.push_back({name, id, icon, _Tinted(icon, 0, 110), _Tinted(icon, 255, 130), BRect()});
	}

	int32 Layers() const
	{
		return fItems.size() > (size_t)kFirstRing ? 2 : 1;
	}

	float Side() const
	{
		return fCell * (2 * Layers() + 1);
	}

	void Arrange()
	{
		int32 count = fItems.size();
		int32 first = std::min(count, kFirstRing);
		for (int32 i = 0; i < count; i++) {
			int32 layer = i < first ? 1 : 2;
			int32 slots = 8 * layer;
			int32 slot;
			if (layer == 1) {
				// fewer than eight spread out, so three are still around the middle
				slot = (i * 8 + first / 2) / first;
			} else
				slot = i - first;
			if (slot >= slots)
				break;
			fItems[i].cell = _CellFor(layer, slot);
		}
	}

	virtual void Draw(BRect)
	{
		rgb_color panel = ui_color(B_PANEL_BACKGROUND_COLOR);
		rgb_color base = ui_color(B_CONTROL_BACKGROUND_COLOR);
		// the empty squares show the desktop as it was when the ring opened
		if (fBackdrop != NULL) {
			DrawBitmap(fBackdrop, BPoint(0, 0));
			SetDrawingMode(B_OP_ALPHA);
			SetHighColor(panel.red, panel.green, panel.blue, 70);
			FillRect(Bounds());
		} else {
			SetHighColor(panel);
			FillRect(Bounds());
		}
		for (size_t i = 0; i < fItems.size(); i++) {
			const RingItem& item = fItems[i];
			if (!item.cell.IsValid())
				continue;
			bool dim = !fTyped.IsEmpty() && !_Matches(item);
			bool current = i == (size_t)fCurrent && !dim;
			bool pressed = current && fDown == (int32)i;
			BRect button = item.cell.InsetByCopy(4, 4);
			_DrawButton(button, base, current, pressed, dim);

			if (item.icon != NULL) {
				BPoint at((item.cell.left + item.cell.right - fIconSize) / 2,
					(item.cell.top + item.cell.bottom - fIconSize) / 2);
				// pressed in, one step down
				if (pressed)
					at += BPoint(1, 1);
				SetDrawingMode(B_OP_ALPHA);
				SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
				if (item.light != NULL)
					DrawBitmap(item.light, at + BPoint(-1, -1));
				if (item.shadow != NULL)
					DrawBitmap(item.shadow, at + BPoint(1, 1));
				if (dim) {
					SetHighColor(0, 0, 0, 90);
					SetBlendingMode(B_CONSTANT_ALPHA, B_ALPHA_OVERLAY);
				}
				DrawBitmap(item.icon, at);
				SetDrawingMode(B_OP_COPY);
			}
			if (i < 9 && fTyped.IsEmpty()) {
				SetDrawingMode(B_OP_OVER);
				SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
				char digit[2] = { char('1' + i), 0 };
				SetFontSize(be_plain_font->Size() * 0.8f);
				DrawString(digit, BPoint(item.cell.left + 9, item.cell.top + 18));
				SetFont(be_plain_font);
				SetDrawingMode(B_OP_COPY);
			}
		}

		// the highlighted name, or what has been typed, in the middle square
		SetDrawingMode(B_OP_OVER);
		SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		SetFontSize(be_plain_font->Size() * 0.85f);
		BString label = fTyped;
		if (label.IsEmpty() && fCurrent >= 0)
			label = fItems[fCurrent].name;
		BRect middle(_CellFor(0, 0));
		TruncateString(&label, B_TRUNCATE_END, middle.Width() - 8);
		float width = StringWidth(label);
		if (!label.IsEmpty()) {
			SetDrawingMode(B_OP_ALPHA);
			SetHighColor(panel.red, panel.green, panel.blue, 235);
			BRect pill((middle.left + middle.right - width) / 2 - 6, 0, 0, 0);
			float center = (middle.top + middle.bottom) / 2;
			pill.right = pill.left + width + 12;
			pill.top = center - fIconSize * 0.4f;
			pill.bottom = center + fIconSize * 0.4f;
			FillRoundRect(pill, 6, 6);
			SetDrawingMode(B_OP_OVER);
			SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
		}
		font_height height;
		GetFontHeight(&height);
		DrawString(label, BPoint((middle.left + middle.right - width) / 2,
			(middle.top + middle.bottom + height.ascent - height.descent) / 2));
		SetFont(be_plain_font);
		SetDrawingMode(B_OP_COPY);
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
		if (fDown >= 0) {
			fCurrent = fDown;
			Invalidate();
		}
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
			int32 index = fCurrent >= 0 && _Matches(fItems[fCurrent]) ? fCurrent : _FirstMatch();
			if (index >= 0)
				_Choose(index);
		} else if (key == B_BACKSPACE) {
			if (!fTyped.IsEmpty()) {
				fTyped.Truncate(fTyped.Length() - 1);
				fCurrent = fTyped.IsEmpty() ? -1 : _FirstMatch();
			}
		} else if (key == B_LEFT_ARROW || key == B_UP_ARROW) {
			_Step(-1);
		} else if (key == B_RIGHT_ARROW || key == B_DOWN_ARROW) {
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
	void _DrawButton(BRect rect, rgb_color base, bool current, bool pressed, bool dim)
	{
		SetDrawingMode(B_OP_ALPHA);
		if (!pressed) {
			SetHighColor(0, 0, 0, 70);
			FillRoundRect(rect.OffsetByCopy(0, 2), 7, 7);
			SetHighColor(0, 0, 0, 40);
			FillRoundRect(rect.OffsetByCopy(0, 3).InsetByCopy(1, 0), 7, 7);
		}
		rgb_color top = tint_color(base, current ? B_LIGHTEN_MAX_TINT : B_LIGHTEN_2_TINT);
		rgb_color bottom = tint_color(base, pressed ? B_DARKEN_1_TINT : B_DARKEN_2_TINT);
		if (pressed)
			std::swap(top, bottom);
		if (dim) {
			top.alpha = bottom.alpha = 120;
		}
		BGradientLinear gradient(rect.LeftTop(), rect.LeftBottom());
		gradient.AddColor(top, 0);
		gradient.AddColor(bottom, 255);
		FillRoundRect(rect, 7, 7, gradient);

		// lit from above: a light inner edge, a dark outer one
		rgb_color edge = tint_color(base, B_DARKEN_4_TINT);
		edge.alpha = dim ? 120 : 255;
		SetHighColor(edge);
		SetPenSize(1);
		StrokeRoundRect(rect, 7, 7);
		if (current) {
			SetHighColor(ui_color(B_KEYBOARD_NAVIGATION_COLOR));
			StrokeRoundRect(rect.InsetByCopy(1, 1), 6, 6);
		} else if (!pressed) {
			SetHighColor(255, 255, 255, 200);
			StrokeRoundRect(rect.InsetByCopy(1, 1), 6, 6);
		}
		SetDrawingMode(B_OP_COPY);
	}

	// the icon's own shape in one color, for an embossed edge
	static BBitmap* _Tinted(const BBitmap* icon, uint8 value, uint8 strength)
	{
		if (icon == NULL)
			return NULL;
		BBitmap* copy = new BBitmap(icon);
		uint8* row = (uint8*)copy->Bits();
		for (int32 y = 0; y <= copy->Bounds().IntegerHeight(); y++) {
			uint8* pixel = row + y * copy->BytesPerRow();
			for (int32 x = 0; x <= copy->Bounds().IntegerWidth(); x++, pixel += 4) {
				pixel[0] = pixel[1] = pixel[2] = value;
				pixel[3] = pixel[3] * strength / 255;
			}
		}
		return copy;
	}

	// layer 0 is the middle square; the others run clockwise from the top middle
	BRect _CellFor(int32 layer, int32 slot) const
	{
		int32 middle = Layers();
		int32 column = middle;
		int32 row = middle;
		if (layer > 0) {
			int32 length = 2 * layer;
			int32 left = middle - layer;
			int32 right = middle + layer;
			// the first slot is the top middle
			int32 start = (slot + layer) % (8 * layer);
			int32 side = start / length;
			int32 along = start % length;
			switch (side) {
				case 0:	column = left + along;	row = left;	break;
				case 1:	column = right;	row = left + along;	break;
				case 2:	column = right - along;	row = right;	break;
				default:	column = left;	row = right - along;	break;
			}
		}
		return BRect(column * fCell, row * fCell, (column + 1) * fCell - 1,
			(row + 1) * fCell - 1);
	}

	bool _Matches(const RingItem& item) const
	{
		return item.name.IFindFirst(fTyped) >= 0;
	}

	int32 _FirstMatch() const
	{
		for (size_t i = 0; i < fItems.size(); i++) {
			if (fItems[i].cell.IsValid() && _Matches(fItems[i]))
				return i;
		}
		return -1;
	}

	void _Step(int32 direction)
	{
		int32 count = fItems.size();
		if (fCurrent < 0)
			fCurrent = direction > 0 ? count - 1 : 0;
		for (int32 step = 1; step <= count; step++) {
			int32 i = ((fCurrent + direction * step) % count + count) % count;
			if (fItems[i].cell.IsValid() && _Matches(fItems[i])) {
				fCurrent = i;
				return;
			}
		}
	}

	int32 _ItemAt(BPoint where) const
	{
		for (size_t i = 0; i < fItems.size(); i++) {
			if (fItems[i].cell.IsValid() && fItems[i].cell.Contains(where))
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
	float					fCell;
	int32					fCurrent;
	int32					fDown;
	BString					fTyped;
	BBitmap*				fBackdrop = NULL;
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

	float side = fView->Side();
	ResizeTo(side - 1, side - 1);
	fView->ResizeTo(side - 1, side - 1);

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
	BRect frame = Frame();
	BBitmap* backdrop = NULL;
	if (BScreen(this).GetBitmap(&backdrop, false, &frame) == B_OK)
		fView->SetBackdrop(backdrop);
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
