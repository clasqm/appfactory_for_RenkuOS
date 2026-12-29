#include "KeepWindow.h"

#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <GroupView.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "KeepWindow"


static const uint32 kToggled = 'tgld';
static const uint32 kAdd = 'adds';


// an entry with a path keeps only those pages
static const Choice kProviders[] = {
	{ "Google sign-in", "accounts.google.com" },
	{ "Apple sign-in", "appleid.apple.com" },
	{ "Microsoft sign-in", "login.microsoftonline.com login.live.com" },
	{ "GitHub sign-in", "github.com/login github.com/sessions" },
	{ "Facebook sign-in", "facebook.com/login facebook.com/dialog facebook.com/checkpoint" },
	{ "PayPal sign-in", "paypal.com/signin paypal.com/webapps" }
};


static BStringList
Words(BString text)
{
	text.ReplaceAll(",", " ");
	text.ReplaceAll("\n", " ");
	BStringList words;
	text.Split(" ", true, words);
	return words;
}


KeepWindow::KeepWindow(const Site& site)
	:
	BWindow(BRect(0, 0, 100, 100), "", B_FLOATING_WINDOW_LOOK, B_NORMAL_WINDOW_FEEL,
		B_AUTO_UPDATE_SIZE_LIMITS | B_NOT_ZOOMABLE | B_CLOSE_ON_ESCAPE),
	fID(site.id)
{
	BString title(B_TRANSLATE("In-app sites for %app%"));
	title.ReplaceFirst("%app%", site.name);
	SetTitle(title);

	BStringList others = Words(site.keep);
	for (const Choice& provider : kProviders) {
		fChoices.push_back(provider);
		BStringList hosts = Words(provider.hosts);
		for (int32 i = 0; i < hosts.CountStrings(); i++)
			others.Remove(hosts.StringAt(i));
	}
	for (int32 i = 0; i < others.CountStrings(); i++)
		fChoices.push_back({ others.StringAt(i), others.StringAt(i) });

	fList = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
	fAddress = new BTextControl(B_TRANSLATE("Other site:"), "", NULL);
	fAddress->SetExplicitMinSize(BSize(be_plain_font->Size() * 24, B_SIZE_UNSET));
	BButton* add = new BButton(B_TRANSLATE("Add"), new BMessage(kAdd));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(new BStringView("about",
			B_TRANSLATE("Links to these stay in the app, not your browser.")))
		.Add(new BStringView("why",
			B_TRANSLATE("Add one if signing in or paying doesn't bring you back.")))
		.Add(fList)
		.AddGroup(B_HORIZONTAL)
			.Add(fAddress)
			.Add(add)
		.End();

	SetDefaultButton(add);
	_Fill();
	CenterOnScreen();
}


void
KeepWindow::_Fill()
{
	while (BView* view = fList->ChildAt(0)) {
		view->RemoveSelf();
		delete view;
	}

	Site site;
	Site::Load(fID, site);
	BStringList kept = Words(site.keep);
	for (size_t i = 0; i < fChoices.size(); i++) {
		BMessage* message = new BMessage(kToggled);
		message->AddInt32("index", i);
		BCheckBox* box = new BCheckBox(fChoices[i].label, message);
		BStringList hosts = Words(fChoices[i].hosts);
		box->SetValue(kept.HasString(hosts.StringAt(0)));
		fList->GroupLayout()->AddView(box);
		box->SetTarget(this);
	}
}


void
KeepWindow::_Set(const BString& hosts, bool on)
{
	Site site;
	if (!Site::Load(fID, site))
		return;
	BStringList kept = Words(site.keep);
	BStringList changed = Words(hosts);
	for (int32 i = 0; i < changed.CountStrings(); i++) {
		kept.Remove(changed.StringAt(i));
		if (on)
			kept.Add(changed.StringAt(i));
	}
	site.keep = kept.Join(" ");
	site.Save();
	be_app->PostMessage('rlod');
}


void
KeepWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kToggled:
		{
			int32 index = message->GetInt32("index", -1);
			BCheckBox* box = dynamic_cast<BCheckBox*>(fList->ChildAt(index));
			if (box != NULL)
				_Set(fChoices[index].hosts, box->Value() == B_CONTROL_ON);
			break;
		}

		case kAdd:
		{
			// an address or a bare host
			BString host(fAddress->Text());
			host.Trim();
			host.ToLower();
			int32 start = host.FindFirst("://");
			if (start >= 0)
				host.Remove(0, start + 3);
			int32 end = host.FindFirst('/');
			if (end >= 0)
				host.Truncate(end);
			if (host.IsEmpty() || host.FindFirst(' ') >= 0)
				break;
			bool listed = false;
			for (const Choice& choice : fChoices)
				listed = listed || choice.hosts == host;
			if (!listed)
				fChoices.push_back({ host, host });
			_Set(host, true);
			_Fill();
			fAddress->SetText("");
			break;
		}

		default:
			BWindow::MessageReceived(message);
	}
}
