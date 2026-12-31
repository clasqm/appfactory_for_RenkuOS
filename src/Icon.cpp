#include "Icon.h"

#include <Bitmap.h>
#include <File.h>
#include <FindDirectory.h>
#include <IconUtils.h>
#include <Node.h>
#include <NodeInfo.h>
#include <String.h>
#include <StringList.h>
#include <TranslationUtils.h>
#include <fs_attr.h>

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "Site.h"


static const char* kFirefoxBinary = "/boot/system/apps/Firefox/Firefox";
static const int32 kSize = 64;
static const size_t kRectsPerPath = 40;


// the vector icon of any file that has one
bool
IconData(const char* path, std::vector<uint8>& data)
{
	BNode node(path);
	attr_info info;
	if (node.GetAttrInfo("BEOS:ICON", &info) != B_OK)
		return false;
	data.resize(info.size);
	return node.ReadAttr("BEOS:ICON", B_VECTOR_ICON_TYPE, 0, data.data(), info.size)
		== info.size;
}


struct Rect {
	uint8 left, top, right, bottom;
};


// File icons are vector only above 32 pixels, so a site's bitmap is rebuilt as
// rectangles of flat colour in an HVIF.
static bool
Vectorize(BBitmap* source, std::vector<uint8>& out)
{
	BBitmap bitmap(source->Bounds(), B_RGBA32);
	if (bitmap.ImportBits(source) != B_OK)
		return false;
	int32 width = bitmap.Bounds().IntegerWidth() + 1;
	int32 height = bitmap.Bounds().IntegerHeight() + 1;
	const uint8* bits = (const uint8*)bitmap.Bits();

	std::map<uint32, std::vector<Rect> > colors;
	for (int shift = 4; shift < 8; shift++) {
		colors.clear();
		std::vector<uint32> pixels(kSize * kSize, 0);
		for (int32 y = 0; y < kSize; y++) {
			for (int32 x = 0; x < kSize; x++) {
				const uint8* p = bits + (y * height / kSize) * bitmap.BytesPerRow()
					+ (x * width / kSize) * 4;
				if (p[3] < 32)
					continue;
				uint32 color = 0;
				for (int c = 0; c < 4; c++) {
					uint32 step = 1 << shift;
					color = color << 8 | std::min(255U, (p[c] + step / 2) / step * step);
				}
				pixels[y * kSize + x] = color;
			}
		}

		for (int32 y = 0; y < kSize; y++) {
			for (int32 x = 0; x < kSize;) {
				uint32 color = pixels[y * kSize + x];
				int32 end = x + 1;
				while (end < kSize && pixels[y * kSize + end] == color)
					end++;
				if (color != 0) {
					std::vector<Rect>& rects = colors[color];
					bool merged = false;
					for (Rect& r : rects) {
						if (r.bottom == y && r.left == x && r.right == end) {
							r.bottom++;
							merged = true;
							break;
						}
					}
					if (!merged) {
						rects.push_back({ (uint8)x, (uint8)y, (uint8)end, (uint8)(y + 1) });
					}
				}
				x = end;
			}
		}

		size_t paths = 0;
		for (auto& entry : colors)
			paths += (entry.second.size() + kRectsPerPath - 1) / kRectsPerPath;
		if (colors.size() <= 200 && paths <= 255)
			break;
	}
	if (colors.empty() || colors.size() > 255)
		return false;

	out = { 'n', 'c', 'i', 'f', (uint8)colors.size() };
	for (auto& entry : colors) {
		uint32 color = entry.first;
		uint8 style[] = { 1, (uint8)(color >> 8), (uint8)(color >> 16),
			(uint8)(color >> 24), (uint8)color };
		out.insert(out.end(), style, style + 5);
	}

	std::vector<uint8> paths, shapes;
	uint8 pathCount = 0;
	uint8 styleIndex = 0;
	for (auto& entry : colors) {
		std::vector<uint8> indices;
		const std::vector<Rect>& rects = entry.second;
		for (size_t start = 0; start < rects.size(); start += kRectsPerPath) {
			size_t end = std::min(rects.size(), start + kRectsPerPath);
			const Rect& anchor = rects[start];
			paths.push_back((1 << 1) | (1 << 3));
			paths.push_back((end - start) * 6);
			for (size_t i = start; i < end; i++) {
				const Rect& r = rects[i];
				uint8 points[] = { r.left, r.top, r.right, r.top, r.right, r.bottom,
					r.left, r.bottom, r.left, r.top, anchor.left, anchor.top };
				for (uint8 value : points)
					paths.push_back(value + 32);
			}
			indices.push_back(pathCount++);
		}
		shapes.push_back(10);
		shapes.push_back(styleIndex++);
		shapes.push_back(indices.size());
		shapes.insert(shapes.end(), indices.begin(), indices.end());
		shapes.push_back(0);
	}

	out.push_back(pathCount);
	out.insert(out.end(), paths.begin(), paths.end());
	out.push_back(colors.size());
	out.insert(out.end(), shapes.begin(), shapes.end());
	return true;
}


status_t
SetIconFrom(const char* source, const BPath& iconPath)
{
	std::vector<uint8> data;
	if (!IconData(source, data)) {
		BBitmap* bitmap = BTranslationUtils::GetBitmapFile(source);
		bool ok = bitmap != NULL && Vectorize(bitmap, data);
		delete bitmap;
		if (!ok)
			return B_NO_TRANSLATOR;
	}
	return WriteFile(iconPath.Path(), data.data(), data.size());
}


static BString
ShellQuoted(const BString& string)
{
	BString quoted(string);
	quoted.ReplaceAll("'", "'\\''");
	quoted.Prepend("'");
	quoted << "'";
	return quoted;
}


// returns the address after redirects, empty on failure
static BString
Download(const BString& url, const char* path)
{
	BString command("curl -sfL --proto =http,https --max-time 15 --max-filesize 4000000 -o ");
	command << ShellQuoted(path) << " -w '%{url_effective}' -- " << ShellQuoted(url);
	FILE* pipe = popen(command.String(), "r");
	if (pipe == NULL)
		return "";
	char buffer[2048];
	size_t length = fread(buffer, 1, sizeof(buffer), pipe);
	return pclose(pipe) == 0 ? BString(buffer, length) : BString();
}


static BString
Attribute(const BString& tag, const char* name)
{
	BString key(name);
	key << "=";
	int32 start = tag.IFindFirst(key);
	if (start < 0)
		return "";
	start += key.Length();
	char quote = tag[start];
	int32 end;
	if (quote == '"' || quote == '\'')
		end = tag.FindFirst(quote, ++start);
	else
		end = tag.FindFirst(' ', start);
	if (end < 0)
		end = tag.Length();
	BString value;
	tag.CopyInto(value, start, end - start);
	value.ReplaceAll("&amp;", "&");
	return value;
}


static BString
Resolve(const BString& base, const BString& href)
{
	if (href.StartsWith("http:") || href.StartsWith("https:"))
		return href;
	int32 scheme = base.FindFirst("//");
	BString result;
	if (href.StartsWith("//"))
		return result.SetTo(base, scheme) << href;
	int32 root = base.FindFirst('/', scheme + 2);
	if (href.StartsWith("/"))
		return result.SetTo(base, root < 0 ? base.Length() : root) << href;
	if (root < 0)
		return result << base << "/" << href;
	return result.SetTo(base, base.FindLast('/') + 1) << href;
}


static BString
Text(BString text)
{
	static const char* kEntities[][2] = { { "&quot;", "\"" }, { "&#39;", "'" },
		{ "&#x27;", "'" }, { "&ndash;", "-" }, { "&mdash;", "-" }, { "&#8211;", "-" },
		{ "&#8212;", "-" }, { "&middot;", "|" }, { "&bull;", "|" }, { "&nbsp;", " " },
		{ "&amp;", "&" } };
	for (const auto& entity : kEntities)
		text.ReplaceAll(entity[0], entity[1]);
	text.ReplaceAll("\n", " ");
	text.ReplaceAll("\r", " ");
	text.ReplaceAll("\t", " ");
	while (text.FindFirst("  ") >= 0)
		text.ReplaceAll("  ", " ");
	return text.Trim();
}


static BString
Squashed(BString text)
{
	text.RemoveAll(" ");
	text.RemoveAll("-");
	return text.ToLower();
}


// the part of the host a site is known by: "example" in www.example.co.uk
static BString
HostLabel(const BString& url)
{
	BString host(url);
	host.Remove(0, host.FindFirst("//") + 2);
	int32 end = host.FindFirst('/');
	if (end >= 0)
		host.Truncate(end);
	end = host.FindFirst(':');
	if (end >= 0)
		host.Truncate(end);
	BStringList labels;
	host.ToLower().Split(".", true, labels);
	int32 count = labels.CountStrings();
	if (count < 2)
		return host;
	int32 index = count - 2;
	if (index > 0 && labels.StringAt(count - 1).Length() == 2
		&& labels.StringAt(index).Length() <= 3) {
		index--;
	}
	return labels.StringAt(index);
}


static BString
SiteName(const BString& url, const BString& base, const BString& page)
{
	BString label = HostLabel(url);
	BString fallback(label);
	if (!fallback.IsEmpty())
		fallback.SetByteAt(0, toupper((uint8)fallback[0]));
	// sent elsewhere, usually to sign in: that page's name is not this site's
	if (HostLabel(base) != label)
		return fallback;

	int32 position = 0;
	while ((position = page.IFindFirst("<meta", position)) >= 0) {
		int32 end = page.FindFirst('>', position);
		if (end < 0)
			break;
		BString tag;
		page.CopyInto(tag, position, end - position);
		position = end;
		if (Attribute(tag, "property") == "og:site_name"
			|| Attribute(tag, "name") == "application-name") {
			BString name = Text(Attribute(tag, "content"));
			if (!name.IsEmpty())
				return name;
		}
	}

	int32 start = page.IFindFirst("<title");
	start = start < 0 ? -1 : page.FindFirst('>', start);
	int32 end = start < 0 ? -1 : page.IFindFirst("</title", start);
	if (end < 0)
		return fallback;
	BString title;
	page.CopyInto(title, start + 1, end - start - 1);
	title = Text(title);

	// "Name - what it does" or "Page | Name": the part like the address, else the shortest
	const char* separators[] = { " - ", " \xe2\x80\x93 ", " \xe2\x80\x94 ", " \xc2\xb7 ",
		": " };
	for (const char* separator : separators)
		title.ReplaceAll(separator, " | ");
	BStringList parts;
	title.Split(" | ", true, parts);
	BString best;
	for (int32 i = 0; i < parts.CountStrings(); i++) {
		BString part = parts.StringAt(i).Trim();
		if (part.IsEmpty())
			continue;
		if (Squashed(part).FindFirst(Squashed(label)) >= 0)
			return part;
		if (best.IsEmpty() || part.Length() < best.Length())
			best = part;
	}
	return best.IsEmpty() ? fallback : best;
}


// the value of a string member in a piece of JSON, without handling escapes beyond "\/"
static BString
JsonString(const BString& object, const char* key)
{
	BString quoted;
	quoted << "\"" << key << "\"";
	int32 start = object.FindFirst(quoted);
	if (start < 0)
		return "";
	start = object.FindFirst('"', object.FindFirst(':', start + quoted.Length()) + 1);
	int32 end = start < 0 ? -1 : object.FindFirst('"', start + 1);
	if (end < 0)
		return "";
	BString value;
	object.CopyInto(value, start + 1, end - start - 1);
	value.ReplaceAll("\\/", "/");
	return value;
}


// Google's own pages offer only the plain "G"; its apps have icons of their own
static BString
KnownIcon(const BString& url)
{
	static const char* kProducts[][2] = {
		{ "calendar.google.com", "calendar" }, { "drive.google.com", "drive" },
		{ "mail.google.com", "gmail" }, { "meet.google.com", "meet" },
		{ "keep.google.com", "keep" }, { "chat.google.com", "chat" },
		{ "sites.google.com", "sites" }, { "docs.google.com/spreadsheets", "sheets" },
		{ "docs.google.com/presentation", "slides" }, { "docs.google.com/forms", "forms" },
		{ "docs.google.com", "docs" }
	};
	BString address(url);
	address.Remove(0, address.FindFirst("//") + 2);
	address.ToLower();
	for (const auto& product : kProducts) {
		int32 length = strlen(product[0]);
		char next = address[length];
		if (address.StartsWith(product[0]) && (next == '\0' || next == '/' || next == ':'
				|| next == '?')) {
			BString icon("https://ssl.gstatic.com/images/branding/product/2x/");
			return icon << product[1] << "_2020q4_48dp.png";
		}
	}
	return "";
}


// the biggest icons a web app manifest lists
static void
ManifestIcons(const BString& manifestUrl, const char* temporary, BStringList& candidates)
{
	BString base = Download(manifestUrl, temporary);
	BString text;
	if (base.IsEmpty() || ReadFile(temporary, text) != B_OK)
		return;
	int32 position = text.FindFirst("\"icons\"");
	if (position < 0)
		return;
	int32 limit = text.FindFirst(']', position);
	std::vector<std::pair<int, BString>> icons;
	while (position >= 0 && (position = text.FindFirst('{', position)) >= 0
			&& (limit < 0 || position < limit)) {
		int32 end = text.FindFirst('}', position);
		if (end < 0)
			break;
		BString object;
		text.CopyInto(object, position, end - position);
		position = end;
		BString source = JsonString(object, "src");
		if (!source.IsEmpty())
			icons.push_back({ atoi(JsonString(object, "sizes").String()),
				Resolve(base, source) });
	}
	std::stable_sort(icons.begin(), icons.end(),
		[](const std::pair<int, BString>& a, const std::pair<int, BString>& b) {
			return a.first > b.first;
		});
	for (size_t i = 0; i < icons.size() && i < 3; i++)
		candidates.Add(icons[i].second);
}


// Takes the largest icon the site offers, in its pages or its manifest, that Haiku can read.
status_t
FetchIcon(const char* url, const BPath& iconPath, BString& name)
{
	BPath scratch;
	find_directory(B_SYSTEM_TEMP_DIRECTORY, &scratch);
	scratch.Append("appfactory-XXXXXX");
	char temporary[B_PATH_NAME_LENGTH];
	strlcpy(temporary, scratch.Path(), sizeof(temporary));
	int fd = mkstemp(temporary);
	if (fd < 0)
		return errno;
	close(fd);

	BStringList candidates;
	BString base = Download(url, temporary);
	BString page;
	if (base.IsEmpty() || ReadFile(temporary, page) != B_OK)
		base = url;
	name = SiteName(url, base, page);
	if (iconPath.InitCheck() != B_OK) {
		unlink(temporary);
		return B_OK;
	}

	BString manifest;
	int32 position = 0;
	while ((position = page.IFindFirst("<link", position)) >= 0) {
		int32 end = page.FindFirst('>', position);
		if (end < 0)
			break;
		BString tag;
		page.CopyInto(tag, position, end - position);
		position = end;
		BString href = Attribute(tag, "href");
		BString rel = Attribute(tag, "rel");
		if (rel.IFindFirst("icon") >= 0 && !href.IsEmpty())
			candidates.Add(Resolve(base, href));
		else if (rel.ICompare("manifest") == 0 && !href.IsEmpty())
			manifest = Resolve(base, href);
	}
	if (!manifest.IsEmpty())
		ManifestIcons(manifest, temporary, candidates);
	candidates.Add(Resolve(base, "/apple-touch-icon.png"));
	candidates.Add(Resolve(base, "/favicon.ico"));

	BBitmap* best = NULL;
	BString known = KnownIcon(url);
	if (!known.IsEmpty() && !Download(known, temporary).IsEmpty())
		best = BTranslationUtils::GetBitmapFile(temporary);
	bool listed = best != NULL;
	for (int32 i = 0; !listed && i < candidates.CountStrings(); i++) {
		if (Download(candidates.StringAt(i), temporary).IsEmpty())
			continue;
		BBitmap* bitmap = BTranslationUtils::GetBitmapFile(temporary);
		if (bitmap != NULL && (best == NULL
				|| bitmap->Bounds().Width() > best->Bounds().Width())) {
			delete best;
			best = bitmap;
		} else
			delete bitmap;
	}
	unlink(temporary);

	std::vector<uint8> data;
	bool ok = best != NULL && Vectorize(best, data);
	delete best;
	return ok ? WriteFile(iconPath.Path(), data.data(), data.size()) : B_ENTRY_NOT_FOUND;
}


static bool
LoadIcon(const BPath& iconPath, std::vector<uint8>& data)
{
	BString stored;
	if (ReadFile(iconPath.Path(), stored) == B_OK && stored.Length() > 4) {
		data.assign(stored.String(), stored.String() + stored.Length());
		return true;
	}
	return IconData(kFirefoxBinary, data);
}


void
ApplyIcon(const BPath& iconPath, const char* target)
{
	std::vector<uint8> data;
	if (!LoadIcon(iconPath, data))
		return;
	BNode node(target);
	BNodeInfo(&node).SetIcon(data.data(), data.size());
}


BBitmap*
IconBitmap(const BPath& iconPath, float size)
{
	std::vector<uint8> data;
	BBitmap* bitmap = new BBitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	// a stored icon file, or else any file with an icon of its own
	if (!(IconData(iconPath.Path(), data) || LoadIcon(iconPath, data))
		|| BIconUtils::GetVectorIcon(data.data(), data.size(), bitmap) != B_OK) {
		delete bitmap;
		return NULL;
	}
	return bitmap;
}
