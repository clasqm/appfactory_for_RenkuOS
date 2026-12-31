#include "DefaultsWindow.h"

#include <Catalog.h>
#include <CheckBox.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

#include "Site.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DefaultsWindow"


static const uint32 kChanged = 'chng';


DefaultsWindow::DefaultsWindow()
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("New app defaults"), B_TITLED_WINDOW_LOOK,
		B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE)
{
	Site defaults = Site::Defaults();

	BPopUpMenu* links = new BPopUpMenu("links");
	const char* labels[] = { "Firefox", B_TRANSLATE("Preferred browser"),
		B_TRANSLATE("This app") };
	for (int32 i = 0; i < 3; i++)
		links->AddItem(new BMenuItem(labels[i], new BMessage(kChanged)));
	links->ItemAt(defaults.links)->SetMarked(true);

	BPopUpMenu* same = new BPopUpMenu("same");
	same->AddItem(new BMenuItem(B_TRANSLATE("New window"), new BMessage(kChanged)));
	same->AddItem(new BMenuItem(B_TRANSLATE("New tab"), new BMessage(kChanged)));
	same->ItemAt(defaults.tabs ? 1 : 0)->SetMarked(true);

	fLinks = new BMenuField(B_TRANSLATE("Links out of the app:"), links);
	fTabs = new BMenuField(B_TRANSLATE("Same-site links open in:"), same);
	fToolbar = new BCheckBox(B_TRANSLATE("Show toolbar"), new BMessage(kChanged));
	fDeskbar = new BCheckBox(B_TRANSLATE("Add to Deskbar's Applications menu"),
		new BMessage(kChanged));
	fToolbar->SetValue(defaults.toolbar);
	fDeskbar->SetValue(defaults.deskbar);

	BLayoutBuilder::Grid<>(this, B_USE_DEFAULT_SPACING, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddMenuField(fTabs, 0, 0)
		.AddMenuField(fLinks, 0, 1)
		.Add(fToolbar, 1, 2)
		.Add(fDeskbar, 1, 3);
	CenterOnScreen();
}


void
DefaultsWindow::MessageReceived(BMessage* message)
{
	if (message->what != kChanged) {
		BWindow::MessageReceived(message);
		return;
	}
	Site defaults;
	defaults.links = fLinks->Menu()->IndexOf(fLinks->Menu()->FindMarked());
	defaults.tabs = fTabs->Menu()->IndexOf(fTabs->Menu()->FindMarked()) == 1;
	defaults.toolbar = fToolbar->Value() == B_CONTROL_ON;
	defaults.deskbar = fDeskbar->Value() == B_CONTROL_ON;
	Site::SetDefaults(defaults);
}
