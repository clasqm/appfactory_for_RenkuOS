#ifndef ICON_H
#define ICON_H

#include <Path.h>

#include <vector>

class BBitmap;


bool		IconData(const char* path, std::vector<uint8>& data);
status_t	SetIconFrom(const char* source, const BPath& iconPath);
status_t	FetchIcon(const char* url, const BPath& iconPath);
void		ApplyIcon(const BPath& iconPath, const char* target);
BBitmap*	IconBitmap(const BPath& iconPath, float size);


#endif	// ICON_H
