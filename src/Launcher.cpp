#include "Launcher.h"

#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <ListItem.h>
#include <ListView.h>
#include <Mime.h>
#include <Screen.h>

#include <algorithm>
#include <ctype.h>

#include "Icon.h"
#include "Site.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Launcher"


static const uint32 kChoose = 'lcho';


class LauncherItem : public BListItem {
public:
	LauncherItem(const char* name, const char* id, BBitmap* icon, float iconSize)
		:
		fName(name),
		fID(id),
		fIcon(icon),
		fIconSize(iconSize)
	{
	}

	virtual ~LauncherItem()
	{
		delete fIcon;
	}

	virtual void Update(BView* owner, const BFont* font)
	{
		BListItem::Update(owner, font);
		SetHeight(std::max(Height(), fIconSize + 6));
	}

	virtual void DrawItem(BView* owner, BRect frame, bool complete)
	{
		owner->SetLowColor(ui_color(IsSelected()
			? B_LIST_SELECTED_BACKGROUND_COLOR : B_LIST_BACKGROUND_COLOR));
		owner->FillRect(frame, B_SOLID_LOW);
		if (fIcon != NULL) {
			owner->SetDrawingMode(B_OP_ALPHA);
			owner->DrawBitmap(fIcon, BPoint(frame.left + 4, frame.top + 3));
		}
		owner->SetDrawingMode(B_OP_OVER);
		owner->SetHighColor(ui_color(IsSelected()
			? B_LIST_SELECTED_ITEM_TEXT_COLOR : B_LIST_ITEM_TEXT_COLOR));
		font_height height;
		owner->GetFontHeight(&height);
		owner->DrawString(fName, BPoint(frame.left + fIconSize + 12,
			(frame.top + frame.bottom + height.ascent - height.descent) / 2));
	}

	const BString& Name() const { return fName; }
	const BString& ID() const { return fID; }

private:
	BString		fName;
	BString		fID;
	BBitmap*	fIcon;
	float		fIconSize;
};


LauncherWindow::LauncherWindow()
	:
	BWindow(BRect(0, 0, 100, 100), "App Factory", B_BORDERED_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE | B_CURRENT_WORKSPACE),
	fChoice(kMsgLauncherClosed)
{
	std::vector<Site> sites = Site::LoadAll();
	std::sort(sites.begin(), sites.end(), [](const Site& a, const Site& b) {
		return a.name.ICompare(b.name) < 0;
	});

	fList = new BListView("apps");
	fList->SetInvocationMessage(new BMessage(kChoose));
	float size = be_control_look->ComposeIconSize(B_LARGE_ICON).width + 1;
	for (const Site& site : sites) {
		if (site.IsComplete()) {
			fList->AddItem(new LauncherItem(site.name, site.id,
				IconBitmap(site.IconPath(), size), size));
		}
	}
	fList->AddItem(new LauncherItem(B_TRANSLATE("App Factory" B_UTF8_ELLIPSIS), "", NULL, size));
	fList->Select(0);

	// tall enough for every row, up to a point
	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(0)
		.Add(fList);
	// rows have no height until the list is attached
	float height = fList->CountItems() * (size + 7);
	BRect screen = BScreen(this).Frame();
	fList->SetExplicitMinSize(BSize(be_plain_font->Size() * 24,
		std::min(height, screen.Height() * 0.6f)));
	fList->MakeFocus();

	// centering first gives the window its size
	CenterOnScreen();
	BPoint mouse;
	uint32 buttons;
	if (get_mouse(&mouse, &buttons) == B_OK) {
		// slid back inside the screen by hand: MoveOnScreen() would center it
		BRect screen = BScreen(this).Frame().InsetByCopy(2, 2);
		float left = mouse.x - Frame().Width() / 2;
		float top = mouse.y - Frame().Height() / 2;
		MoveTo(std::max(screen.left, std::min(left, screen.right - Frame().Width())),
			std::max(screen.top, std::min(top, screen.bottom - Frame().Height())));
	}
}


void
LauncherWindow::DispatchMessage(BMessage* message, BHandler* handler)
{
	const char* bytes;
	if (message->what == B_KEY_DOWN && message->FindString("bytes", &bytes) == B_OK) {
		if (bytes[0] == B_ENTER || bytes[0] == B_SPACE) {
			_Choose();
			return;
		}
		// a letter selects the next app that starts with it
		if (isalnum((uint8)bytes[0])) {
			int32 count = fList->CountItems() - 1;
			int32 current = fList->CurrentSelection();
			for (int32 step = 1; step <= count; step++) {
				int32 i = (current + step) % count;
				LauncherItem* item = (LauncherItem*)fList->ItemAt(i);
				if (tolower((uint8)item->Name()[0]) == tolower((uint8)bytes[0])) {
					fList->Select(i);
					fList->ScrollToSelection();
					break;
				}
			}
			return;
		}
	}
	BWindow::DispatchMessage(message, handler);
}


void
LauncherWindow::MessageReceived(BMessage* message)
{
	if (message->what == kChoose)
		_Choose();
	else
		BWindow::MessageReceived(message);
}


void
LauncherWindow::WindowActivated(bool active)
{
	if (!active)
		PostMessage(B_QUIT_REQUESTED);
}


bool
LauncherWindow::QuitRequested()
{
	be_app_messenger.SendMessage(&fChoice);
	return true;
}


void
LauncherWindow::_Choose()
{
	LauncherItem* item = (LauncherItem*)fList->ItemAt(fList->CurrentSelection());
	if (item == NULL)
		return;
	if (item->ID().IsEmpty())
		fChoice.AddBool("factory", true);
	else
		fChoice.AddString("id", item->ID());
	PostMessage(B_QUIT_REQUESTED);
}
