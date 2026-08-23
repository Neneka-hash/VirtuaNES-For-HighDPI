#define	WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "VirtuaNESres.h"

BOOL WINAPI DllMain( HINSTANCE hInstanceDLL, DWORD fdwReason, LPVOID lpvReserved )
{
	return	TRUE;
}

INT	GetVlpVersion( void )
{
	return	VIRTUANES_PLUGIN_VERSION;
}

void	GetVlpLanguage( LPSTR lpLanguege )
{
	// "Simplified Chinese" in GB2312 (system ANSI codepage on Chinese Windows)
	strcpy( lpLanguege, "\xBC\xF2\xCC\xE5\xD6\xD0\xCE\xC4" );
}

LCID	GetVlpLocaleID( void )
{
	return	0x0804;	// Chinese (PRC)
}
