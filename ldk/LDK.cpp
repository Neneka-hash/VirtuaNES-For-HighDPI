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
	strcpy( lpLanguege, "\xBC\xF2\xCC\xE5\xD6\xD0\xCE\xC4" );
}

LCID	GetVlpLocaleID( void )
{
	return	0x0804;
}