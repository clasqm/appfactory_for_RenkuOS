// Preloaded into an app's Firefox so it registers under the app's own signature.
#include <image.h>

#include <stdlib.h>
#include <string.h>

class BApplication;


extern "C" void
_ZN12BApplicationC2EPKc(BApplication* application, const char* signature)
{
	void (*original)(BApplication*, const char*) = NULL;
	image_info info;
	int32 cookie = 0;
	while (get_next_image_info(B_CURRENT_TEAM, &cookie, &info) == B_OK) {
		if (strstr(info.name, "/libbe.so") != NULL) {
			get_image_symbol(info.id, "_ZN12BApplicationC2EPKc", B_SYMBOL_TYPE_TEXT,
				(void**)&original);
			break;
		}
	}

	const char* ours = getenv("APPFACTORY_SIGNATURE");
	if (ours != NULL && strcmp(signature, "application/x-vnd.Mozilla-Firefox") == 0)
		signature = ours;
	if (original != NULL)
		original(application, signature);
}
