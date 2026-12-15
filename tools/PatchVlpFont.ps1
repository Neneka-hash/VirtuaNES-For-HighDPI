# PatchVlpFont.ps1
# Rewrites the dialog font of every RT_DIALOG resource inside a VirtuaNES
# language plugin (.vlp) so dialogs use a modern ClearType font.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File PatchVlpFont.ps1 -VlpPath "path\to\Sim_Chinese.vlp" [-FontName "Microsoft YaHei UI"] [-PointSize 9]

param(
    [string]$VlpPath,
    [string]$FontName = "Microsoft YaHei UI",
    [int]$PointSize = 9
)

$ErrorActionPreference = 'Stop'

Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public static class VlpFontPatcher
{
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern IntPtr LoadLibraryEx(string lpFileName, IntPtr hFile, uint dwFlags);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool FreeLibrary(IntPtr hModule);

    private delegate bool EnumResNameProc(IntPtr hModule, IntPtr lpType, IntPtr lpName, IntPtr lParam);

    private delegate bool EnumResLangProc(IntPtr hModule, IntPtr lpType, IntPtr lpName, ushort wLang, IntPtr lParam);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool EnumResourceNames(IntPtr hModule, IntPtr lpType, EnumResNameProc lpEnumFunc, IntPtr lParam);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool EnumResourceLanguages(IntPtr hModule, IntPtr lpType, IntPtr lpName, EnumResLangProc lpEnumFunc, IntPtr lParam);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr FindResourceEx(IntPtr hModule, IntPtr lpType, IntPtr lpName, ushort wLanguage);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr LoadResource(IntPtr hModule, IntPtr hResInfo);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr LockResource(IntPtr hResData);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern uint SizeofResource(IntPtr hModule, IntPtr hResInfo);

    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern IntPtr BeginUpdateResource(string pFileName, bool bDeleteExistingResources);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool UpdateResource(IntPtr hUpdate, IntPtr lpType, IntPtr lpName, ushort wLanguage, IntPtr lpData, uint cbData);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool EndUpdateResource(IntPtr hUpdate, bool fDiscard);

    private static bool IsIntResource(IntPtr p)
    {
        return ((long)p >> 16) == 0;
    }

    private class ResEntry
    {
        public IntPtr Type;
        public object Name;   // long for numeric, string otherwise
        public ushort Lang;
        public byte[] Data;
    }

    private static byte[] GetResource(IntPtr hModule, IntPtr type, IntPtr name, ushort lang)
    {
        IntPtr hInfo = FindResourceEx(hModule, type, name, lang);
        if (hInfo == IntPtr.Zero) return null;
        IntPtr hRes = LoadResource(hModule, hInfo);
        if (hRes == IntPtr.Zero) return null;
        IntPtr ptr = LockResource(hRes);
        if (ptr == IntPtr.Zero) return null;
        uint size = SizeofResource(hModule, hInfo);
        if (size == 0) return null;
        byte[] buf = new byte[size];
        Marshal.Copy(ptr, buf, 0, (int)size);
        return buf;
    }

    private static int SkipSz(byte[] d, int p)
    {
        while (p + 1 < d.Length && BitConverter.ToUInt16(d, p) != 0) p += 2;
        return p + 2;
    }

    private static int SkipSzOrOrd(byte[] d, int p)
    {
        ushort v = BitConverter.ToUInt16(d, p);
        if (v == 0) return p + 2;
        if (v == 0xFFFF) return p + 4;
        return SkipSz(d, p);
    }

    // Rebuilds one dialog template with the new font.
    public static byte[] PatchDialog(byte[] data, string fontName, ushort pointSize)
    {
        if (data.Length < 26) return null;

        bool isEx = (BitConverter.ToUInt16(data, 0) == 1 && BitConverter.ToUInt16(data, 2) == 0xFFFF);
        // DLGTEMPLATE:  style at 0,  variable fields at 18
        // DLGTEMPLATEEX: dlgVer(2)+signature(2)+helpID(4)+exStyle(4)+style(4)+cdit(2)+x/y/cx/cy(8)
        //                -> style at 12, variable fields at 26
        int styleOff = isEx ? 12 : 0;
        uint style = BitConverter.ToUInt32(data, styleOff);

        int p = isEx ? 26 : 18;
        if (p >= data.Length) return null;

        p = SkipSzOrOrd(data, p);   // menu name
        if (p >= data.Length) return null;
        p = SkipSzOrOrd(data, p);   // class name
        if (p >= data.Length) return null;
        p = SkipSz(data, p);        // title
        int fontStart = p;

        if ((style & 0x40) != 0)    // DS_SETFONT already present
        {
            p += isEx ? 6 : 2;      // EX: point+weight+italic+charset / std: point
            if (p >= data.Length) return null;
            p = SkipSz(data, p);    // old font name
        }
        int itemsStart = (p + 3) & ~3;
        if (itemsStart > data.Length) return null;

        // Build the new font block.
        List<byte> font = new List<byte>();
        font.AddRange(BitConverter.GetBytes(pointSize));
        if (isEx)
        {
            font.AddRange(BitConverter.GetBytes((ushort)400)); // weight
            font.Add(0); // italic
            font.Add(1); // DEFAULT_CHARSET
        }
        foreach (char c in fontName) font.AddRange(BitConverter.GetBytes((ushort)c));
        font.AddRange(BitConverter.GetBytes((ushort)0));

        // Header up to (and excluding) the old font, with DS_SETFONT set.
        byte[] head = new byte[fontStart];
        Array.Copy(data, 0, head, 0, fontStart);
        style |= 0x40; // DS_SETFONT
        Array.Copy(BitConverter.GetBytes(style), 0, head, styleOff, 4);

        int itemsLen = data.Length - itemsStart;
        int midLen = head.Length + font.Count;
        int pad = ((midLen + 3) & ~3) - midLen;

        byte[] result = new byte[midLen + pad + itemsLen];
        Array.Copy(head, 0, result, 0, head.Length);
        font.CopyTo(result, head.Length);
        // pad bytes stay zero
        Array.Copy(data, itemsStart, result, midLen + pad, itemsLen);
        return result;
    }

    public static string PatchAll(string vlpPath, string fontName, ushort pointSize)
    {
        List<ResEntry> entries = new List<ResEntry>();

        IntPtr h = LoadLibraryEx(vlpPath, IntPtr.Zero, 0x2 /* LOAD_LIBRARY_AS_DATAFILE */);
        if (h == IntPtr.Zero)
            return "ERROR LoadLibraryEx failed: " + Marshal.GetLastWin32Error();

        try
        {
            EnumResNameProc nameCb = delegate(IntPtr hMod, IntPtr type, IntPtr name, IntPtr lParam)
            {
                object nameObj = IsIntResource(name)
                    ? (object)(long)name
                    : (object)Marshal.PtrToStringUni(name);

                EnumResLangProc langCb = delegate(IntPtr m2, IntPtr t2, IntPtr n2, ushort lang, IntPtr l2)
                {
                    ResEntry e = new ResEntry();
                    e.Type = (IntPtr)5; // RT_DIALOG
                    e.Name = nameObj;
                    e.Lang = lang;
                    e.Data = GetResource(m2, t2, n2, lang);
                    if (e.Data != null && e.Data.Length > 0)
                        entries.Add(e);
                    return true;
                };
                EnumResourceLanguages(hMod, type, name, langCb, IntPtr.Zero);
                GC.KeepAlive(langCb);
                return true;
            };
            EnumResourceNames(h, (IntPtr)5 /* RT_DIALOG */, nameCb, IntPtr.Zero);
            GC.KeepAlive(nameCb);
        }
        finally
        {
            FreeLibrary(h);
        }

        if (entries.Count == 0)
            return "ERROR no RT_DIALOG resources found";

        // Patch every dialog template in memory first.
        int patchedCount = 0;
        foreach (ResEntry e in entries)
        {
            byte[] np = PatchDialog(e.Data, fontName, pointSize);
            if (np != null)
            {
                e.Data = np;
                patchedCount++;
            }
        }
        if (patchedCount == 0)
            return "ERROR failed to parse any dialog template";

        // Rewrite the file (file must not be loaded by a running process).
        IntPtr hUpd = BeginUpdateResource(vlpPath, false);
        if (hUpd == IntPtr.Zero)
            return "ERROR BeginUpdateResource failed: " + Marshal.GetLastWin32Error() + " (is the file in use?)";

        int written = 0;
        List<IntPtr> toFree = new List<IntPtr>();
        try
        {
            foreach (ResEntry e in entries)
            {
                IntPtr namePtr = (e.Name is string)
                    ? Marshal.StringToHGlobalUni((string)e.Name)
                    : (IntPtr)(long)e.Name;
                if (e.Name is string) toFree.Add(namePtr);

                IntPtr dataPtr = Marshal.AllocHGlobal(e.Data.Length);
                try
                {
                    Marshal.Copy(e.Data, 0, dataPtr, e.Data.Length);
                    if (UpdateResource(hUpd, e.Type, namePtr, e.Lang, dataPtr, (uint)e.Data.Length))
                        written++;
                }
                finally
                {
                    Marshal.FreeHGlobal(dataPtr);
                }
            }
        }
        finally
        {
            foreach (IntPtr p in toFree) Marshal.FreeHGlobal(p);
        }

        if (!EndUpdateResource(hUpd, false))
            return "ERROR EndUpdateResource failed: " + Marshal.GetLastWin32Error();

        return "OK patched " + written + "/" + entries.Count + " dialogs with '" + fontName + "' " + pointSize + "pt";
    }
}
"@

if (-not (Test-Path $VlpPath)) {
    Write-Error "File not found: $VlpPath"
    exit 1
}

$result = [VlpFontPatcher]::PatchAll($VlpPath, $FontName, [UInt16]$PointSize)
Write-Host $result
if ($result -notlike "OK*") {
    exit 1
}
