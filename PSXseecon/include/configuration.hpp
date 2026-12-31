#pragma once

//
// Nico Kaan
// The Netherlands
// copyright (c) 2007-2027
//
// www.lekseecon.nl
//

#define IDI_PROGRAM  100
#define IDS_APP_TITLE 101

// Next default values for new objects

#define MSG_START                       (WM_APP+1)
#define MSG_IOCP_WINSOCK                (WM_APP+2)
#define MSG_PSX_WINSOCK                 (WM_APP+3)
#define MSG_EXIT                        (WM_APP+4)
#define MSG_STARTUP_FINISHED            (WM_APP+5)
#define MSG_SHOW_CDU                    (WM_APP+6)

// info for resource building, can therefor not be replaced by const strings ...

#define VER_ORIGFILENAME_STR "PSXseecon.exe"
#define VER_PRODUCTNAME_STR64 "PSXseecon 64bit"
#define VER_DESCRIPTION_STR "PSX <=> SIOC bridge"
#define VER_COPYRIGHT_STR "(c) 2007-2027 Nico Kaan"

// info for resource building, can therefore not be replaced by const strings ...

#define VER_FILEVERSION 4, 1, 0, 0
#define VER_FILEVERSION_STR "4.1.0"
