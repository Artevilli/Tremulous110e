/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Quake III Arena source code; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/

#include "../qcommon/q_shared.h"
#include "../qcommon/qcommon.h"
#include "win_local.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <direct.h>
#include <io.h>
#include <conio.h>
#include <intrin.h>

/*
================
Sys_Milliseconds
================
*/
qint
Sys_Milliseconds(void)
{
  static qbool initialized = qfalse;
  static DWORD sys_timeBase;
  qint sys_curtime;

  if (!initialized)
  {
    sys_timeBase = timeGetTime();
    initialized = qtrue;
  }

  sys_curtime = timeGetTime() - sys_timeBase;

  return sys_curtime;
}

/*
================
Sys_RandomBytes
================
*/
qbool
Sys_RandomBytes(byte *string, qint len)
{
  HCRYPTPROV prov;

  if (!CryptAcquireContext(&prov, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) 
  {
    return qfalse;
  }

  if (!CryptGenRandom(prov, len, (BYTE *)string))
  {
    CryptReleaseContext(prov, 0);
    return qfalse;
  }

  CryptReleaseContext(prov, 0);
  return qtrue;
}


#if defined(UNICODE)
LPWST
AtoW(const qchar *s) 
{
  static WCHAR buffer[MAXPRINTMSG * 2];

  MultiByteToWideChar(CP_ACP, 0, s, strlen(s) + 1, (LPWSTR) buffer, ARRAYSIZE(buffer));
  return buffer;
}

const qchar *
WtoA(const LPWSTR s) 
{
  static qchar buffer[MAXPRINTMSG * 2];

  WideCharToMultiByte(CP_ACP, 0, s, -1, buffer, ARRAYSIZE(buffer), NULL, NULL);
  return buffer;
}
#endif


/*
================
Sys_DefaultHomePath
================
*/
const qchar *
Sys_DefaultHomePath(void) 
{
#if defined(USE_PROFILES)
  TCHAR szPath[MAX_PATH];
  static qchar path[MAX_OSPATH];
  FARPROC qSHGetFolderPath;
  HMODULE shfolder = LoadLibrary("shfolder.dll");
	
  if (shfolder == NULL)
  {
    Com_Printf("Unable to load SHFolder.dll\n");
    return NULL;
  }

  qSHGetFolderPath = GetProcAddress(shfolder, "SHGetFolderPathA");

  if (qSHGetFolderPath == NULL)
  {
    Com_Printf("Unable to find SHGetFolderPath in SHFolder.dll\n");
    FreeLibrary(shfolder);
    return NULL;
  }

  if (!SUCCEEDED(qSHGetFolderPath(NULL, CSIDL_APPDATA, NULL, 0, szPath)))
  {
    Com_Printf("Unable to detect CSIDL_APPDATA\n");
    FreeLibrary(shfolder);
    return NULL;
  }

  Q_strncpyz(path, szPath, sizeof(path));
  Q_strcat(path, sizeof(path), "\\Tremulous");
  FreeLibrary(shfolder);

  if (!CreateDirectory(path, NULL))
  {
    if (GetLastError() != ERROR_ALREADY_EXISTS)
    {
      Com_Printf("Unable to create directory \"%s\"\n", path);
      return NULL;
    }
  }

  return path;
#else
  return NULL;
#endif
}


/*
================
Sys_SteamPath
================
*/
const qchar *
Sys_SteamPath(void)
{
  static TCHAR steamPath[MAX_OSPATH]; //will be converted from TCHAR to ANSI

#if defined(STEAMPATH_NAME) || defined(STEAMPATH_APPID)
  HKEY steamRegKey;
  DWORD pathLen = MAX_OSPATH;
  qbool finishPath = qfalse;
#endif

#if defined(STEAMPATH_APPID)
  //Assuming Steam is a 32-bit app
  if (!steamPath[0] && RegOpenKeyEx(HKEY_LOCAL_MACHINE, AtoW("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App " STEAMPATH_APPID), 0, KEY_QUERY_VALUE | KEY_WOW64_32KEY, &steamRegKey) == ERROR_SUCCESS) 
  {
    pathLen = sizeof(steamPath);

    if (RegQueryValueEx(steamRegKey, AtoW("InstallLocation"), NULL, NULL, (LPBYTE)steamPath, &pathLen) != ERROR_SUCCESS)
    {
      steamPath[0] = '\0';
    }

    RegCloseKey(steamRegKey);
  }

#if defined(STEAMPATH_NAME)
  if (!steamPath[0] && RegOpenKeyEx(HKEY_CURRENT_USER, AtoW("Software\\Valve\\Steam"), 0, KEY_QUERY_VALUE, &steamRegKey) == ERROR_SUCCESS)
  {
    pathLen = sizeof(steamPath);

    if (RegQueryValueEx(steamRegKey, AtoW("SteamPath"), NULL, NULL, (LPBYTE)steamPath, &pathLen) != ERROR_SUCCESS)
    {
      pathLen = sizeof(steamPath);

      if (RegQueryValueEx(steamRegKey, AtoW("InstallPath"), NULL, NULL, (LPBYTE)steamPath, &pathLen) != ERROR_SUCCESS)
      {
        steamPath[0] = '\0';
      }
    }

    if (steamPath[0])
    {
      finishPath = qtrue;
    }

    RegCloseKey(steamRegKey);
  }
#endif

  if (steamPath[0])
  {
    if (pathLen == sizeof(steamPath))
    {
      pathLen--;
    }

    *(((qchar *)steamPath) + pathLen) = '\0';
#if defined(UNICODE)
    strcpy((qchar *)steamPath, WtoA(steamPath));
#endif
    if (finishPath)
    {
      Q_strcat((qchar *)steamPath, MAX_OSPATH, "\\SteamApps\\common\\" STEAMPATH_NAME);
    }
  }
#endif

  return (const qchar *)steamPath;
}


/*
================
Sys_GogPath
================
*/
const qchar *
Sys_GogPath(void)
{
  static TCHAR gogPath[MAX_OSPATH]; //will be converted from TCHAR to ANSI
  static const qchar *const gogSubKeys[] =
  {
    "SOFTWARE\\GOG.com\\Games\\1441704920", //Quake III Arena
    "SOFTWARE\\GOG.com\\Games\\1141705056", //Quake III: Team Arena
  };
  HKEY gogRegKey;
  DWORD pathLen;
  qint i;

  if (gogPath[0])
  {
    return (const qchar *)gogPath;
  }

  for(i = 0;i < ARRAY_LEN(gogSubKeys);i++)
  {
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, AtoW(gogSubKeys[i]), 0, KEY_QUERY_VALUE | KEY_WOW64_32KEY, &gogRegKey) == ERROR_SUCCESS)
    {
      pathLen = sizeof(gogPath);

      if (RegQueryValueEx(gogRegKey, AtoW("path"), NULL, NULL, (LPBYTE)gogPath, &pathLen) != ERROR_SUCCESS)
      {
        pathLen = sizeof(gogPath);

        if (RegQueryValueEx(gogRegKey, AtoW("PATH"), NULL, NULL, (LPBYTE)gogPath, &pathLen) != ERROR_SUCCESS)
        {
          gogPath[0] = '\0';
        }
      }

      RegCloseKey(gogRegKey);

      if (gogPath[0])
      {
        if (pathLen == sizeof(gogPath))
        {
          pathLen--;
        }

#if defined(UNICODE)
        strcpy((qchar *)gogPath, WtoA(gogPath));
#endif
        break;
      }
    }
  }

  return (const qchar *)gogPath;
}


/*
================
Sys_SetAffinityMask
================
*/
#if defined(USE_AFFINITY_MASK)
static HANDLE hCurrentProcess = 0;

uint64_t
Sys_GetAffinityMask(void)
{
  DWORD_PTR dwProcessAffinityMask;
  DWORD_PTR dwSystemAffinityMask;

  if (hCurrentProcess == 0)
  {
    hCurrentProcess = GetCurrentProcess();
  }

  if (GetProcessAffinityMask(hCurrentProcess, &dwProcessAffinityMask, &dwSystemAffinityMask))
  {
    return (uint64_t)dwProcessAffinityMask;
  }

  return 0;
}


qbool
Sys_SetAffinityMask(const uint64_t mask)
{
  DWORD_PTR dwProcessAffinityMask = (DWORD_PTR)mask;

  if (hCurrentProcess == 0)
  {
    hCurrentProcess = GetCurrentProcess();
  }

  if (SetProcessAffinityMask(hCurrentProcess, dwProcessAffinityMask))
  {
    //Sleep(0);
    return qtrue;
  }

  return qfalse;
}
#endif //USE_AFFINITY_MASK
