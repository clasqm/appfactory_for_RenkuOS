#ifndef LOGIN_H
#define LOGIN_H

#include "Site.h"


BString		LoginDomains(const Site& site);
status_t	FirefoxProfile(BPath& profile);
status_t	CopyLogin(const Site& site, int32& cookies, int32& passwords);


#endif	// LOGIN_H
