# Rebuilds all VirtuaNES language plugins (.vlp) for both Win32 and x64.
# Usage:  powershell -ExecutionPolicy Bypass -File tools\build_language_plugins.ps1
# Output: languages_out\<Win32|x64>\<Language>.vlp
$ErrorActionPreference = 'Stop'

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = Split-Path -Parent $toolsDir
$ldkDir   = Join-Path $repoRoot 'ldk'
$vcxproj  = Join-Path $ldkDir 'LDK.vcxproj'
$cppPath  = Join-Path $ldkDir 'LDK.cpp'
$patcher  = Join-Path $toolsDir 'PatchVlpFont.ps1'

# Locate MSBuild via vswhere
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild not found (is Visual Studio installed?)' }

$cppTemplate = @'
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
	strcpy( lpLanguege, "{LANG}" );
}

LCID	GetVlpLocaleID( void )
{
	return	{LCID};
}
'@

# File, resource entry in LDK.vcxproj, GetVlpLanguage string, LCID, dialog font ('' = keep original)
$langs = @(
    @{ File='English.vlp';     Res='<ResourceCompile Include="res\English.rc" />';  Lang='English(US)';                        Lcid='0x0409'; Font='Segoe UI' },
    @{ File='Japanese.vlp';    Res='<ResourceCompile Include="res\Japanese.rc" />'; Lang='Japanese';                          Lcid='0x0411'; Font='' },
    @{ File='Sim_Chinese.vlp'; Res='<Resource Include="res\Sim_Chinese.res" />';    Lang='\xBC\xF2\xCC\xE5\xD6\xD0\xCE\xC4'; Lcid='0x0804'; Font='Microsoft YaHei UI' },
    @{ File='Tra_Chinese.vlp'; Res='<Resource Include="res\Tra_Chinese.res" />';    Lang='\xB7\xB1\xCC\xE5\xD6\xD0\xCE\xC4'; Lcid='0x0404'; Font='' },
    @{ File='Korean.vlp';      Res='<Resource Include="res\Korean.res" />';         Lang='Korea';                             Lcid='0x0412'; Font='' },
    @{ File='French.vlp';      Res='<Resource Include="res\French.res" />';         Lang='French';                            Lcid='0x040C'; Font='' },
    @{ File='Brasil.vlp';      Res='<Resource Include="res\Brasil.res" />';         Lang='Brasil';                            Lcid='0x0416'; Font='' }
)

$default = $langs[2]   # Sim_Chinese is the project's default state

function Set-LdkState($lang) {
    [IO.File]::WriteAllText($cppPath, $cppTemplate.Replace('{LANG}', $lang.Lang).Replace('{LCID}', $lang.Lcid))
    $proj = [IO.File]::ReadAllText($vcxproj)
    $proj = $proj -replace '(?s)  <ItemGroup>\r?\n    <Resource(?:Compile)? Include="res\\[^"]+" />\r?\n  </ItemGroup>', ("  <ItemGroup>`r`n    " + $lang.Res + "`r`n  </ItemGroup>")
    [IO.File]::WriteAllText($vcxproj, $proj)
}

try {
    foreach ($arch in 'Win32', 'x64') {
        $outDir = Join-Path $repoRoot ("languages_out\" + $arch)
        New-Item -ItemType Directory -Force $outDir | Out-Null
        foreach ($l in $langs) {
            Write-Host "===== $arch $($l.File) =====" -ForegroundColor Cyan
            Set-LdkState $l
            & $msbuild $vcxproj /p:Configuration=Release "/p:Platform=$arch" /m /v:minimal /nologo | Out-Null
            if ($LASTEXITCODE -ne 0) { throw "build failed: $arch $($l.File)" }
            $built = Join-Path $ldkDir $(if ($arch -eq 'x64') { 'x64\Release\Languages.vlp' } else { 'Release\Languages.vlp' })
            Copy-Item $built (Join-Path $outDir $l.File) -Force
            if ($l.Font) {
                & powershell -NoProfile -ExecutionPolicy Bypass -File $patcher -VlpPath (Join-Path $outDir $l.File) -FontName $l.Font -PointSize 9
                if ($LASTEXITCODE -ne 0) { throw "font patch failed: $($l.File)" }
            }
        }
    }
}
finally {
    Set-LdkState $default   # restore the project's default state (Sim_Chinese)
}

Write-Host "`nDone. Output in $repoRoot\languages_out\" -ForegroundColor Green