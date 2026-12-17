#pragma once

#define IDI_APP_ICON      101
#define IDR_APP_LOGO      102
#define IDR_FONT_REGULAR  103
#define IDR_FONT_SEMIBOLD 104
#define IDR_FONT_BOLD     105

#ifndef RC_INVOKED
namespace maxopt {
inline constexpr const wchar_t* kAppVersion = L"3.8.7";
inline constexpr const wchar_t* kRepoOwner  = L"leebayouk";
inline constexpr const wchar_t* kRepoName   = L"FuckWindowsBai";
} // namespace maxopt
#endif
