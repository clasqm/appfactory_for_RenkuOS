#include <Alert.h>
#include <Application.h>
#include <Catalog.h>

#include <string.h>

#include "MainWindow.h"

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


class App : public BApplication {
public:
	App()
		:
		BApplication("application/x-vnd.OJDorson-AppFactory"),
		fWindow(NULL),
		fLaunched(false)
	{
	}

	// launchers run "AppFactory --launch <id>"
	virtual void ArgvReceived(int32 argc, char** argv)
	{
		if (argc != 3 || strcmp(argv[1], "--launch") != 0)
			return;
		fLaunched = true;
		Site site;
		if (!Site::Load(argv[2], site))
			return;
		status_t status = site.Launch();
		if (status != B_OK) {
			BString text(B_TRANSLATE("%app% could not be started: %error%"));
			text.ReplaceFirst("%app%", site.name);
			text.ReplaceFirst("%error%", strerror(status));
			(new BAlert("error", text, B_TRANSLATE("OK")))->Go();
		}
	}

	virtual void ReadyToRun()
	{
		if (fLaunched)
			PostMessage(B_QUIT_REQUESTED);
		else
			_ShowWindow();
	}

	// opened again while running
	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == B_SILENT_RELAUNCH)
			_ShowWindow();
		else if (message->what == 'rlod' && fWindow != NULL)
			fWindow->PostMessage(message);
		else
			BApplication::MessageReceived(message);
	}

private:
	void _ShowWindow()
	{
		if (fWindow == NULL) {
			fWindow = new MainWindow();
			fWindow->Show();
		} else
			fWindow->Activate();
	}

	MainWindow*	fWindow;
	bool		fLaunched;
};


int
main()
{
	App().Run();
	return 0;
}
