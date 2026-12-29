#include "Addons.h"

#include <Entry.h>
#include <Message.h>
#include <private/shared/Json.h>

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

#include "Login.h"


static BString
FileURL(const char* path)
{
	BString url(path);
	url.ReplaceAll("%", "%25");
	url.ReplaceAll(" ", "%20");
	url.ReplaceAll("#", "%23");
	url.ReplaceAll("?", "%3F");
	url.ReplaceAll("{", "%7B");
	url.ReplaceAll("}", "%7D");
	url.Prepend("file://");
	return url;
}


std::vector<Addon>
FirefoxAddons()
{
	std::vector<Addon> addons;
	BPath profile;
	BString json;
	BMessage root, list, entry;
	if (FirefoxProfile(profile) != B_OK
		|| ReadFile(BPath(profile.Path(), "extensions.json").Path(), json) != B_OK
		|| BJson::Parse(json, root) != B_OK || root.FindMessage("addons", &list) != B_OK) {
		return addons;
	}

	char* key;
	type_code type;
	for (int32 i = 0; list.GetInfo(B_MESSAGE_TYPE, i, &key, &type) == B_OK; i++) {
		if (list.FindMessage(key, &entry) != B_OK
			|| BString(entry.GetString("location", "")) != "app-profile") {
			continue;
		}
		BString kind(entry.GetString("type", ""));
		BString path(entry.GetString("path", ""));
		BMessage locale;
		if ((kind != "extension" && kind != "theme") || !BEntry(path).Exists()
			|| entry.FindMessage("defaultLocale", &locale) != B_OK) {
			continue;
		}
		addons.push_back({ entry.GetString("id", ""), locale.GetString("name", ""),
			FileURL(path) });
	}
	return addons;
}


status_t
FindAddon(const char* address, Addon& addon)
{
	BString slug(address);
	slug.Trim();
	int32 start = slug.FindFirst("/addon/");
	if (start >= 0)
		slug.Remove(0, start + 7);
	int32 end = slug.FindFirst('/');
	if (end >= 0)
		slug.Truncate(end);
	end = slug.FindFirst('?');
	if (end >= 0)
		slug.Truncate(end);
	if (slug.IsEmpty())
		return B_BAD_VALUE;
	for (int32 i = 0; i < slug.Length(); i++) {
		if (!isalnum((uint8)slug[i]) && strchr("-_.~", slug[i]) == NULL)
			return B_BAD_VALUE;
	}

	BString command("curl -sfL --proto =https --max-time 20 "
		"'https://addons.mozilla.org/api/v5/addons/addon/");
	command << slug << "/?lang=en-US'";
	FILE* pipe = popen(command.String(), "r");
	if (pipe == NULL)
		return B_ERROR;
	BString json;
	char buffer[4096];
	size_t length;
	while ((length = fread(buffer, 1, sizeof(buffer), pipe)) > 0)
		json.Append(buffer, length);
	if (pclose(pipe) != 0)
		return B_ENTRY_NOT_FOUND;

	BMessage root, version, file, names;
	if (BJson::Parse(json, root) != B_OK
		|| root.FindMessage("current_version", &version) != B_OK
		|| version.FindMessage("file", &file) != B_OK) {
		return B_BAD_DATA;
	}
	addon.id = root.GetString("guid", "");
	addon.url = file.GetString("url", "");
	addon.name = root.FindMessage("name", &names) == B_OK
		? names.GetString("en-US", slug.String()) : root.GetString("name", slug.String());
	return addon.id.IsEmpty() || !addon.url.StartsWith("https://") ? B_BAD_DATA : B_OK;
}
