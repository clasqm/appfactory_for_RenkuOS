// Copies one site's saved passwords and cookies out of the Firefox profile.
#include "Login.h"

#include <Directory.h>
#include <Entry.h>
#include <FindDirectory.h>
#include <StringList.h>

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>


static const char* kFiles[] = { "cookies.sqlite", "logins.db", "key4.db" };


// the registrable part of a host, near enough: example.com, example.co.uk
static BString
BaseDomain(BString host)
{
	BStringList labels;
	host.ToLower().Split(".", true, labels);
	int32 count = labels.CountStrings();
	if (count < 2)
		return host;
	int32 wanted = count > 2 && labels.StringAt(count - 1).Length() == 2
		&& labels.StringAt(count - 2).Length() <= 3 ? 3 : 2;
	BString domain = labels.StringAt(count - wanted);
	for (int32 i = count - wanted + 1; i < count; i++)
		domain << "." << labels.StringAt(i);
	return domain;
}


static void
DomainList(const Site& site, BStringList& domains)
{
	BString hosts(site.url);
	hosts.Remove(0, hosts.FindFirst("//") + 2);
	int32 end = hosts.FindFirst('/');
	if (end >= 0)
		hosts.Truncate(end);
	end = hosts.FindFirst(':');
	if (end >= 0)
		hosts.Truncate(end);
	hosts << " " << site.keep;
	hosts.ReplaceAll(",", " ");

	BStringList list;
	hosts.Split(" ", true, list);
	for (int32 i = 0; i < list.CountStrings(); i++) {
		BString host = list.StringAt(i);
		if (host.FindFirst('/') >= 0)
			host.Truncate(host.FindFirst('/'));
		BString domain = BaseDomain(host);
		if (domain == "gmail.com")
			domain = "google.com";
		// these end up inside SQL
		bool plain = !domain.IsEmpty();
		for (int32 c = 0; c < domain.Length(); c++)
			plain = plain && strchr("abcdefghijklmnopqrstuvwxyz0123456789.-", domain[c]) != NULL;
		if (plain && !domains.HasString(domain))
			domains.Add(domain);
	}
}


BString
LoginDomains(const Site& site)
{
	BStringList domains;
	DomainList(site, domains);
	return domains.Join(", ");
}


// the profile in Firefox's list whose cookies changed last
status_t
FirefoxProfile(BPath& profile)
{
	BPath root;
	find_directory(B_USER_SETTINGS_DIRECTORY, &root);
	root.Append("Mozilla/Firefox");

	BString list;
	status_t status = ReadFile(BPath(root.Path(), "profiles.ini").Path(), list);
	if (status != B_OK)
		return status;

	BStringList lines;
	list.Split("\n", true, lines);
	time_t newest = 0;
	for (int32 i = 0; i < lines.CountStrings(); i++) {
		BString line = lines.StringAt(i);
		if (!line.StartsWith("Path="))
			continue;
		line.Remove(0, 5);
		line.Trim();
		BPath path = line.StartsWith("/") ? BPath(line.String()) : BPath(root.Path(), line);
		const char* files[] = { "cookies.sqlite", "cookies.sqlite-wal" };
		for (const char* file : files) {
			struct stat info;
			if (stat(BPath(path.Path(), file).Path(), &info) == 0 && info.st_mtime > newest) {
				newest = info.st_mtime;
				profile = path;
			}
		}
	}
	return newest != 0 ? B_OK : B_ENTRY_NOT_FOUND;
}


static status_t
CopyFile(const BPath& from, const BPath& to)
{
	BString data;
	status_t status = ReadFile(from.Path(), data);
	if (status != B_OK)
		return status;
	return WriteFile(to.Path(), data.String(), data.Length());
}


// rows of the site's own domains; "column" holds a host or an origin
static BString
Matches(const BStringList& domains, const char* column)
{
	BString host;
	host << "substr(" << column << ", instr(" << column << ", '//') + "
		<< "(CASE WHEN instr(" << column << ", '//') > 0 THEN 2 ELSE 1 END))";
	BString condition("0");
	for (int32 i = 0; i < domains.CountStrings(); i++) {
		const BString domain = domains.StringAt(i);
		const char* patterns[] = { "", "%.", "", "%." };
		for (int p = 0; p < 4; p++) {
			condition << " OR " << host << " LIKE '" << patterns[p] << domain
				<< (p < 2 ? "'" : ":%'");
		}
	}
	return condition;
}


// deletes the other rows, scrubbing them from the file, and returns how many stay
static int32
Filter(const BPath& database, const BString& statements, const char* count)
{
	BString sql("PRAGMA secure_delete = ON; PRAGMA journal_mode = DELETE; ");
	sql << statements << " VACUUM; SELECT 'left', " << count << ";";

	BString command("sqlite3 -bail '");
	BString path(database.Path());
	path.ReplaceAll("'", "'\\''");
	sql.ReplaceAll("'", "'\\''");
	command << path << "' '" << sql << "'";

	FILE* pipe = popen(command.String(), "r");
	if (pipe == NULL)
		return -1;
	int32 left = -1;
	char line[256];
	while (fgets(line, sizeof(line), pipe) != NULL) {
		if (strncmp(line, "left|", 5) == 0)
			left = atol(line + 5);
	}
	return pclose(pipe) == 0 ? left : -1;
}


status_t
CopyLogin(const Site& site, int32& cookies, int32& passwords)
{
	if (site.IsRunning())
		return B_BUSY;

	BStringList domains;
	DomainList(site, domains);
	BPath source;
	status_t status = FirefoxProfile(source);
	if (status != B_OK)
		return status;

	BPath profile(site.Folder().Path(), "profile");
	BPath work(profile.Path(), "import");
	create_directory(profile.Path(), 0700);
	mkdir(work.Path(), 0700);

	// all the work happens on private copies, with whatever is still in the write-ahead log
	for (const char* file : kFiles) {
		if (status == B_OK)
			status = CopyFile(BPath(source.Path(), file), BPath(work.Path(), file));
		BString log(file);
		log << "-wal";
		if (BEntry(BPath(source.Path(), log).Path()).Exists() && status == B_OK)
			status = CopyFile(BPath(source.Path(), log), BPath(work.Path(), log));
	}

	if (status == B_OK) {
		BString sql;
		sql << "DELETE FROM moz_cookies WHERE NOT (" << Matches(domains, "host") << ");";
		cookies = Filter(BPath(work.Path(), "cookies.sqlite"), sql,
			"(SELECT count(*) FROM moz_cookies)");

		sql = "";
		sql << "DELETE FROM loginsL WHERE is_deleted OR NOT (" << Matches(domains, "origin")
			<< "); DELETE FROM loginsM WHERE NOT (" << Matches(domains, "origin")
			<< "); DELETE FROM loginsSyncMeta; DELETE FROM breachesL;";
		passwords = Filter(BPath(work.Path(), "logins.db"), sql,
			"(SELECT count(*) FROM loginsL) + (SELECT count(*) FROM loginsM"
			" WHERE NOT is_overridden)");
		if (cookies < 0 || passwords < 0)
			status = B_ERROR;
	}

	for (const char* file : kFiles) {
		BString base(BPath(work.Path(), file).Path());
		if (status == B_OK) {
			BString target(BPath(profile.Path(), file).Path());
			unlink(BString(target).Append("-wal").String());
			unlink(BString(target).Append("-shm").String());
			if (rename(base.String(), target.String()) != 0)
				status = B_IO_ERROR;
		}
		unlink(base.String());
		unlink(BString(base).Append("-wal").String());
		unlink(BString(base).Append("-shm").String());
	}
	rmdir(work.Path());
	return status;
}
