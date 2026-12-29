#ifndef ADDONS_H
#define ADDONS_H

#include "Site.h"


// the add-ons installed in the user's own Firefox
std::vector<Addon>	FirefoxAddons();
// looks an add-on up by its page address on addons.mozilla.org
status_t			FindAddon(const char* address, Addon& addon);


#endif	// ADDONS_H
