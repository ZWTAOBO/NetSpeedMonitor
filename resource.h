#pragma once

// Manifest (ID 1 = default exe manifest)
#define IDR_APP_MANIFEST                    1
#ifndef IDOK
#define IDOK                                1
#endif
#ifndef IDCANCEL
#define IDCANCEL                            2
#endif

// Dialog
#define IDD_SETTINGS                        1000

// Standard IDC_STATIC definition
#define IDC_STATIC                          (-1)

// Settings dialog controls
#define IDC_INTERVAL                        2001

// Icon
#define IDI_APP                             101
#define IDC_OPACITY                         2002
#define IDC_CORNER                          2003
#define IDC_CLICKTHROUGH                    2004
#define IDC_AUTOSTART                       2005
#define IDC_OPACITY_VAL                     2006
#define IDC_INTERFACE_LIST                  2007
// Static text labels (need unique IDs for Chinese text via SetDlgItemTextW)
#define IDC_STATIC_INTERVAL_LABEL           2008
#define IDC_STATIC_INTERVAL_UNIT            2009
#define IDC_STATIC_OPACITY_LABEL            2010
#define IDC_STATIC_RADIUS_LABEL             2011
#define IDC_STATIC_EXCLUDE_LABEL            2012
