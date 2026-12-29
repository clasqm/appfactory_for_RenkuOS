#include "AddonsWindow.h"

#include <Alert.h>
#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#include "Addons.h"
#include "LinkView.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AddonsWindow"


static const uint32 kToggled = 'tgld';
static const uint32 kAdd = 'adda';
static const uint32 kFound = 'fnda';


static const Addon*
Find(const std::vector<Addon>& addons, const BString& id)
{
	for (const Addon& addon : addons) {
		if (addon.id == id)
			return &addon;
	}
	return NULL;
}


AddonsWindow::AddonsWindow(const Site& site)
	:
	BWindow(BRect(0, 0, 100, 100), "", B_FLOATING_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fID(site.id)
{
	BString title(B_TRANSLATE("Add-ons for %app%"));
	title.ReplaceFirst("%app%", site.name);
	SetTitle(title);

	// the app's own first, then the rest of what Firefox has
	fChoices = site.addons;
	for (const Addon& addon : FirefoxAddons()) {
		if (Find(fChoices, addon.id) == NULL)
			fChoices.push_back(addon);
	}

	fList = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
	fAddress = new BTextControl(B_TRANSLATE("URL:"), "", NULL);
	fAddress->SetExplicitMinSize(BSize(be_plain_font->Size() * 32, B_SIZE_UNSET));
	fAddress->SetToolTip(B_TRANSLATE("The add-on's page on addons.mozilla.org"));
	BButton* add = new BButton(B_TRANSLATE("Add"), new BMessage(kAdd));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(fList)
		.Add(new BStringView("how",
			B_TRANSLATE("Enter an add-on's URL to add it to this app.")))
		.Add(new LinkView(B_TRANSLATE("Browse add-ons on addons.mozilla.org"),
			"https://addons.mozilla.org/firefox/"))
		.AddGroup(B_HORIZONTAL)
			.Add(fAddress)
			.Add(add)
		.End();

	SetDefaultButton(add);
	_Fill();
	CenterOnScreen();
}


void
AddonsWindow::_Fill()
{
	while (BView* view = fList->ChildAt(0)) {
		view->RemoveSelf();
		delete view;
	}

	if (fChoices.empty()) {
		fList->GroupLayout()->AddView(new BStringView("none",
			B_TRANSLATE("No add-ons were found in your Firefox.")));
	}

	Site site;
	Site::Load(fID, site);
	for (size_t i = 0; i < fChoices.size(); i++) {
		BMessage* message = new BMessage(kToggled);
		message->AddInt32("index", i);
		BCheckBox* box = new BCheckBox(fChoices[i].name, message);
		box->SetValue(Find(site.addons, fChoices[i].id) != NULL);
		fList->GroupLayout()->AddView(box);
		box->SetTarget(this);
	}
}


// the file is read again here, so nothing changed in the main window is lost
void
AddonsWindow::_Set(const Addon& addon, bool on)
{
	Site site;
	if (!Site::Load(fID, site))
		return;

	for (size_t i = 0; i < site.addons.size(); i++) {
		if (site.addons[i].id == addon.id)
			site.addons.erase(site.addons.begin() + i--);
	}
	site.removed.Remove(addon.id);
	if (on)
		site.addons.push_back(addon);
	else
		site.removed.Add(addon.id);
	site.Save();
	be_app_messenger.SendMessage('rlod');
}


struct FindJob {
	BString		address;
	BMessenger	target;
};


static status_t
FindThread(void* data)
{
	FindJob* job = (FindJob*)data;
	Addon addon;
	BMessage reply(kFound);
	reply.AddInt32("status", FindAddon(job->address, addon));
	reply.AddString("id", addon.id);
	reply.AddString("name", addon.name);
	reply.AddString("url", addon.url);
	job->target.SendMessage(&reply);
	delete job;
	return B_OK;
}


void
AddonsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kToggled:
		{
			int32 index = message->GetInt32("index", -1);
			BCheckBox* box = dynamic_cast<BCheckBox*>(fList->ChildAt(index));
			if (box != NULL)
				_Set(fChoices[index], box->Value() == B_CONTROL_ON);
			break;
		}

		case kAdd:
			if (fAddress->Text()[0] != '\0') {
				FindJob* job = new FindJob{ fAddress->Text(), BMessenger(this) };
				resume_thread(spawn_thread(FindThread, "find add-on", B_NORMAL_PRIORITY, job));
			}
			break;

		case kFound:
		{
			if (message->GetInt32("status", B_ERROR) != B_OK) {
				(new BAlert("add-on", B_TRANSLATE("No add-on was found at that address."),
					B_TRANSLATE("OK")))->Go(NULL);
				break;
			}
			Addon addon = { message->GetString("id", ""), message->GetString("name", ""),
				message->GetString("url", "") };
			for (size_t i = 0; i < fChoices.size(); i++) {
				if (fChoices[i].id == addon.id)
					fChoices.erase(fChoices.begin() + i--);
			}
			fChoices.insert(fChoices.begin(), addon);
			_Set(addon, true);
			_Fill();
			fAddress->SetText("");
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
